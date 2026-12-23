#pragma once

#include "egg_resolution.h"
#include <utility>

struct LightbulbCollection {
    float x, y, vx, vy;
    unsigned ticks = 20;
};
struct LightbulbEffect {
    int remaining = 6000, blinkTicks = 0;
    unsigned radius = 0, offset;
    bool visible = true;
};
// Bonus 1 only: 0x403C60/0x403CC0 -> 0x4060C0 -> 0x403750/0x4038D0.
class LightbulbBonus {
public:
    void collect(const RemovedEgg& egg, const StompedGrid& grid, int width);
    void updateActive(); // Before projectile updates; computes this tick's bonus flag.
    void updateScene(); // Moving collection icons and the shared rotation clock.
    void clearEffects(); // Winning branch clears active effects, not in-transit icons.
    bool active() const { return active_; }
    const std::vector<LightbulbCollection>& collections() const { return collections_; }
    const std::vector<LightbulbEffect>& effects() const { return effects_; }
    std::pair<int,int> orbitPosition(const LightbulbEffect& effect, int centerX) const;
private:
    std::vector<LightbulbCollection> collections_;
    std::vector<LightbulbEffect> effects_;
    unsigned angle_ = 0, nextOffset_ = 0;
    bool active_ = false;
};
