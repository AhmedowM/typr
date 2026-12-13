#include <typr/format.hpp>

#include <cctype>
#include <cstdint>

namespace typr {

namespace {

[[nodiscard]] bool isSentenceEnd(char c) noexcept {
    return c == '.' || c == '!' || c == '?';
}

[[nodiscard]] bool isUtf8Continuation(char c) noexcept {
    return (static_cast<uint8_t>(c) & 0xC0u) == 0x80u;
}

[[nodiscard]] size_t snapToUtf8Boundary(std::string_view text, size_t limit) noexcept {
    size_t pos = limit;
    while (pos > 0 && pos < text.size() && isUtf8Continuation(text[pos])) {
        --pos;
    }
    return pos;
}

} // namespace

std::string formatChunk(std::string_view text, size_t maxBytes) {
    if (text.empty() || maxBytes == 0) {
        return {};
    }

    // Trim leading whitespace
    size_t start = 0;
    while (start < text.size() && std::isspace(static_cast<unsigned char>(text[start])) != 0) {
        ++start;
    }
    if (start >= text.size()) {
        return {};
    }

    std::string_view remaining = text.substr(start);
    if (remaining.size() <= maxBytes) {
        while (!remaining.empty() &&
               std::isspace(static_cast<unsigned char>(remaining.back())) != 0) {
            remaining.remove_suffix(1);
        }
        return std::string(remaining);
    }

    // Search backwards within maxBytes for sentence boundary, then whitespace
    const size_t limit = snapToUtf8Boundary(remaining, maxBytes);
    size_t cut = 0;

    for (size_t i = limit; i > 0; --i) {
        if (isSentenceEnd(remaining[i - 1])) {
            cut = i;
            break;
        }
    }

    if (cut == 0) {
        for (size_t i = limit; i > 0; --i) {
            if (std::isspace(static_cast<unsigned char>(remaining[i - 1])) != 0) {
                cut = i - 1;
                break;
            }
        }
    }

    if (cut == 0) {
        cut = limit;
    }

    std::string_view chunk = remaining.substr(0, cut);
    while (!chunk.empty() &&
           std::isspace(static_cast<unsigned char>(chunk.back())) != 0) {
        chunk.remove_suffix(1);
    }
    return std::string(chunk);
}

} // namespace typr
