#pragma once

struct StompedSnapshotCodec;

#include "egg_resolution.h"
#include <utility>

struct TimedBonusCollection {
    float x, y, vx, vy;
    unsigned ticks = 20;
    unsigned type = 1;
    std::uint64_t drawOrder = 0;
};
struct TimedBonusEffect {
    int remaining = 6000, blinkTicks = 0;
    unsigned radius = 0, offset;
    bool visible = true;
    unsigned type = 1;
};
struct BonusScoreAward {
    unsigned type, multiplierMask;
};
// Shared collection/effect path for bonus IDs 1..10. Width flags are inert in Stomped.
class TimedBonuses {
    friend struct StompedSnapshotCodec;
public:
    static constexpr bool supports(unsigned type) { return type <= 10; } // Includes ordinary eggs (0).
    void collect(const RemovedEgg& egg, const StompedGrid& grid, int width, std::uint64_t drawOrder = 0);
    void collectTo(const RemovedEgg& egg, const StompedGrid& grid, int width, int targetX, int targetY, std::uint64_t drawOrder = 0);
    // Point bonuses use the flags accumulated BEFORE their position in the active list.
    std::vector<BonusScoreAward> updateActive(unsigned radiusLimit = 45); // Before projectile updates. Endless uses 65.
    void updateScene(); // Moving collection icons and the shared rotation clock.
    void clearEffects(); // Winning branch clears active effects, not in-transit icons.
    bool active(unsigned type = 1) const { return type >= 1 && type <= 7 && (mask_ & (1u << (type-1))); }
    unsigned mask() const { return mask_; }
    const std::vector<TimedBonusCollection>& collections() const { return collections_; }
    const std::vector<TimedBonusEffect>& effects() const { return effects_; }
    std::pair<int,int> orbitPosition(const TimedBonusEffect& effect, int centerX, int centerY = 190) const;
private:
    std::vector<TimedBonusCollection> collections_;
    std::vector<TimedBonusEffect> effects_;
    unsigned angle_ = 0, nextOffset_ = 0;
    unsigned mask_ = 0;
};
