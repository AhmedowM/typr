/**
 * @file bindings.cpp
 * @brief Emscripten (embind) WebAssembly bindings for libtypr.
 *
 * Exposes a clean JavaScript/TypeScript-friendly facade (`TyprEngine` plus
 * `version`, `normalizeText`, `tokenizeWords`) compiled to `typr.mjs` + `typr.wasm`.
 */
#include <typr.hpp>

#include <emscripten/bind.h>
#include <emscripten/val.h>

#include <chrono>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace {

using emscripten::val;

[[nodiscard]] std::string charStateToString(typr::CharState s) noexcept {
    switch (s) {
        case typr::CharState::Pending:   return "pending";
        case typr::CharState::Correct:   return "correct";
        case typr::CharState::Incorrect: return "incorrect";
        case typr::CharState::Extra:     return "extra";
        case typr::CharState::Missed:    return "missed";
    }
    return "pending";
}

[[nodiscard]] val statsToJs(const typr::SessionStats& s) {
    val obj = val::object();
    obj.set("timestamp", s.timestamp);
    obj.set("durationMs", static_cast<double>(s.duration.count()));
    obj.set("correctKeystrokes", s.correctKeystrokes);
    obj.set("incorrectKeystrokes", s.incorrectKeystrokes);
    obj.set("totalKeystrokes", s.totalKeystrokes);
    obj.set("accuracy", s.accuracy);
    obj.set("wpm", s.wpm);
    obj.set("wpmRaw", s.wpmRaw);
    obj.set("consistency", s.consistency);

    val chars = val::object();
    chars.set("correct", s.chars.correct);
    chars.set("incorrect", s.chars.incorrect);
    chars.set("extra", s.chars.extra);
    chars.set("missed", s.chars.missed);
    obj.set("chars", chars);

    val timeline = val::array();
    for (size_t i = 0; i < s.timeline.size(); ++i) {
        val sample = val::object();
        sample.set("second", s.timeline[i].second);
        sample.set("wpm", s.timeline[i].wpm);
        sample.set("rawWpm", s.timeline[i].rawWpm);
        sample.set("errors", s.timeline[i].errors);
        timeline.set(i, sample);
    }
    obj.set("timeline", timeline);

    val keyStats = val::array();
    for (size_t i = 0; i < s.keyStats.size(); ++i) {
        val ks = val::object();
        ks.set("key", s.keyStats[i].utf8());
        ks.set("codepoint", static_cast<uint32_t>(s.keyStats[i].codepoint));
        ks.set("hits", s.keyStats[i].hits);
        ks.set("misses", s.keyStats[i].misses);
        ks.set("avgLatencyMs", s.keyStats[i].avgLatencyMs());
        ks.set("accuracy", s.keyStats[i].accuracy());
        keyStats.set(i, ks);
    }
    obj.set("keyStats", keyStats);
    return obj;
}

[[nodiscard]] val resultToJs(const typr::Result<void>& res) {
    val obj = val::object();
    obj.set("ok", res.has_value());
    obj.set("error", res.has_value() ? std::string{} : res.error().message);
    return obj;
}

[[nodiscard]] val errorResult(std::string msg) {
    val obj = val::object();
    obj.set("ok", false);
    obj.set("error", std::move(msg));
    return obj;
}

