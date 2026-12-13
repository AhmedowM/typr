/**
 * @file utf8.hpp
 * @brief Internal self-contained UTF-8 decoding and encoding utilities.
 */
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace typr::utf8 {

[[nodiscard]] char32_t decodeNext(std::string_view text, size_t& offset) noexcept;
[[nodiscard]] std::vector<char32_t> decodeAll(std::string_view text);
void appendCodepoint(char32_t cp, std::string& out);
[[nodiscard]] size_t codepointCount(std::string_view text) noexcept;
[[nodiscard]] size_t byteOffsetOf(std::string_view text, size_t codepointIndex) noexcept;

} // namespace typr::utf8
