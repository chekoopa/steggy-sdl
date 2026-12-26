#pragma once
#include "image_loader.h"
#include <array>
#include <filesystem>

enum class HighScoreMode { Stomped, Endless, Fossil, TimeTrial };

struct HighScoreEntry {
    std::int32_t tag = -1; // Original GetTickCount session id; not drawn.
    std::string name;
    std::int32_t score = 0;
};
struct HighScoreTable {
    HighScoreMode mode;
    std::array<HighScoreEntry,5> entries;
    static HighScoreTable defaults(HighScoreMode mode);
    static HighScoreTable parse(HighScoreMode mode, const std::vector<std::uint8_t>& bytes);
    std::string valueText(std::size_t row) const;
    bool qualifies(std::int32_t score, std::int32_t tag) const;
    bool insert(HighScoreEntry entry);
    std::vector<std::uint8_t> serialize() const;
};
struct HighScores {
    std::array<HighScoreTable,4> tables;
    std::vector<std::string> errors;
    static HighScores load(const ImageLoader& resources, const std::filesystem::path& directory = {});
};

void saveHighScoreTable(const std::filesystem::path& directory, const HighScoreTable& table);
std::string loadLastScoreName(const std::filesystem::path& directory);
void saveLastScoreName(const std::filesystem::path& directory, const std::string& name);
