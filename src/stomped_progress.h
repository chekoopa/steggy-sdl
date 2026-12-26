#pragma once

struct StompedSnapshotCodec;

#include "stomped_levels.h"

// Round sequencing and the 0x411630 clearing clock, one update per 10 ms.
class StompedProgress {
    friend struct StompedSnapshotCodec;
public:
    StompedProgress(const StompedLevels& levels, int difficulty);
    static unsigned countOrdinaryEggs(StompedGrid& grid, int boardWidth);
    void fired() { fired_ = true; }
    bool hasFired() const { return fired_; }
    bool beginClear(StompedGrid& grid, int boardWidth);
    bool updateClear(StompedGrid& grid); // Ready to advance at settlement counter 400.
    void advance();
    bool clearing() const { return clearing_; }
    unsigned fade() const { return fade_; }
    unsigned settlementTicks() const { return settlementTicks_; }
    std::size_t index() const { return index_; }
    std::size_t nextIndex() const { return index_+1 < count_ ? index_+1 : first_; }
    std::uint64_t roundNumber() const { return roundNumber_; }
    std::uint64_t cycles() const { return cycles_; }
    int interval(int base) const;
private:
    std::size_t first_, index_, count_;
    std::uint64_t roundNumber_ = 1, cycles_ = 0;
    bool fired_ = false, clearing_ = false;
    unsigned fade_ = 0, settlementTicks_ = 0;
    int cachedBottom_ = 0;
};
