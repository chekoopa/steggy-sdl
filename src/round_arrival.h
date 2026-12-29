#pragma once

struct StompedSnapshotCodec;

#include "stomped_levels.h"

// 0x411740: geometry settling, title fade/hold and the one-time grid reload.
class RoundArrival {
    friend struct StompedSnapshotCodec;
public:
    RoundArrival(int width, int offset) : width_(width), offset_(offset) {}
    void beginInitial(StompedGrid& grid);
    void begin(int targetWidth, int targetOffset, StompedGrid& grid);
    bool update(StompedGrid& grid, const StompedGrid& source); // True on the one-time body reload.
    void updatePlaying(bool fired);
    void beginClear() { titleAlpha_ = 0; }
    static float offscreenY(const StompedGrid& grid);
    bool active() const { return active_; }
    // 0x41082B arms +176 after advancing. The first entry update consumes it
    // before 0x411740 suspends gameplay time for the rest of the entrance.
    bool firstTransitionTick() const {
        return active_ && !reloaded_ && !initialSnap_ && settle_ == 0 && titleAlpha_ == 0 && clearedAlpha_ == 255 && hold_ == 10;
    }
    bool gameTimeActive() const { return !active_ || firstTransitionTick(); }
    bool geometryMoving() const { return active_ && !initialSnap_ && (width_ != targetWidth_ || offset_ != targetOffset_); }
    bool grinding() const { return active_ && !initialSnap_ && (geometryMoving() || settle_ == 49); }
    bool inputBlocked() const { return active_ && !reloaded_ && !initialSnap_; }
    int width() const { return width_; }
    int offset() const { return offset_; }
    unsigned titleAlpha() const { return titleAlpha_; }
    unsigned clearedAlpha() const { return clearedAlpha_; }
private:
    int width_, offset_, targetWidth_ = 0, targetOffset_ = 0, settle_ = 0, titleDelay_ = 500;
    unsigned titleAlpha_ = 0, clearedAlpha_ = 0, hold_ = 10;
    bool active_ = false, reloaded_ = false;
    bool initialSnap_ = false; // Native +914, only needed when importing before its first update.
};

// 0x4014F0/0x402C10: replace on tick 56, then raise the new charge for another 56 ticks.
class ChargeSwap {
    friend struct StompedSnapshotCodec;
public:
    void begin() { active_ = pending_ = true; offset_ = 0; }
    bool update(); // True on the replacement tick.
    bool active() const { return active_; }
    int offset() const { return offset_; }
private:
    int offset_ = 0;
    bool active_ = false, pending_ = false;
};