class WasmEngine {
public:
    explicit WasmEngine(val options) {
        typr::EngineConfig cfg{};

        std::string mode = "words";
        if (options.hasOwnProperty("mode") && options["mode"].isString()) {
            mode = options["mode"].as<std::string>();
        }

        if (mode == "time") {
            int secs = 30;
            if (options.hasOwnProperty("durationSeconds") && options["durationSeconds"].isNumber()) {
                secs = options["durationSeconds"].as<int>();
            }
            cfg.testMode = typr::TestMode::time(std::chrono::seconds{secs > 0 ? secs : 30});
        } else if (mode == "quote") {
            cfg.testMode = typr::TestMode::quote();
        } else if (mode == "zen") {
            cfg.testMode = typr::TestMode::zen();
        } else {
            size_t wc = 25;
            if (options.hasOwnProperty("wordCount") && options["wordCount"].isNumber()) {
                wc = options["wordCount"].as<size_t>();
            }
            cfg.testMode = typr::TestMode::words(wc > 0 ? wc : 25);
        }

        if (options.hasOwnProperty("stopOnError") && options["stopOnError"].isString()) {
            if (auto r = typr::stopOnErrorFromString(options["stopOnError"].as<std::string>())) {
                cfg.stopOnError = *r;
            }
        }
        if (options.hasOwnProperty("confidenceMode") && options["confidenceMode"].isString()) {
            if (auto r = typr::confidenceModeFromString(options["confidenceMode"].as<std::string>())) {
                cfg.confidenceMode = *r;
            }
        }
        if (options.hasOwnProperty("punctuation")) {
            cfg.modifiers.punctuation = options["punctuation"].as<bool>();
        }
        if (options.hasOwnProperty("numbers")) {
            cfg.modifiers.numbers = options["numbers"].as<bool>();
        }
        if (options.hasOwnProperty("seed") && options["seed"].isNumber()) {
            cfg.modifiers.seed = static_cast<uint64_t>(options["seed"].as<double>());
        }
        if (options.hasOwnProperty("minWpm") && options["minWpm"].isNumber()) {
            cfg.rules.minWpm = options["minWpm"].as<double>();
        }
        if (options.hasOwnProperty("minAccuracy") && options["minAccuracy"].isNumber()) {
            cfg.rules.minAccuracy = options["minAccuracy"].as<double>();
        }
        if (options.hasOwnProperty("suddenDeath")) {
            cfg.rules.suddenDeath = options["suddenDeath"].as<bool>();
        }

        if (cfg.testMode.kind != typr::TestModeKind::Zen) {
            if (options.hasOwnProperty("jsonContent") && options["jsonContent"].isString()) {
                typr::ContentQuery q{};
                q.mode = typr::ContentMode::RandomWords;
                if (options.hasOwnProperty("contentMode") && options["contentMode"].isString()) {
                    if (auto parsed = typr::contentModeFromString(options["contentMode"].as<std::string>())) {
                        q.mode = *parsed;
                    }
                }
                if (options.hasOwnProperty("contentLimit") && options["contentLimit"].isNumber()) {
                    q.limit = options["contentLimit"].as<size_t>();
                }
                if (auto prov = typr::makeJsonStringContentProvider(
                        options["jsonContent"].as<std::string>(), std::move(q))) {
                    cfg.contentProvider = std::move(*prov);
                }
            } else {
                std::string text = "the quick brown fox jumps over the lazy dog";
                if (options.hasOwnProperty("text") && options["text"].isString()) {
                    text = options["text"].as<std::string>();
                }
                std::optional<typr::QuoteMeta> meta;
                std::string qSrc, qAuthor;
                if (options.hasOwnProperty("quoteSource") && options["quoteSource"].isString()) {
                    qSrc = options["quoteSource"].as<std::string>();
                }
                if (options.hasOwnProperty("quoteAuthor") && options["quoteAuthor"].isString()) {
                    qAuthor = options["quoteAuthor"].as<std::string>();
                }
                if (!qSrc.empty() || !qAuthor.empty()) {
                    meta = typr::QuoteMeta{std::move(qSrc), std::move(qAuthor)};
                }
                if (auto prov = typr::makeStringProvider(std::move(text), std::move(meta))) {
                    cfg.contentProvider = std::move(*prov);
                }
            }
        }

        if (options.hasOwnProperty("repoDir") && options["repoDir"].isString()) {
            if (auto repoRes = typr::openJsonRepository(options["repoDir"].as<std::string>())) {
                m_repo = std::move(*repoRes);
            }
        }
        if (!m_repo) {
            m_repo = typr::makeMemoryRepository();
        }
        cfg.autoSaveRepo = m_repo;
        cfg.autoSaveEnabled = true;

        auto created = typr::Engine::create(std::move(cfg));
        if (created) {
            m_engine = std::make_unique<typr::Engine>(std::move(*created));
        } else {
            m_initError = created.error().message;
        }
    }

    [[nodiscard]] bool isValid() const noexcept { return m_engine != nullptr; }
    [[nodiscard]] std::string initError() const { return m_initError; }

