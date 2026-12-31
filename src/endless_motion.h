#pragma once
#include "endless_field.h"

// Common entrance 0x406160 and the movement tail of Endless Update 0x40D7B0.
// The host owns pause, grid sampling, projectile updates and descent adaptation;
// these stages remain separate because native Tutorial edits between them.
class EndlessMotion {
    friend struct StompedSnapshotCodec;
public:
    enum class Phase { Playing, Crushing, GameOver };
    struct Result { bool insertedRows = false, beganGameOver = false; };
    void updateEntrance(StompedGrid& grid);
    void applyRaise(EndlessField& field, int cachedBottom, unsigned bonusMask);
    Result finishTick(EndlessField& field, bool started, unsigned dangerTicks,
        const GridDynamites::NextRandom& next);
    void setEntryTarget(int target);
    void setReady(bool value) { ready_ = value; }
    bool ready() const { return ready_; }
    int entryTarget() const { return entryTarget_; }
    void setImpulse(float impulse);
    float impulse() const { return impulse_; }
    void lose() { if (phase_ == Phase::Playing) { phase_ = Phase::Crushing; } }
    Phase phase() const { return phase_; }
    unsigned gameOverAlpha() const { return alpha_; }
private:
    int entryTarget_ = 0;
    bool ready_ = false;
    float impulse_ = 0;
    Phase phase_ = Phase::Playing;
    unsigned alpha_ = 0;
};
