#pragma once
#include "fossil_round.h"

// Movement stage 0x40A770, after common updates. Entrance, loss, fragment
// animation, Museum and transition clocks are separate owners.
class FossilMotion {
public:
    struct Gates {
        std::uint8_t fragmentActive364 = 0, ready256 = 0;
        unsigned dangerTicks = 0, bonusMask = 0;
    };
    explicit FossilMotion(const FossilRoundConfig& config);
    void configureFragment(const FossilRoundConfig& config); // Retain impulse584 and shift616.
    void timerElapsed(); // Strategic writes33; Panic raises continuous speed.
    void setImpulse(float value);
    unsigned updatePlaying(FossilField& field, GridHatchMarks& marks, Gates gates,
        const GridDynamites::NextRandom& next); // Number of inserted row pairs.
    float fallSpeed() const { return fallSpeed_; }
    float impulse() const { return impulse_; }
    int remainingShift() const { return remainingShift_; }
private:
    friend struct StompedSnapshotCodec;
    FossilMode mode_;
    float fallSpeed_ = 0, fallSpeedUp_ = 0, impulse_ = 0;
    int remainingShift_ = 0;
};
