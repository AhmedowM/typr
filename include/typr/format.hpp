/**
 * @file format.hpp
 * @brief Pure text-chunking utility for splitting long passages into typing segments.
 */
#pragma once

#include <typr/export.h>

#include <cstddef>
#include <string>
#include <string_view>

namespace typr {

/**
 * @brief Extract the first logical typing chunk from @p text not exceeding @p maxBytes.
 *
 * Prefers breaking on sentence-ending punctuation (@c '.', @c '!', @c '?'),
 * falling back to whitespace, and finally snapping to a valid UTF-8 codepoint
 * boundary so multi-byte characters are never split.
 *
 * @param text     Input UTF-8 text.
 * @param maxBytes Maximum byte length of the returned chunk.
 * @return Formatted UTF-8 chunk (empty if @p text is empty or @p maxBytes == 0).
 */
[[nodiscard]] TYPR_API std::string formatChunk(std::string_view text, size_t maxBytes);

} // namespace typr
