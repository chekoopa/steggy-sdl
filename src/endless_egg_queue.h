#pragma once
#include "egg_queue.h"

// Endless::NextEgg, 0x40CCE0. There is no EGG script or remembered fallback
// color here. The excluded color is the last fired egg, not the last issued one.
class EndlessEggQueue {
    friend struct StompedSnapshotCodec;
public:
    explicit EndlessEggQueue(unsigned pendingBonus = 0);
    QueuedEgg next(const StompedGrid& grid, EggRandomSource& random, int cachedBottom, int warningLine = 352);
    void fired(unsigned type) { excluded_ = int(type); }
    void reward() { pendingBonus_ = 20; }
    void clearReward() { pendingBonus_ = 0; }
    unsigned pendingBonus() const { return pendingBonus_; }
    int excludedType() const { return excluded_; }
private:
    int excluded_ = -1;
    unsigned pendingBonus_ = 0;
};
