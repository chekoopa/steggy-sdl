#pragma once

struct StompedSnapshotCodec;

#include "stomped_levels.h"
#include <functional>

// Completed-shot pressure and the loss branch, one update per 10 ms.
class StompedPressure {
    friend struct StompedSnapshotCodec;
public:
    enum class Phase { Playing, Crushing, GameOver };
    using OnCrush = std::function<void(EggCellPosition,std::uint32_t)>;
    StompedPressure(int interval, const StompedGrid& grid) { reset(interval,grid); }
    void reset(int interval, const StompedGrid& grid);
    void loadEntry(int interval, const StompedGrid& grid, bool reloaded); // Preserve the native meter across both EGG reads.
    void completedShot(const StompedGrid& grid);
    void beginTick(StompedGrid& grid, int boardWidth, unsigned bonusMask = 0,
        const OnCrush& onCrush = {}); // Before the projectile update.
    void beginArrivalTick(StompedGrid& grid, int boardWidth); // Entry samples danger without evaluating defeat.
    void applyRaise(StompedGrid& grid, unsigned bonusMask) const; // After projectiles, before win/descent.
    void finishTick(StompedGrid& grid); // Movement after the projectile update.
    void finishArrivalTick(StompedGrid& grid); // Entry descends even while the sampled bottom is unsafe.
    void updateMeter();
    void clearRound() { meterTarget_ = 0; remaining_ = 100; descending_ = false; }
    void descendTo(float targetY) { targetY_ = targetY; descending_ = true; }
    void setImpulse(float speed);
    void setTutorialCounters(int interval, int remaining); // Literal game+916/+920, retaining motion/meter.
    Phase phase() const { return phase_; }
    bool lost() const { return phase_ != Phase::Playing; }
    int remaining() const { return remaining_; }
    int meter() const { return meter_; }
    int cachedBottom() const { return cachedBottom_; }
    unsigned dangerTicks() const { return dangerTicks_; }
    bool flash() const { return flash_; }
    unsigned gameOverAlpha() const { return gameOverAlpha_; }
private:
    void beginGridTick(StompedGrid& grid, int boardWidth, unsigned bonusMask, bool checkLoss, const OnCrush& onCrush);
    int interval_ = 3, remaining_ = 3, meter_ = 0, meterTarget_ = 0;
    float targetY_ = 0;
    float impulse_ = 0; // Native game+888, independent of the pending descent target.
    int cachedBottom_ = 0;
    bool descending_ = false, flash_ = false;
    unsigned dangerTicks_ = 0, flashTicks_ = 0, gameOverAlpha_ = 0;
    Phase phase_ = Phase::Playing;
};
