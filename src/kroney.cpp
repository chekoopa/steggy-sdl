#include "kroney.h"
#include <cmath>
#include <stdexcept>

Kroney::Kroney(float seconds) { setDuration(seconds); }
void Kroney::setDuration(float seconds)
{
    if (!std::isfinite(seconds) || seconds <= 0) { throw std::invalid_argument("Invalid Kroney duration"); }
    duration_ = remaining_ = seconds;
    alarmCountdown_ = float(double(seconds)-2.0);
    phase_ = Phase::Flip; frame_ = 0; initialFlip_ = true;
    secondAlarm_ = false; alertVisible_ = false;
}
Kroney::Events Kroney::update(bool started, std::uint8_t lost304)
{
    Events events;
    if (phase_ == Phase::Flip) {
        const double next = double(frame_)+double(0.3f);
        frame_ = float(next);
        if (next < 14.0) { return events; }
        remaining_ = duration_; frame_ = 0; phase_ = Phase::Normal; sandFraction_ = 0;
        alarmCountdown_ = float(double(duration_)-2.0);
        events.elapsed = !initialFlip_;
        initialFlip_ = false;
        return events;
    }
    const double nextFrame = double(frame_)+double(0.1f);
    frame_ = float(nextFrame < 8.0 ? nextFrame : nextFrame-8.0);
    if (lost304 == 1) {
        const double nextY = double(bodyY_)-20.0;
        bodyY_ = nextY < -500.0 ? -500.f : float(nextY);
    }
    if (bodyY_ < 120.f) { bodyY_ += 1.f; }
    if (started) {
        const float previous = remaining_;
        remaining_ = float(double(remaining_)-double(0.01f));
        events.threeSecondWarning = previous > 3.f && remaining_ < 3.f;
        if (remaining_ <= 0.f) {
            alertVisible_ = false; phase_ = Phase::Flip; frame_ = 0;
        }
        const double nextAlarm = double(alarmCountdown_)-double(0.01f);
        alarmCountdown_ = float(nextAlarm);
        if (nextAlarm < 0.0) {
            events.alarm = alternateAlarm43_ ? Alarm::Alternate : secondAlarm_ ? Alarm::Second : Alarm::First;
            alertVisible_ = true; secondAlarm_ = !secondAlarm_; alarmCountdown_ = 10000.f;
        }
    }
    soundLoopDesired_ = remaining_ > 3.f && remaining_ < 5.f;
    sandFraction_ = float(1.0-double(remaining_)/double(duration_));
    return events;
}
