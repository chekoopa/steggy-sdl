#pragma once

struct StompedSnapshotCodec;

#include "stomped_levels.h"
#include <optional>

struct RemovedEgg {
    EggCellPosition position;
    std::uint32_t cell; // Preserve bonus/state bits for subsequent effect callbacks.
};
struct EggResolution {
    std::vector<RemovedEgg> matched, detached; // matched also holds cells destroyed by a blast.
    unsigned bombHits = 0; // Blast visits count occupied cells even when type>=50 survives.
    std::vector<EggCellPosition> bombTargets; // Includes surviving occupied cells for explosion sprites.
};

// 0x417BD0 / 0x416B80: grid mutations only; scoring, bonuses and fragments are separate.
EggResolution resolveEggMatch(StompedGrid& grid, EggCellPosition landing, unsigned type);
EggResolution resolveBombBlast(StompedGrid& grid, EggCellPosition landing);
std::vector<RemovedEgg> detachUnanchoredEggs(StompedGrid& grid);

// 0x4147F0 / 0x414840: detached egg, one update per 10 ms.
class FallingEgg {
    friend struct StompedSnapshotCodec;
public:
    FallingEgg(const RemovedEgg& egg, const StompedGrid& grid, int boardWidth);
    bool update(); // false after passing Y=650
    float x() const { return x_; }
    float y() const { return y_; }
    float velocityY() const { return velocity_; }
    unsigned type() const { return cell_ & 255; }
    unsigned bonus() const { return (cell_ >> 9) & 15; }
    std::optional<std::uint64_t> sceneOrder; // Null retains the layer of legacy port snapshots.
private:
    float x_, y_, velocity_ = 0, acceleration_;
    std::uint32_t cell_;
};
