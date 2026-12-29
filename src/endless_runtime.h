#pragma once
#include "endless_motion.h"
#include "endless_egg_queue.h"
#include "endless_shots.h"
#include "tank.h"
#include "kroney.h"
#include "round_arrival.h"
#include <utility>

// Diagnostic runtime for the verified Endless field/shot stages. This does
// not yet implement scoring, earned bonus activation, Whirley, particle
// callbacks, charge-flash timers, results or native/DSV saves. Initialization
// starts at field generation; whole-application constructor RNG equivalence is
// not claimed. Draw must not call update(); takeDrawRecoil is the explicit
// native per-draw clock and legacy sling drawing may retain its hand state.
class EndlessRuntime {
public:
    explicit EndlessRuntime(int difficulty = 1, std::uint32_t seed = 12345, bool tutorial = false);
    void update();
    void aim(int pointerX, int pointerY); // Coordinates local to the 490x480 field.
    EndlessShotRequest click();
    void setPaused(bool value) { paused_ = value; }
    bool paused() const { return paused_; }
    void setGates(EndlessShotGates value) { gates_ = value; }
    EndlessShotGates gates() const;
    const EndlessShotGates& scriptGates() const { return gates_; } // Excludes derived swap/loss gates.
    void setBonusMask(unsigned value) { bonusMask_ = value; } // Literal diagnostic/Tutor command.
    unsigned bonusMask() const { return bonusMask_; }
    const EndlessField& field() const { return field_; }
    EndlessField& editField() { return field_; } // Explicit script setup, not an ordinary player command.
    const EndlessMotion& motion() const { return motion_; }
    EndlessMotion& editMotion() { return motion_; }
    const EndlessShots& shots() const { return shots_; }
    EndlessShots& shots() { return shots_; } // Legacy sling hand drawing retains local state.
    const Tank& tank() const { return tank_; }
    const Kroney& kroney() const { return kroney_; }
    Kroney& editKroney() { return kroney_; }
    const Kroney::Events& kroneyEvents() const { return kroneyEvents_; }
    std::uint64_t kroneyElapsedEvents() const { return kroneyElapsedEvents_; }
    const std::vector<FallingEgg>& fallingEggs() const { return falling_; }
    const std::vector<EndlessImpact>& impacts() const { return impacts_; }
    const std::vector<RemovedEgg>& crushedEggs() const { return crushed_; }
    std::uint64_t ticks() const { return ticks_; }
    std::uint64_t gameTime() const { return gameTime_; }
    int cachedBottom() const { return cachedBottom_; }
    unsigned dangerTicks() const { return dangerTicks_; }
    bool flash() const { return flash_; }
    int aimAngle() const { return angle_; }
    int recoilY() const { return recoilY_; }
    int takeDrawRecoil(); // Game Over only: applies current Y then halves toward zero.
    std::pair<unsigned,std::uint32_t> randomPreview() const; // Passive test/diagnostic probe.
    void clearScriptedGrid();
    void placeScriptedEgg(EggCellPosition cell, unsigned type, unsigned bonus = 0);
    void beginScriptedCharge(unsigned type);
    void aimScripted(int pointerX, int pointerY);
    bool activeChargeSwap() const { return chargeSwap_.active(); }
private:
    std::optional<QueuedEgg> nextCharge();
    void sampleGrid();
    void removeAttachments(const std::vector<RemovedEgg>& eggs);
    EggRandom random_;
    EndlessField field_;
    EndlessEggQueue queue_;
    EndlessShots shots_;
    EndlessMotion motion_;
    Tank tank_;
    Kroney kroney_;
    Kroney::Events kroneyEvents_;
    EndlessShotGates gates_;
    ChargeSwap chargeSwap_;
    std::optional<QueuedEgg> pendingSwap_;
    unsigned bonusMask_ = 0, dangerTicks_ = 0, flashTicks_ = 0;
    int cachedBottom_ = 0, angle_ = 0, recoilY_ = 0;
    bool paused_ = false, flash_ = false;
    std::uint64_t ticks_ = 0, gameTime_ = 0;
    std::uint64_t kroneyElapsedEvents_ = 0;
    std::vector<FallingEgg> falling_;
    std::vector<EndlessImpact> impacts_;
    std::vector<RemovedEgg> crushed_;
};
