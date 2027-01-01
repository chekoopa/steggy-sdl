#pragma once
#include "egg_queue.h"

// Fossil next-charge 0x4084B0; its reward tree differs from Endless.
class FossilEggQueue {
public:
    explicit FossilEggQueue(unsigned pendingBonus = 1);
    QueuedEgg next(const StompedGrid& grid, EggRandomSource& random, int cachedBottom);
    // 0x40C9EE: select the type, discard the temporary bonus, restore pending.
    QueuedEgg initialCharge(const StompedGrid& grid, EggRandomSource& random, int cachedBottom);
    void fired(unsigned type);
    void reward() { pendingBonus_ = 20; }
    void setPendingBonus(unsigned value);
    unsigned pendingBonus() const { return pendingBonus_; }
private:
    friend struct StompedSnapshotCodec;
    int excluded_ = -1, previous_ = -1;
    unsigned pendingBonus_ = 1;
};
