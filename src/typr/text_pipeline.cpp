#include "text_pipeline.hpp"
#include "utf8.hpp"

#include <array>
#include <cctype>
#include <string>
#include <utility>
#include <vector>

namespace typr::detail {

namespace {

[[nodiscard]] bool isUnicodeWhitespace(char32_t cp) noexcept {
    switch (cp) {
        case U' ':
        case U'\t':
        case U'\r':
        case U'\n':
        case U'\v':
        case U'\f':
        case 0x00A0: // NBSP
        case 0x2000:
        case 0x2001:
        case 0x2002:
        case 0x2003:
        case 0x2004:
        case 0x2005:
        case 0x2006:
        case 0x2007:
        case 0x2008:
        case 0x2009:
        case 0x200A:
        case 0x202F:
        case 0x205F:
        case 0x3000:
            return true;
        default:
            return false;
    }
}

void capitalizeAsciiStart(std::string& word) noexcept {
    if (!word.empty()) {
        const auto ch = static_cast<unsigned char>(word[0]);
        if (ch >= 'a' && ch <= 'z') {
            word[0] = static_cast<char>(ch - ('a' - 'A'));
        }
    }
}

[[nodiscard]] bool endsWithSentencePunct(std::string_view word) noexcept {
    if (word.empty()) {
        return false;
    }
    const char last = word.back();
    return last == '.' || last == '?' || last == '!';
}

} // namespace

std::string normalizeText(std::string_view input, NormalizerOptions options) {
    std::string out;
    out.reserve(input.size());

    bool pendingSpace = false;
    size_t offset = 0;

    while (offset < input.size()) {
        const char32_t cp = utf8::decodeNext(input, offset);

        if (isUnicodeWhitespace(cp)) {
            if (!out.empty()) {
                pendingSpace = true;
            }
            continue;
        }

        if (options.stripControlChars && (cp < 0x20 || cp == 0x7F)) {
            continue;
        }

        if (pendingSpace) {
            out.push_back(' ');
            pendingSpace = false;
        }

        if (options.normalizeSmartQuotes) {
            if (cp == 0x2018 || cp == 0x2019 || cp == 0x201B) {
                out.push_back('\'');
                continue;
            }
            if (cp == 0x201C || cp == 0x201D || cp == 0x201F) {
                out.push_back('"');
                continue;
            }
        }

        if (options.normalizeDashes) {
            if (cp == 0x2013 || cp == 0x2014 || cp == 0x2212) {
                out.push_back('-');
                continue;
            }
            if (cp == 0x2026) {
                out.append("...");
                continue;
            }
        }

        utf8::appendCodepoint(cp, out);
    }

    return out;
}

std::vector<std::string> tokenizeWords(std::string_view input, NormalizerOptions options) {
    const std::string normalized = normalizeText(input, options);
    std::vector<std::string> words;
    if (normalized.empty()) {
        return words;
    }

    size_t start = 0;
    while (start < normalized.size()) {
        const size_t space = normalized.find(' ', start);
        if (space == std::string::npos) {
            words.emplace_back(normalized.substr(start));
            break;
        }
        if (space > start) {
            words.emplace_back(normalized.substr(start, space - start));
        }
        start = space + 1;
    }

    return words;
}

WordGenerator::WordGenerator(TextModifiers modifiers) {
    reset(modifiers);
}

void WordGenerator::reset(TextModifiers modifiers) {
    m_modifiers = modifiers;
    m_capitalizeNext = true;
    if (m_modifiers.seed != 0) {
        m_rng.seed(m_modifiers.seed);
    } else {
        std::random_device rd;
        const uint64_t s = (static_cast<uint64_t>(rd()) << 32) ^ static_cast<uint64_t>(rd());
        m_rng.seed(s != 0 ? s : 0x9E3779B97F4A7C15ULL);
    }
}

std::vector<std::string> WordGenerator::transform(std::span<const std::string> rawWords) {
    std::vector<std::string> out;
    out.reserve(rawWords.size());

    if (!m_modifiers.punctuation && !m_modifiers.numbers) {
        for (const auto& w : rawWords) {
            if (!w.empty()) {
                out.push_back(w);
            }
        }
        return out;
    }

    std::uniform_int_distribution<int> pct(0, 99);
    std::uniform_int_distribution<int> digitLenDist(1, 4);
    std::uniform_int_distribution<int> digitDist(0, 9);
    std::uniform_int_distribution<int> nonZeroDigitDist(1, 9);

    static constexpr std::array<char, 8> kPunctMarks = {'.', '.', '.', ',', ',', '?', '!', ';'};
    std::uniform_int_distribution<size_t> punctDist(0, kPunctMarks.size() - 1);

    for (size_t i = 0; i < rawWords.size(); ++i) {
        if (rawWords[i].empty()) {
            continue;
        }

        // Inject a realistic 1-4 digit number ~10% of the time when numbers are enabled.
        if (m_modifiers.numbers && i > 0 && pct(m_rng) < 10) {
            const int len = digitLenDist(m_rng);
            std::string num;
            num.reserve(static_cast<size_t>(len));
            num.push_back(static_cast<char>('0' + nonZeroDigitDist(m_rng)));
            for (int d = 1; d < len; ++d) {
                num.push_back(static_cast<char>('0' + digitDist(m_rng)));
            }
            out.push_back(std::move(num));
            if (out.size() >= rawWords.size()) {
                break;
            }
            continue;
        }

        std::string word = rawWords[i];

        if (m_modifiers.punctuation) {
            if (m_capitalizeNext) {
                capitalizeAsciiStart(word);
                m_capitalizeNext = false;
            }

            const int roll = pct(m_rng);
            if (roll < 22) {
                const char mark = kPunctMarks[punctDist(m_rng)];
                word.push_back(mark);
                if (mark == '.' || mark == '?' || mark == '!') {
                    m_capitalizeNext = true;
                }
            } else if (roll < 26) {
                word = "\"" + word + "\"";
            } else if (roll < 28) {
                word = "(" + word + ")";
            } else if (endsWithSentencePunct(word)) {
                m_capitalizeNext = true;
            }
        }

        out.push_back(std::move(word));
    }

    return out;
}

} // namespace typr::detail
