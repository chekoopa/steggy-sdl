#pragma once
#include "time_trial_field.h"
#include "time_trial_motion.h"
#include "endless_shots.h"
#include "egg_effects.h"
#include "tank.h"
#include "timed_bonuses.h"
#include <algorithm>

struct AudioSink;

// Actual Time Trial: finite field, no Kroney, no loss, no row insertion.
class TimeTrialRuntime {
    friend struct CommonGameplayEffects;
public:
    enum class Phase { Playing, GameOver };
    explicit TimeTrialRuntime(int difficulty=1,std::uint32_t seed=12345,bool tutorial=false);
    TimeTrialRuntime(int difficulty,EggRandom random,bool tutorial=false);
    void update();
    void aim(int localX,int y);
    void aimScripted(int localX,int y);
    EndlessShotRequest click();
    // Transient output binding. No audio state enters a port/native save.
    void setAudio(AudioSink* audio) { audio_=audio; }
    void setPaused(bool value) { paused_=value; }
    bool paused() const { return paused_; }
    bool isTutorial() const { return tutorial_; }
    void setGates(EndlessShotGates value) { gates_=value; }
    EndlessShotGates gates() const;
    const EndlessShotGates& scriptGates() const { return gates_; }
    const TimeTrialField& field() const { return field_; }
    TimeTrialField& editField() { return field_; }
    const TimeTrialMotion& motion() const { return motion_; }
    TimeTrialMotion& editMotion() { return motion_; }
    bool ready() const { return motion_.ready(); }
    const EndlessShots& shots() const { return shots_; }
    EndlessShots& shots() { return shots_; }
    const Tank& tank() const { return tank_; }
    const GridHatchMarks& hatchMarks() const { return field_.hatchMarks; }
    const TimedBonuses& bonuses() const { return bonuses_; }
    unsigned bonusMask() const { return 0; }
    std::pair<int,int> bonusTarget() const { return {0,0}; }
    const std::vector<BonusScoreAward>& pointAwards() const { return pointAwards_; }
    const std::vector<EndlessImpact>& impacts() const { return impacts_; }
    const std::vector<FallingEgg>& fallingEggs() const { return falling_; }
    const EggDebris& debris() const { return debris_; }
    const std::vector<EggShellFragment>& shells() const { return shells_; }
    const std::vector<EggExplosion>& explosions() const { return explosions_; }
    const std::vector<FallingDynamite>& fallingDynamites() const { return fallingDynamites_; }
    std::uint64_t ticks() const { return ticks_; }
    std::uint64_t gameTime() const { return gameTime_; }
    std::int64_t elapsedTicks() const { return -std::int64_t(gameTime_); }
    bool started() const { return shots_.started(); }
    unsigned ordinaryCount() const { return ordinary_; }
    int cachedBottom() const { return cachedBottom_; }
    unsigned dangerTicks() const { return dangerTicks_; }
    bool flash() const { return false; }
    int aimAngle() const { return angle_; }
    std::pair<int,int> aimPoint() const { return {aimX_,aimY_}; }
    Phase phase() const { return won_?Phase::GameOver:Phase::Playing; }
    bool won() const { return won_; }
    bool lost() const { return false; }
    unsigned winAlpha() const { return alpha_; }
    unsigned winTicks() const { return winTicks_; } // game+324 controller is created on the winning tick.
    unsigned gameOverAlpha() const { return alpha_; }
    unsigned promptAlpha() const { return promptAlpha_; }
    int recoilY() const { return recoilY_; }
    int takeDrawRecoil() { return 0; }
    unsigned rowsToGo() const { return won_?0u:unsigned(field_.grid.lastRow+1.f); }
    void recordRowsDraw() { if(!won_) { maximumRows_=std::max(maximumRows_,rowsToGo()); } }
    unsigned maximumRows() const { return maximumRows_; }
    std::uint64_t eggsBroken() const { return broken_; }
    std::uint64_t eggsDropped() const { return dropped_; }
    EggRandom randomState() const { return random_; }
    std::shared_ptr<Sexy::LegacyMTRand> visualRandom() const { return random_.visualRandom(); }
    std::pair<unsigned,std::uint32_t> randomPreview() const;
    void clearScriptedGrid();
    void placeScriptedEgg(EggCellPosition,unsigned type,unsigned bonus=0);
private:
    friend struct StompedSnapshotCodec;
    std::optional<QueuedEgg> nextCharge();
    void sampleGrid();
    unsigned updateEffects();
    void destroyEgg(const RemovedEgg&,bool destroyed);
    void removeDynamite(EggCellPosition,bool destroyed);
    void resolveImpact(const EndlessImpact&);
    void sound(const char*) const;
    void reactTank(unsigned matched);
    EggRandom random_;
    TimeTrialField field_;
    TimeTrialMotion motion_;
    EndlessShots shots_{250};
    Tank tank_;
    TimedBonuses bonuses_;
    EndlessShotGates gates_;
    bool paused_=false,tutorial_=false,won_=false;
    std::uint64_t ticks_=0,gameTime_=0,nextSceneOrder_=0,broken_=0,dropped_=0;
    int cachedBottom_=0,angle_=0,recoilY_=0,aimX_=250,aimY_=0;
    unsigned dangerTicks_=0,ordinary_=0,alpha_=0,maximumRows_=0,promptAlpha_=0,winTicks_=0;
    int promptDirection_=1;
    std::vector<BonusScoreAward> pointAwards_;
    std::vector<EndlessImpact> impacts_;
    std::vector<FallingEgg> falling_;
    EggDebris debris_;
    std::vector<EggShellFragment> shells_;
    std::vector<EggExplosion> explosions_;
    std::vector<FallingDynamite> fallingDynamites_;
    AudioSink* audio_=nullptr;
};
