#pragma once
#include "image_loader.h"
#include <array>

enum class HighScoreMode { Stomped, Endless, Fossil, TimeTrial };

struct HighScoreEntry {
    std::int32_t tag = -1; // Preserved first word of the original record; not drawn.
    std::string name;
    std::int32_t score = 0;
};
struct HighScoreTable {
    HighScoreMode mode;
    std::array<HighScoreEntry,5> entries;
    static HighScoreTable defaults(HighScoreMode mode);
    static HighScoreTable parse(HighScoreMode mode, const std::vector<std::uint8_t>& bytes);
    std::string valueText(std::size_t row) const;
};
struct HighScores {
    std::array<HighScoreTable,4> tables;
    std::vector<std::string> errors;
    static HighScores load(const ImageLoader& resources);
};
