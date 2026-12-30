#include "whirley.h"
#include <cmath>
#include <stdexcept>

namespace {
void geometry(int center, int halfWidth)
{
    if (center < halfWidth-100 || center > 980 || halfWidth < 101 || halfWidth > 245) { throw std::invalid_argument("Unsupported Whirley geometry"); }
}
}
Whirley Whirley::spawn(int center, int halfWidth, int speedRank, unsigned newColor, const NextRandom& next)
{
    geometry(center,halfWidth);
    if (speedRank < 0 || speedRank > 100 || newColor < 1 || newColor > 20) { throw std::invalid_argument("Unsupported Whirley setup"); }
    Whirley result;
    const bool left = (next()&1) != 0;
    const unsigned offset = next()%unsigned(halfWidth-100);
    // Native stores this integer through an unsigned conversion, including a
    // +2^32 correction for negative results. Normal Endless geometry is positive.
    const int position = left ? center-int(offset) : center+int(offset);
    result.x_ = float(std::uint32_t(position));
    result.eggType_ = newColor;
    if (speedRank) {
        result.maximumX_ = 1;
        for (int i = 0; i < speedRank; ++i) {
            result.maximumX_ = float(double(result.maximumX_)*double(1.2f));
            result.maximumY_ = float(double(result.maximumY_)+double(0.35f));
        }
        if (result.maximumY_ > 12) { result.maximumY_ = 12; }
        if ((next()&1) == 0) { result.maximumX_ = -result.maximumX_; result.vx_ = result.maximumX_; }
    }
    return result;
}
Whirley::Point Whirley::carryCenter() const
{
    constexpr Point offsets[] = {{0,0},{-1,1},{-2,2},{-3,2},{-4,2},{-3,2},
        {-3,1},{-3,1},{-3,0},{-3,0},{-2,0},{-1,0}};
    const auto offset = offsets[int(frame_)];
    const double x = vx_ < 0 ? double(x_)+offset.x+11.0 : double(x_)-11.0-offset.x;
    return {int(x),int(double(y_)+offset.y+48.0)};
}
unsigned Whirley::probe(int x, int y, bool mark)
{
    if (!previewProbe(x,y)) { return 0; }
    if (mark) { shotPending_ = true; }
    return 8;
}
unsigned Whirley::previewProbe(int x, int y) const
{
    return alive_ && boundsValid_ && x >= bounds_.left && x <= bounds_.right && y >= bounds_.top && y <= bounds_.bottom ? 8u : 0u;
}
void Whirley::stop() { vx_ = vy_ = maximumX_ = maximumY_ = 0; }
Whirley::Events Whirley::update(int center, int halfWidth)
{
    geometry(center,halfWidth);
    Events events;
    if (!alive_) { return events; }
    const auto egg = carryCenter();
    if (shotPending_) {
        phase_ = Phase::Shot; shotPending_ = false;
        events.shot = true; events.shotEggCenter = egg;
    }
    if (phase_ != Phase::Shot) {
        bounds_ = {egg.x-22,egg.y-22,egg.x+22,egg.y+22}; boundsValid_ = true;
        if (std::abs(vy_) < maximumY_) { vx_ = maximumX_; vy_ = -maximumY_; phase_ = Phase::Flying; }
    } else { bounds_.right = -100; }
    switch (phase_) {
    case Phase::Arriving:
        y_ = float(double(y_)+double(vy_));
        vy_ = float(double(vy_)*double(0.9f));
        break;
    case Phase::Flying: {
        const double nextX = double(x_)+double(vx_);
        x_ = float(nextX); y_ = float(double(y_)+double(vy_));
        if (nextX >= center+halfWidth-50) { vx_ = -std::abs(vx_); }
        if (x_ <= center-halfWidth+50) { vx_ = std::abs(vx_); }
        break;
    }
    case Phase::Shot:
        frame_ += 1.f; y_ -= 7.f; break;
    }
    const double nextFrame = double(frame_)+0.25;
    frame_ = float(nextFrame >= 12 ? nextFrame-12 : nextFrame);
    if (y_ < -50) {
        alive_ = false;
        if (phase_ == Phase::Shot) { events.removedShot = true; }
        else { events.escaped = true; }
    }
    return events;
}
