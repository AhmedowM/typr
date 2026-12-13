/**
 * @file snapshot.hpp
 * @brief Word-based typing model (@ref Word, @ref CharState, @ref QuoteMeta) and
 *        zero-copy @ref SnapshotView / owned @ref Snapshot representations.
 */
#pragma once

#include <typr/event.hpp>
#include <typr/export.h>
#include <typr/stats.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace typr {

/**
 * @brief Visual/evaluation state of a single character position inside a @ref Word.
 */
enum class CharState : uint8_t {
    Pending = 0, ///< Not yet typed (within target length, word not yet completed).
    Correct,     ///< Typed codepoint matched the target codepoint.
    Incorrect,   ///< Typed codepoint did not match the target codepoint.
    Extra,       ///< Typed past the end of the target word.
    Missed       ///< Target character skipped when advancing past the word.
};

TYPR_MSVC_WARNING_PUSH
TYPR_MSVC_DISABLE_DLL_WARN

/**
 * @brief Optional attribution metadata for @c Quote test sessions.
 */
struct TYPR_API QuoteMeta {
    std::string source; ///< Book, speech, or work title (may be empty).
    std::string author; ///< Author or speaker name (may be empty).

    [[nodiscard]] bool operator==(const QuoteMeta&) const = default;
};

/**
 * @brief A single word in the typing session with its target and user-typed codepoints.
 */
struct TYPR_API Word {
    std::string targetUtf8;       ///< UTF-8 target word (empty in @c Zen mode).
    std::string typedUtf8;        ///< UTF-8 characters typed by the user for this word.
    std::vector<char32_t> target; ///< Decoded target Unicode codepoints.
    std::vector<char32_t> typed;  ///< Decoded typed Unicode codepoints.
    bool completed = false;       ///< @c true once the user has advanced past this word.

    /** @brief Number of character slots to render (@c max(target.size(), typed.size())). */
    [[nodiscard]] size_t displayLength() const noexcept {
        return std::max(target.size(), typed.size());
    }

    /**
     * @brief Evaluate the @ref CharState at codepoint position @p index.
     * @param index Zero-based codepoint index within the word.
     * @return Character state for rendering and scoring.
     */
    [[nodiscard]] CharState charStateAt(size_t index) const noexcept {
        if (target.empty()) {
            // Zen mode: every typed character is considered correct.
            return index < typed.size() ? CharState::Correct : CharState::Pending;
        }
        if (index < target.size()) {
            if (index < typed.size()) {
                return typed[index] == target[index] ? CharState::Correct : CharState::Incorrect;
            }
            return completed ? CharState::Missed : CharState::Pending;
        }
        return index < typed.size() ? CharState::Extra : CharState::Pending;
    }

    /**
     * @brief Return the display codepoint at @p index (typed char for Extra/Zen, target char otherwise).
     */
    [[nodiscard]] char32_t displayCharAt(size_t index) const noexcept {
        if (index < target.size()) {
            return target[index];
        }
        if (index < typed.size()) {
            return typed[index];
        }
        return 0;
    }

    /** @brief Return the display character at @p index encoded as UTF-8. */
    [[nodiscard]] std::string displayCharUtf8At(size_t index) const;

    /** @brief Return @c true if the typed characters exactly match the target word. */
    [[nodiscard]] bool isCorrect() const noexcept {
        if (target.empty()) {
            return !typed.empty();
        }
        return typed == target;
    }

    /** @brief Return @c true if any typed character is incorrect/extra, or if completed with missed chars. */
    [[nodiscard]] bool hasError() const noexcept {
        if (target.empty()) {
            return false;
        }
        if (typed.size() > target.size()) {
            return true;
        }
        for (size_t i = 0; i < typed.size(); ++i) {
            if (typed[i] != target[i]) {
                return true;
            }
        }
        return completed && typed.size() < target.size();
    }

    [[nodiscard]] bool operator==(const Word&) const = default;
};

/**
 * @brief Non-owning, zero-copy view of the current engine state for UI rendering.
 *
 * Valid until the next mutating call on @ref Engine. Use @ref Engine::snapshot()
 * if you need an owned copy that outlives subsequent mutations.
 */
struct TYPR_API SnapshotView {
    std::span<const Word> words;                    ///< All words in the current session.
    size_t activeWordIndex = 0;                     ///< Zero-based index of the active word.
    size_t activeCharIndex = 0;                     ///< Zero-based caret position inside the active word.
    std::optional<QuoteMeta> quote;                 ///< Quote attribution metadata, if present.
    LiveMetrics metrics;                            ///< Zero-allocation live session metrics.
    EngineState state = EngineState::Idle;          ///< Current algebraic lifecycle state.
    FinishReason finishReason = FinishReason::None; ///< Why the session finished (if @c Finished / @c Error).
};

/**
 * @brief Self-contained owned copy of the engine state.
 *
 * Safe to store, pass across threads, or retain across subsequent engine mutations.
 */
struct TYPR_API Snapshot {
    std::vector<Word> words;                        ///< All words in the current session.
    size_t activeWordIndex = 0;                     ///< Zero-based index of the active word.
    size_t activeCharIndex = 0;                     ///< Zero-based caret position inside the active word.
    std::optional<QuoteMeta> quote;                 ///< Quote attribution metadata, if present.
    LiveMetrics metrics;                            ///< Live session metrics.
    EngineState state = EngineState::Idle;          ///< Current algebraic lifecycle state.
    FinishReason finishReason = FinishReason::None; ///< Why the session finished (if @c Finished / @c Error).

    /** @brief Construct a zero-copy @ref SnapshotView referencing this @ref Snapshot. */
    [[nodiscard]] SnapshotView view() const noexcept {
        return SnapshotView{
            .words = words,
            .activeWordIndex = activeWordIndex,
            .activeCharIndex = activeCharIndex,
            .quote = quote,
            .metrics = metrics,
            .state = state,
            .finishReason = finishReason,
        };
    }
};

TYPR_MSVC_WARNING_POP

} // namespace typr
