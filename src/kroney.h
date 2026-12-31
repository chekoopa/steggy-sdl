#pragma once
#include <cstdint>

// Kroney constructor/set-duration/Update: 0x42B3A0 / 0x42B3E0 / 0x42B420.
// The host owns focus/pause and calls update once per game tick. This model
// emits events; it does not play audio or create Whirley.
class Kroney {
    friend struct StompedSnapshotCodec;
public:
    enum class Phase { Normal, Flip };
    enum class Alarm { None, First, Second, Alternate };
    struct Events {
        bool elapsed = false; // Native true return: caller may create Whirley.
        bool threeSecondWarning = false;
        Alarm alarm = Alarm::None;
    };
    explicit Kroney(float seconds = 60);
    // Native duration change keeps body Y and the existing sand fraction;
    // the latter is hidden during Flip and reset at completion.
    void setDuration(float seconds);
    Events update(bool started, std::uint8_t lost304 = 0);
    Phase phase() const { return phase_; }
    float frame() const { return frame_; }
    float bodyY() const { return bodyY_; }
    float sandFraction() const { return sandFraction_; }
    float remaining() const { return remaining_; }
    float duration() const { return duration_; }
    bool alertVisible() const { return alertVisible_; }
    bool soundLoopDesired() const { return soundLoopDesired_; } // Strict 3<remaining<5.
    bool faceAt5580() const { return remaining_ > 5.f; } // 0x42B9BA, other face at +5548.
    bool ringingPose() const { return remaining_ > 2.25f && remaining_ < 3.f; }
    void setAlternateAlarm43(bool value) { alternateAlarm43_ = value; }
    bool alternateAlarm43() const { return alternateAlarm43_; }
private:
    Phase phase_ = Phase::Normal;
    float frame_ = 0, bodyY_ = -100, sandFraction_ = 0;
    float remaining_ = 10, alarmCountdown_ = 0, duration_ = 10;
    bool initialFlip_ = false, alertVisible_ = false, secondAlarm_ = false;
    bool alternateAlarm43_ = false, soundLoopDesired_ = false;
};
