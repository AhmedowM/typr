#include <typr/utf8.hpp>

namespace typr::utf8 {

namespace {
constexpr char32_t kReplacementChar = 0xFFFD;

[[nodiscard]] constexpr bool isContinuation(uint8_t b) noexcept {
    return (b & 0xC0u) == 0x80u;
}
} // namespace

char32_t decodeNext(std::string_view text, size_t& offset) noexcept {
    if (offset >= text.size()) {
        return 0;
    }

    const auto b0 = static_cast<uint8_t>(text[offset]);

    // 1-byte ASCII: 0xxxxxxx
    if (b0 < 0x80u) {
        ++offset;
        return static_cast<char32_t>(b0);
    }

    // 2-byte sequence: 110xxxxx 10xxxxxx (min U+0080)
    if ((b0 & 0xE0u) == 0xC0u) {
        if (offset + 1 < text.size()) {
            const auto b1 = static_cast<uint8_t>(text[offset + 1]);
            if (isContinuation(b1)) {
                const char32_t cp = (static_cast<char32_t>(b0 & 0x1Fu) << 6) |
                                    static_cast<char32_t>(b1 & 0x3Fu);
                if (cp >= 0x80u) {
                    offset += 2;
                    return cp;
                }
            }
        }
        ++offset;
        return kReplacementChar;
    }

    // 3-byte sequence: 1110xxxx 10xxxxxx 10xxxxxx (min U+0800, no surrogates)
    if ((b0 & 0xF0u) == 0xE0u) {
        if (offset + 2 < text.size()) {
            const auto b1 = static_cast<uint8_t>(text[offset + 1]);
            const auto b2 = static_cast<uint8_t>(text[offset + 2]);
            if (isContinuation(b1) && isContinuation(b2)) {
                const char32_t cp = (static_cast<char32_t>(b0 & 0x0Fu) << 12) |
                                    (static_cast<char32_t>(b1 & 0x3Fu) << 6) |
                                    static_cast<char32_t>(b2 & 0x3Fu);
                if (cp >= 0x800u && (cp < 0xD800u || cp > 0xDFFFu)) {
                    offset += 3;
                    return cp;
                }
            }
        }
        ++offset;
        return kReplacementChar;
    }

    // 4-byte sequence: 11110xxx 10xxxxxx 10xxxxxx 10xxxxxx (U+10000..U+10FFFF)
    if ((b0 & 0xF8u) == 0xF0u) {
        if (offset + 3 < text.size()) {
            const auto b1 = static_cast<uint8_t>(text[offset + 1]);
            const auto b2 = static_cast<uint8_t>(text[offset + 2]);
            const auto b3 = static_cast<uint8_t>(text[offset + 3]);
            if (isContinuation(b1) && isContinuation(b2) && isContinuation(b3)) {
                const char32_t cp = (static_cast<char32_t>(b0 & 0x07u) << 18) |
                                    (static_cast<char32_t>(b1 & 0x3Fu) << 12) |
                                    (static_cast<char32_t>(b2 & 0x3Fu) << 6) |
                                    static_cast<char32_t>(b3 & 0x3Fu);
                if (cp >= 0x10000u && cp <= 0x10FFFFu) {
                    offset += 4;
                    return cp;
                }
            }
        }
        ++offset;
        return kReplacementChar;
    }

    ++offset;
    return kReplacementChar;
}

std::vector<char32_t> decodeAll(std::string_view text) {
    std::vector<char32_t> result;
    result.reserve(text.size());
    size_t offset = 0;
    while (offset < text.size()) {
        result.push_back(decodeNext(text, offset));
    }
    return result;
}

void appendCodepoint(char32_t cp, std::string& out) {
    if (cp > 0x10FFFFu || (cp >= 0xD800u && cp <= 0xDFFFu)) {
        cp = kReplacementChar;
    }
    if (cp < 0x80u) {
        out.push_back(static_cast<char>(cp));
    } else if (cp < 0x800u) {
        out.push_back(static_cast<char>(0xC0u | (cp >> 6)));
        out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
    } else if (cp < 0x10000u) {
        out.push_back(static_cast<char>(0xE0u | (cp >> 12)));
        out.push_back(static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
    } else {
        out.push_back(static_cast<char>(0xF0u | (cp >> 18)));
        out.push_back(static_cast<char>(0x80u | ((cp >> 12) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
    }
}

size_t codepointCount(std::string_view text) noexcept {
    size_t count = 0;
    size_t offset = 0;
    while (offset < text.size()) {
        (void)decodeNext(text, offset);
        ++count;
    }
    return count;
}

size_t byteOffsetOf(std::string_view text, size_t codepointIndex) noexcept {
    size_t offset = 0;
    size_t idx = 0;
    while (offset < text.size() && idx < codepointIndex) {
        (void)decodeNext(text, offset);
        ++idx;
    }
    return offset;
}

} // namespace typr::utf8
