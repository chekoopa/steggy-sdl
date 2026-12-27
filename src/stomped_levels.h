#pragma once

#include "stomped_catalog.h"

struct EggCellPosition { int column, row; };

struct StompedGrid {
    static constexpr int columns = 15, rows = 100;
    float originY = 0;
    std::array<std::uint32_t, columns * rows> cells{}; // column * 100 + row
    float lastRow = 0;
    // Remaining serialized fields at grid offsets +12 through +18148.
    // Their bytes are preserved until the corresponding runtime behavior is ported.
    std::array<std::uint8_t, 43> serializedTail{};
    std::vector<EggCellPosition> attachments;
    std::uint32_t cell(int column, int row) const;
    std::uint32_t eggTypeLimit() const; // EXE grid +16, serializedTail +8
    void setEggTypeLimit(std::uint32_t value);
};

struct StompedRound {
    std::size_t fileOffset = 0;
    std::int32_t targetWidth = 0, horizontalOffset = 0, intervalParameter = 0;
    float parameter = 0; // Stomped hatch period = int((1-parameter)*10000+100).
    std::string title;
    std::array<std::uint8_t, 256> eggSequence{}, extraSequence{};
    StompedGrid grid;
    std::size_t gridFileOffset = 0; // Native game+592 before the one-time arrival reload.
};

struct StompedLevels {
    StompedSet header;
    std::vector<StompedRound> rounds;
    static StompedLevels parse(const std::vector<std::uint8_t>& bytes, const std::string& resource);
    static StompedLevels load(const ImageLoader& resources, const std::string& resource);
    std::size_t startingRound(int difficulty) const;
};
