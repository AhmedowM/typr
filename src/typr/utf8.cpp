#include "utf8.hpp"

namespace typr::utf8 {

char32_t decodeNext(std::string_view text, size_t& offset) noexcept {
    if (offset >= text.size()) {
        return 0;
    }

    const auto b0 = static_cast<uint8_t>(text[offset]);
    if (b0 < 0x80) {
        offset += 1;
        return static_cast<char32_t>(b0);
    }

    auto isCont = [&](size_t idx) noexcept -> bool {
        return idx < text.size() && (static_cast<uint8_t>(text[idx]) & 0xC0) == 0x80;
    };

    if ((b0 & 0xE0) == 0xC0) {
        if (isCont(offset + 1)) {
            const char32_t cp = (static_cast<char32_t>(b0 & 0x1F) << 6) |
                                static_cast<char32_t>(static_cast<uint8_t>(text[offset + 1]) & 0x3F);
            if (cp >= 0x80) {
                offset += 2;
                return cp;
            }
        }
        offset += 1;
        return 0xFFFD;
    }

    if ((b0 & 0xF0) == 0xE0) {
        if (isCont(offset + 1) && isCont(offset + 2)) {
            const char32_t cp = (static_cast<char32_t>(b0 & 0x0F) << 12) |
                                (static_cast<char32_t>(static_cast<uint8_t>(text[offset + 1]) & 0x3F) << 6) |
                                static_cast<char32_t>(static_cast<uint8_t>(text[offset + 2]) & 0x3F);
            if (cp >= 0x800 && (cp < 0xD800 || cp > 0xDFFF)) {
                offset += 3;
                return cp;
            }
        }
        offset += 1;
        return 0xFFFD;
    }

    if ((b0 & 0xF8) == 0xF0) {
        if (isCont(offset + 1) && isCont(offset + 2) && isCont(offset + 3)) {
            const char32_t cp = (static_cast<char32_t>(b0 & 0x07) << 18) |
                                (static_cast<char32_t>(static_cast<uint8_t>(text[offset + 1]) & 0x3F) << 12) |
                                (static_cast<char32_t>(static_cast<uint8_t>(text[offset + 2]) & 0x3F) << 6) |
                                static_cast<char32_t>(static_cast<uint8_t>(text[offset + 3]) & 0x3F);
            if (cp >= 0x10000 && cp <= 0x10FFFF) {
                offset += 4;
                return cp;
            }
        }
        offset += 1;
        return 0xFFFD;
    }

    offset += 1;
    return 0xFFFD;
}

std::vector<char32_t> decodeAll(std::string_view text) {
    std::vector<char32_t> out;
    out.reserve(text.size());
    size_t offset = 0;
    while (offset < text.size()) {
        out.push_back(decodeNext(text, offset));
    }
    return out;
}

void appendCodepoint(char32_t cp, std::string& out) {
    if (cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) {
        cp = 0xFFFD;
    }
    if (cp < 0x80) {
        out.push_back(static_cast<char>(cp));
    } else if (cp < 0x800) {
        out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp < 0x10000) {
        out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else {
        out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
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
    size_t count = 0;
    while (offset < text.size() && count < codepointIndex) {
        (void)decodeNext(text, offset);
        ++count;
    }
    return offset;
}

} // namespace typr::utf8