    val start() {
        if (!m_engine) return errorResult(m_initError);
        return resultToJs(m_engine->start());
    }
    val stop() {
        if (!m_engine) return errorResult(m_initError);
        return resultToJs(m_engine->stop());
    }
    val pause() {
        if (!m_engine) return errorResult(m_initError);
        return resultToJs(m_engine->pause());
    }
    val resume() {
        if (!m_engine) return errorResult(m_initError);
        return resultToJs(m_engine->resume());
    }
    val restart() {
        if (!m_engine) return errorResult(m_initError);
        return resultToJs(m_engine->restart());
    }
    void reset() { if (m_engine) m_engine->reset(); }
    void tick() { if (m_engine) m_engine->tick(); }

    void keyPress(const std::string& utf8Char) {
        if (m_engine) m_engine->keyPressUtf8(utf8Char);
    }
    void backspace() { if (m_engine) m_engine->backspacePress(); }
    void backspaceWord() { if (m_engine) m_engine->backspaceWord(); }

    [[nodiscard]] std::string state() const {
        return m_engine ? std::string(typr::toString(m_engine->state())) : "error";
    }
    [[nodiscard]] std::string finishReason() const {
        return m_engine ? std::string(typr::toString(m_engine->finishReason())) : "error";
    }
    [[nodiscard]] double remainingMs() const {
        return m_engine ? static_cast<double>(m_engine->remainingTime().count()) : 0.0;
    }

    [[nodiscard]] val stats() const {
        return m_engine ? statsToJs(m_engine->stats()) : val::null();
    }

    [[nodiscard]] val snapshot() const {
        if (!m_engine) return val::null();
        const auto snap = m_engine->snapshotView();

        val obj = val::object();
        obj.set("state", std::string(typr::toString(snap.state)));
        obj.set("finishReason", std::string(typr::toString(snap.finishReason)));
        obj.set("activeWordIndex", snap.activeWordIndex);
        obj.set("activeCharIndex", snap.activeCharIndex);
        obj.set("stats", statsToJs(m_engine->stats()));

        if (snap.quote.has_value()) {
            val q = val::object();
            q.set("source", snap.quote->source);
            q.set("author", snap.quote->author);
            obj.set("quote", q);
        } else {
            obj.set("quote", val::null());
        }

        val words = val::array();
        for (size_t wi = 0; wi < snap.words.size(); ++wi) {
            const auto& w = snap.words[wi];
            val wObj = val::object();
            wObj.set("target", w.targetUtf8);
            wObj.set("typed", w.typedUtf8);
            wObj.set("completed", w.completed);
            wObj.set("correct", w.isCorrect());

            val states = val::array();
            const size_t dispLen = w.displayLength();
            for (size_t ci = 0; ci < dispLen; ++ci) {
                states.set(ci, charStateToString(w.charStateAt(ci)));
            }
            wObj.set("charStates", states);
            words.set(wi, wObj);
        }
        obj.set("words", words);
        return obj;
    }

private:
    std::shared_ptr<typr::IRepository> m_repo;
    std::unique_ptr<typr::Engine> m_engine;
    std::string m_initError;
};

[[nodiscard]] std::string wasmVersion() {
    return std::string(typr::Version()());
}

} // namespace

EMSCRIPTEN_BINDINGS(typr_wasm) {
    emscripten::function("version", &wasmVersion);

    emscripten::class_<WasmEngine>("TyprEngine")
        .constructor<emscripten::val>()
        .function("isValid", &WasmEngine::isValid)
        .function("initError", &WasmEngine::initError)
        .function("start", &WasmEngine::start)
        .function("stop", &WasmEngine::stop)
        .function("pause", &WasmEngine::pause)
        .function("resume", &WasmEngine::resume)
        .function("restart", &WasmEngine::restart)
        .function("reset", &WasmEngine::reset)
        .function("tick", &WasmEngine::tick)
        .function("keyPress", &WasmEngine::keyPress)
        .function("backspace", &WasmEngine::backspace)
        .function("backspaceWord", &WasmEngine::backspaceWord)
        .function("state", &WasmEngine::state)
        .function("finishReason", &WasmEngine::finishReason)
        .function("remainingMs", &WasmEngine::remainingMs)
        .function("stats", &WasmEngine::stats)
        .function("snapshot", &WasmEngine::snapshot);
}
