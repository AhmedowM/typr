/**
 * @file text_pipeline.hpp
 * @brief Internal text normalization, word tokenization, and deterministic modifier generation.
 */
#pragma once

#include <typr/engine.hpp>

#include <random>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace typr::detail {

[[nodiscard]] std::string normalizeText(
    std::string_view input,
    NormalizerOptions options = {});

[[nodiscard]] std::vector<std::string> tokenizeWords(
    std::string_view input,
    NormalizerOptions options = {});

class WordGenerator {
public:
    explicit WordGenerator(TextModifiers modifiers = {});

    void reset(TextModifiers modifiers);

    [[nodiscard]] std::vector<std::string> transform(std::span<const std::string> rawWords);

    [[nodiscard]] const TextModifiers& modifiers() const noexcept { return m_modifiers; }

private:
    TextModifiers m_modifiers{};
    std::mt19937_64 m_rng{};
    bool m_capitalizeNext = true;
};

} // namespace typr::detail
