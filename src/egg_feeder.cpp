#include "egg_feeder.h"

#include <algorithm>
#include <cmath>

void EggFeeder::positionHeld(int centerX)
{
    if (held_) { held_->x = float(centerX-97); held_->y = float(double(bob_)+hidden_+424.0); }
}
void EggFeeder::reset(int centerX, std::optional<QueuedEgg> held)
{
    held_.reset(); thrown_.reset(); hidden_ = 0; bob_ = -5; phase_ = 0; throwVy_ = -8;
    blocked_ = !held.has_value();
    invalid_ = selectPending_ = specialAlert_ = false;
    alertTicks_ = 0; alertVisible_ = alertSound_ = false;
    if (held) { held_ = CarriedEgg{*held}; }
    positionHeld(centerX);
}
void EggFeeder::shoot()
{
    if (!held_) { return; }
    thrown_ = held_;
    held_.reset();
    throwVy_ = -8;
    specialAlert_ = false; // 0x437B20 clears +48 only when it actually throws a held egg.
}
std::optional<CarriedEgg> EggFeeder::update(int centerX, bool gameOver, const NextEgg& next, bool active)
{
    alertSound_ = false;
    if (gameOver) { return std::nullopt; }
    if (selectPending_) {
        const auto egg = next(); held_.reset(); selectPending_ = false; blocked_ = !egg;
        if (egg) { held_ = CarriedEgg{*egg}; }
    }
    if (!held_ || invalid_) {
        hidden_ += 8;
        if (hidden_ > 160 && !blocked_) {
            const auto egg = next();
            held_.reset(); invalid_ = false;
            if (egg) { held_ = CarriedEgg{*egg}; }
            else { blocked_ = true; }
        }
    } else { hidden_ = std::max(0.f,hidden_-8.f); }
    phase_ = (phase_+5)%360;
    const double radians = double(3.1415925f)*phase_/180.0;
    bob_ = float(double(float(-std::cos(radians)))*5.0);
    positionHeld(centerX);
    std::optional<CarriedEgg> delivered;
    if (thrown_) {
        thrown_->x += 4;
        thrown_->y += throwVy_;
        throwVy_ += 0.75f;
        if (thrown_->x >= float(centerX+16)) {
            delivered = *thrown_;
            thrown_.reset();
        }
    }
    // Both passes use the same clock, in this order (0x438010 / 0x4381D4).
    if (hidden_ <= 0 && active && specialAlert_ && --alertTicks_ <= 0) {
        alertVisible_ = !alertVisible_; alertTicks_ = 35;
        alertSound_ = alertVisible_;
    }
    if (--alertTicks_ <= 0) { alertVisible_ = !alertVisible_; alertTicks_ = 5; }
    return delivered;
}
