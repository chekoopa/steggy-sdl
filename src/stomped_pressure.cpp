#include "stomped_pressure.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace {
std::uint32_t tailWord(const StompedGrid& grid, unsigned offset)
{
    std::uint32_t value = 0;
    for (unsigned i = 0; i < 4; ++i) { value |= std::uint32_t(grid.serializedTail[offset+i]) << (8*i); }
    return value;
}
void validate(const StompedGrid& grid)
{
    if (!std::isfinite(grid.originY) || std::abs(grid.originY) > 10000 ||
        !std::isfinite(grid.lastRow) || grid.lastRow < -1 || grid.lastRow >= StompedGrid::rows) {
        throw std::invalid_argument("Unsupported Stomped pressure geometry");
    }
}
}
void StompedPressure::reset(int interval, const StompedGrid& grid)
{
    validate(grid);
    const auto danger = tailWord(grid,12), flashTicks = tailWord(grid,17);
    if (interval < 3 || danger > 1000000 || flashTicks > 25) {
        throw std::invalid_argument("Unsupported Stomped pressure counters");
    }
    interval_ = remaining_ = interval;
    meter_ = meterTarget_ = 0;
    targetY_ = grid.originY;
    impulse_ = 0;
    cachedBottom_ = int(int(double(grid.lastRow)*33.0-16.0)+double(grid.originY));
    descending_ = false;
    dangerTicks_ = danger;
    flashTicks_ = flashTicks;
    flash_ = grid.serializedTail[16] != 0;
    gameOverAlpha_ = 0;
    phase_ = Phase::Playing;
}
void StompedPressure::loadEntry(int interval, const StompedGrid& grid, bool reloaded)
{
    const int remaining = remaining_, meter = meter_, target = meterTarget_;
    const float impulse = impulse_;
    reset(interval,grid);
    if (!reloaded) { remaining_ = remaining; targetY_ = -100.f; } // 0x40FDA7; offscreen Y is separate.
    meter_ = meter; meterTarget_ = target;
    impulse_ = impulse;
}
void StompedPressure::setImpulse(float speed)
{
    if (!std::isfinite(speed) || std::abs(speed) > 1000.f) { throw std::invalid_argument("Unsupported Stomped impulse"); }
    impulse_ = speed;
}
void StompedPressure::setTutorialCounters(int interval, int remaining)
{
    if (interval < 3 || interval > 1000000 || remaining < 0 || remaining > 1000000) {
        throw std::invalid_argument("Unsupported Tutorial Stomped counters");
    }
    interval_ = interval; remaining_ = remaining;
}
void StompedPressure::completedShot(const StompedGrid& grid)
{
    validate(grid);
    // 0x40F030 runs after insertion/matching, even when the shot makes a match.
    if (--remaining_ <= 0) {
        remaining_ = interval_;
        descending_ = true;
        targetY_ = grid.originY+33.f;
    }
    meterTarget_ = int(132.0-double(remaining_-1)/double(interval_-1)*132.0);
}
void StompedPressure::updateMeter()
{
    if (meter_ > meterTarget_) { --meter_; }
    else if (meter_ < meterTarget_) { ++meter_; }
}
void StompedPressure::beginTick(StompedGrid& grid, int boardWidth, unsigned bonusMask, const OnCrush& onCrush)
{
    beginGridTick(grid,boardWidth,bonusMask,true,onCrush);
}
void StompedPressure::beginArrivalTick(StompedGrid& grid, int boardWidth)
{
    beginGridTick(grid,boardWidth,0,false,{});
}
void StompedPressure::beginGridTick(StompedGrid& grid, int boardWidth, unsigned bonusMask, bool checkLoss, const OnCrush& onCrush)
{
    validate(grid);
    if (boardWidth < 57 || boardWidth > 490) { throw std::invalid_argument("Unsupported Stomped pressure width"); }
    updateMeter();
    cachedBottom_ = int(int(double(grid.lastRow)*33.0-16.0)+double(grid.originY));
    // 0x4174C0 samples the warning clocks even in destructive grid mode.
    if (cachedBottom_ <= 352) { dangerTicks_ = 0; }
    else {
        if (dangerTicks_ == 0) { flash_ = true; flashTicks_ = 0; }
        ++dangerTicks_;
    }
    if (++flashTicks_ > 25) { flashTicks_ = 0; flash_ = !flash_; }
    if (phase_ != Phase::Playing) {
        // 0x416E30: destructive grid mode starts on the tick AFTER the loss flag.
        // It continues in Game Over until the result panel suspends the board.
        for (int row = 0; double(row) <= grid.lastRow; ++row) {
            if (int(double(grid.originY))+row*33 < 352) { continue; }
            for (int col = 0; col < boardWidth/33+1; ++col) {
                auto& cell = grid.cells[std::size_t(col*StompedGrid::rows+row)];
                const auto type = cell & 255;
                if (type > 0 && type < 50) {
                    if (onCrush) { onCrush({col,row},cell); }
                    cell &= 0xfffffe00u;
                }
            }
        }
        return;
    }
    // 0x406AA0: strict >325, checked before the projectile can rescue the grid this tick.
    if (checkLoss && dangerTicks_ > 325 && !(bonusMask & 16)) { phase_ = Phase::Crushing; }
}
void StompedPressure::applyRaise(StompedGrid& grid, unsigned bonusMask) const
{
    // 0x411AC7: use the bottom cached before projectiles; do not clamp the new Y.
    if ((bonusMask & 16) && cachedBottom_ > -43) {
        // 0x411ADF..0x411AF7: x87 C0/C2 selects 0.05 below zero, otherwise 0.1.
        const float speed = grid.originY < 0.f ? 0.05f : 0.1f;
        grid.originY = float(double(grid.originY)-double(speed));
    }
}
void StompedPressure::finishTick(StompedGrid& grid)
{
    if (phase_ == Phase::GameOver) {
        gameOverAlpha_ = std::min(255u,gameOverAlpha_+2);
    } else if (phase_ == Phase::Crushing) {
        grid.originY += 32.f;
        if (grid.originY > 496.f) {
            grid.originY = 496.f;
            phase_ = Phase::GameOver;
            gameOverAlpha_ = 0;
        }
    } else if (dangerTicks_ == 0) {
        if (impulse_ == 0) { finishArrivalTick(grid); }
        else {
            grid.originY = float(double(grid.originY)-double(impulse_));
            // x87 stores float, but compares the unrounded product (0x411D0E).
            const double next = double(impulse_)*double(0.95f);
            impulse_ = next < 1.0 ? 0.f : float(next);
        }
    }
}
void StompedPressure::finishArrivalTick(StompedGrid& grid)
{
    if (descending_) {
        if (grid.originY >= targetY_) { descending_ = false; }
        else { grid.originY += 2.f; } // 33-pixel target deliberately overshoots to 34.
    }
}
