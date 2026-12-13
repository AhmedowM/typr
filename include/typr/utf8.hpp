/**
 * @file utf8.hpp
 * @brief Self-contained UTF-8 decoding and encoding utilities.
 */
#pragma once

#include <typr/export.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace typr::utf8 {

/**
 * @brief Decode a single UTF-8 codepoint starting at @p text[offset].
 *
 * Invalid byte sequences are replaced with U+FFFD (REPLACEMENT CHARACTER)
 * and advance @p offset by 1 byte so callers always make forward progress.
 *
 * @param text   Input UTF-8 byte sequence.
 * @param offset In/out byte index; advanced past the decoded codepoint.
 * @return Decoded Unicode scalar value, or U+FFFD on invalid UTF-8.
 */
[[nodiscard]] TYPR_API char32_t decodeNext(std::string_view text, size_t& offset) noexcept;

/**
 * @brief Decode an entire UTF-8 string into Unicode codepoints.
 * @param text Input UTF-8 byte sequence.
 * @return Vector of decoded @c char32_t codepoints.
 */
[[nodiscard]] TYPR_API std::vector<char32_t> decodeAll(std::string_view text);

/**
 * @brief Append a single Unicode codepoint encoded as UTF-8 to @p out.
 *
 * Out-of-range or surrogate codepoints are encoded as U+FFFD.
 *
 * @param cp  Unicode codepoint to encode.
 * @param out Destination UTF-8 string to append to.
 */
TYPR_API void appendCodepoint(char32_t cp, std::string& out);

/**
 * @brief Count the number of Unicode codepoints in a UTF-8 string.
 * @param text Input UTF-8 string.
 * @return Number of decoded codepoints.
 */
[[nodiscard]] TYPR_API size_t codepointCount(std::string_view text) noexcept;

/**
 * @brief Return the byte offset of the N-th codepoint in a UTF-8 string.
 * @param text           Input UTF-8 string.
 * @param codepointIndex Zero-based codepoint index.
 * @return Byte offset in @p text, or @c text.size() if @p codepointIndex >= length.
 */
[[nodiscard]] TYPR_API size_t byteOffsetOf(std::string_view text, size_t codepointIndex) noexcept;

} // namespace typr::utf8
