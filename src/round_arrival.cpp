#include "round_arrival.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

float RoundArrival::offscreenY(const StompedGrid& grid)
{
    if (!std::isfinite(grid.lastRow) || grid.lastRow < -1 || grid.lastRow >= StompedGrid::rows) {
        throw std::invalid_argument("Unsupported arrival row range");
    }
    return float(-((double(grid.lastRow)+1.0)*33.0+16.0));
}
void RoundArrival::begin(int targetWidth, int targetOffset, StompedGrid& grid)
{
    if (targetWidth < 57 || targetWidth > 490 || targetOffset < -490 || targetOffset > 490) {
        throw std::invalid_argument("Unsupported arrival geometry");
    }
    targetWidth_ = targetWidth; targetOffset_ = targetOffset;
    settle_ = 0; titleDelay_ = 500; titleAlpha_ = 0; clearedAlpha_ = 255; hold_ = 10;
    active_ = true; reloaded_ = false;
    initialSnap_ = false;
    grid.originY = offscreenY(grid);
}
void RoundArrival::beginInitial(StompedGrid& grid)
{
    // 0x40EA50 sets game+914: the first entry snaps to the record's geometry.
    // It uses the same title/reload/hold clock, without a previous Cleared.
    begin(width_,offset_,grid);
    clearedAlpha_ = 0;
}
bool RoundArrival::update(StompedGrid& grid, const StompedGrid& source)
{
    if (!active_) { return false; }
    if (initialSnap_) {
        width_ = targetWidth_; offset_ = targetOffset_; settle_ = 0; initialSnap_ = false;
    }
    bool changed = false;
    const auto approach = [&](int& value, int target) {
        if (value != target) { changed = true; value += value < target ? 1 : -1; }
    };
    approach(width_,targetWidth_); approach(offset_,targetOffset_);
    if (changed) { settle_ = 50; }
    --settle_;
    const bool busy = changed || settle_ > 0;
    if (titleAlpha_ < 255) { titleAlpha_ = std::min(255u,titleAlpha_+3); }
    else if (hold_) { --hold_; }
    bool reload = false;
    if (!busy && !reloaded_) {
        grid = source;
        grid.originY = offscreenY(source);
        reloaded_ = reload = true;
    }
    active_ = busy || hold_ > 0;
    clearedAlpha_ = clearedAlpha_ > 5 ? clearedAlpha_-5 : 0;
    return reload;
}
void RoundArrival::updatePlaying(bool fired)
{
    if (fired) { titleAlpha_ = titleAlpha_ > 2 ? titleAlpha_-2 : 0; }
    else {
        titleDelay_ = std::max(0,titleDelay_-1);
        if (!titleDelay_ && titleAlpha_) { --titleAlpha_; }
    }
    clearedAlpha_ = clearedAlpha_ > 5 ? clearedAlpha_-5 : 0;
}
bool ChargeSwap::update()
{
    if (!active_) { return false; }
    if (pending_) {
        if (++offset_ > 55) { pending_ = false; return true; }
    } else if (--offset_ <= 0) { offset_ = 0; active_ = false; }
    return false;
}
