#pragma once

#include "egg_resolution.h"
#include <utility>

struct TimedBonusCollection {
    float x, y, vx, vy;
    unsigned ticks = 20;
    unsigned type = 1;
};
struct TimedBonusEffect {
    int remaining = 6000, blinkTicks = 0;
    unsigned radius = 0, offset;
    bool visible = true;
    unsigned type = 1;
};
// Bonuses 1..5: lightbulb, x2/x3/x4 and raise. Shared original collection/effect path.
class TimedBonuses {
public:
    static constexpr bool supports(unsigned type) { return type <= 5; } // Includes ordinary eggs (0).
    void collect(const RemovedEgg& egg, const StompedGrid& grid, int width);
    void updateActive(); // Before projectile updates; computes this tick's bonus flag.
    void updateScene(); // Moving collection icons and the shared rotation clock.
    void clearEffects(); // Winning branch clears active effects, not in-transit icons.
    bool active(unsigned type = 1) const { return type >= 1 && type <= 5 && (mask_ & (1u << (type-1))); }
    unsigned mask() const { return mask_; }
    const std::vector<TimedBonusCollection>& collections() const { return collections_; }
    const std::vector<TimedBonusEffect>& effects() const { return effects_; }
    std::pair<int,int> orbitPosition(const TimedBonusEffect& effect, int centerX) const;
private:
    std::vector<TimedBonusCollection> collections_;
    std::vector<TimedBonusEffect> effects_;
    unsigned angle_ = 0, nextOffset_ = 0;
    unsigned mask_ = 0;
};
