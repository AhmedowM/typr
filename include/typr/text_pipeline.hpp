/**
 * @file text_pipeline.hpp
 * @brief Text normalization, word tokenization, and deterministic modifier generation.
 */
#pragma once

#include <typr/export.h>

#include <cstdint>
#include <random>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace typr {

TYPR_MSVC_WARNING_PUSH
TYPR_MSVC_DISABLE_DLL_WARN

/**
 * @brief Configuration for @ref normalizeText() and @ref tokenizeWords().
 */
struct TYPR_API NormalizerOptions {
    bool normalizeSmartQuotes = true; ///< Map curly quotes ('‘'/'’'/'“'/'”') to ASCII '\'' / '"'.
    bool normalizeDashes = true;      ///< Map en/em dashes ('–'/'—') to '-' and ellipsis ('…') to "...".
    bool stripControlChars = true;    ///< Drop ASCII control chars other than whitespace.

    [[nodiscard]] bool operator==(const NormalizerOptions&) const = default;
};

/**
 * @brief Modifiers applied by @ref WordGenerator to raw word streams.
 */
struct TYPR_API TextModifiers {
    bool punctuation = false; ///< Inject sentence capitalization and common punctuation marks.
    bool numbers = false;     ///< Inject realistic 1-4 digit numbers into the word stream.
    uint64_t seed = 0;        ///< Deterministic PRNG seed (0 = non-deterministic entropy).

    [[nodiscard]] bool operator==(const TextModifiers&) const = default;
};

/**
 * @brief Normalize raw UTF-8 text into clean single-space-separated text.
 *
 * Collapses all ASCII and common Unicode whitespace (tabs, newlines, NBSP)
 * into single ASCII spaces, trims leading/trailing whitespace, and optionally
 * converts typographic punctuation to typable ASCII equivalents.
 *
 * @param input   Raw UTF-8 text.
 * @param options Normalization flags.
 * @return Normalized UTF-8 string.
 */
[[nodiscard]] TYPR_API std::string normalizeText(
    std::string_view input,
    NormalizerOptions options = {});

/**
 * @brief Normalize and split UTF-8 text into non-empty words.
 *
 * @param input   Raw UTF-8 text.
 * @param options Normalization flags.
 * @return Vector of normalized UTF-8 words.
 */
[[nodiscard]] TYPR_API std::vector<std::string> tokenizeWords(
    std::string_view input,
    NormalizerOptions options = {});

/**
 * @brief Stateful, seedable generator that augments raw words with punctuation and numbers.
 *
 * Preserves sentence-boundary state across repeated @ref transform() calls so
 * streaming refills in timed tests maintain natural capitalization.
 */
class TYPR_API WordGenerator {
public:
    /**
     * @brief Construct a generator with the given modifiers.
     * @param modifiers Modifier flags and optional deterministic PRNG seed.
     */
    explicit WordGenerator(TextModifiers modifiers = {});

    /**
     * @brief Reset the generator state and PRNG with new modifiers.
     * @param modifiers New modifier flags and seed.
     */
    void reset(TextModifiers modifiers);

    /**
     * @brief Transform a batch of raw words according to the configured modifiers.
     * @param rawWords Input words (typically lowercase, unpunctuated).
     * @return Transformed word list.
     */
    [[nodiscard]] std::vector<std::string> transform(std::span<const std::string> rawWords);

    /** @brief Return the active @ref TextModifiers. */
    [[nodiscard]] const TextModifiers& modifiers() const noexcept { return m_modifiers; }

private:
    TextModifiers m_modifiers{};
    std::mt19937_64 m_rng{};
    bool m_capitalizeNext = true;
};

TYPR_MSVC_WARNING_POP

} // namespace typr
