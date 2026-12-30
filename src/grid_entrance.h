#pragma once
#include "stomped_levels.h"
#include <cmath>
#include <stdexcept>

// Common game 0x406160: first-shot-independent approach to game+260,
// with truncation when setting game+256. Shared by Endless and Fossil.
inline bool updateGridEntrance(StompedGrid& grid, int targetY, bool ready)
{
    if (!std::isfinite(grid.originY) || std::abs(grid.originY) > 10000 || targetY < -10000 || targetY > 10000) {
        throw std::invalid_argument("Unsupported field entrance");
    }
    const float target = float(targetY);
    if (!ready && grid.originY < target) {
        grid.originY = float((double(target)-double(grid.originY))*double(0.05f)+double(grid.originY));
    }
    return ready || int(grid.originY) >= targetY;
}
