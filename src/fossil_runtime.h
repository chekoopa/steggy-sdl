#pragma once
#include "fossil_round.h"
#include "fossil_motion.h"
#include "fossil_egg_queue.h"
#include "endless_shots.h"
#include "egg_effects.h"
#include "tank.h"
#include "kroney.h"
#include "timed_bonuses.h"
#include "fossil_score.h"
#include "round_arrival.h"
#include "bomb_flash.h"
#include <functional>
#include <utility>
struct AudioSink;

// Fossil simulation; the session owns Museum/campaign progression. Round
// transitions retain common actors, flights, effects, statistics and both RNGs.
class FossilRuntime {
    friend struct CommonGameplayEffects;
public:
    enum class Phase { Playing, Crushing, GameOver };
    FossilRuntime(const FossilRoundConfig&, const FossilFragmentMask&, std::uint32_t seed = 12345, bool tutorial = false);
    FossilRuntime(const FossilRoundConfig&, const FossilFragmentMask&, EggRandom random, bool tutorial = false);
    void update();
    // One common/mode tick between terminal Museum close and results creation.
    void updateEnding();
    void advanceFragment(const FossilRoundConfig&,const FossilFragmentMask&);
    bool transitioning() const { return bool(pendingRound_); }
    std::uint64_t roundGeneration() const { return roundGeneration_; }
    bool fragmentStarted() const { return fragmentStarted_; }
    bool grindLoopDesired() const { return grindLoopDesired_; }
    const FossilRoundConfig& displayRound() const { return pendingRound_ ? pendingRound_->config : field_.config; }
    FossilRoundConfig titleRound() const { return fossilRound(field_.config.mode,titleFossil_,titlePart_); }
    void finishCampaign() { campaignComplete_=true; }
    bool campaignComplete() const { return campaignComplete_; }
    void awardCompletionBonus();
    unsigned completionBonusScore() const { return completionBonusScore_; }
    std::int32_t score() const { return scoring_.total(); }
    int comboIndex() const { return scoring_.comboIndex(); }
    int bestCombo() const { return scoring_.bestCombo(); }
    int scoreRank() const { return scoring_.rank(); }
    const std::vector<ScorePopup>& scorePopups() const { return scorePopups_; }
    const std::vector<unsigned>& comboAnnouncements() const { return comboAnnouncements_; }
    void setScoreMeasure(std::function<std::pair<int,int>(const std::string&)> measure) { scoreMeasure_=std::move(measure); }
    unsigned fossilsAssembled() const { return fossilsAssembled_; } // Native raw counter792, no terminal +1.
    unsigned fragmentOrdinal() const { return fragmentOrdinal_; } // Native counter700 starts1.
    void aim(int localX, int y);
    void aimScripted(int localX, int y);
    EndlessShotRequest click();
    void setPaused(bool value) { paused_ = value; syncAudioLoops(); }
    void setAudio(AudioSink*);
    void suspendAudio(bool value) { audioSuspended_=value;syncAudioLoops(); }
    void setResultsAudio(bool value) { audioResults_=value;syncAudioLoops(); }
    void setBeforeCommonUpdate(std::function<void()> callback) { beforeCommonUpdate_=std::move(callback); }
    bool paused() const { return paused_; }
    bool isTutorial() const { return tutorial_; }
    void setGates(EndlessShotGates value) { gates_ = value; syncAudioLoops(); }
    EndlessShotGates gates() const;
    const EndlessShotGates& scriptGates() const { return gates_; }
    const FossilField& field() const { return field_; }
    FossilField& editField() { return field_; }
    const FossilMotion& motion() const { return motion_; }
    FossilMotion& editMotion() { return motion_; }
    bool ready() const { return ready_; }
    void setScriptedReady(bool value) { ready_ = value; }
    const EndlessShots& shots() const { return shots_; }
    EndlessShots& shots() { return shots_; }
    const Tank& tank() const { return tank_; }
    const Kroney& kroney() const { return kroney_; }
    Kroney& editKroney() { return kroney_; }
    const Kroney::Events& kroneyEvents() const { return kroneyEvents_; }
    const GridHatchMarks& hatchMarks() const { return hatchMarks_; }
    const TimedBonuses& bonuses() const { return bonuses_; }
    unsigned bonusMask() const { return bonusMask_; }
    std::pair<int,int> bonusTarget() const;
    const std::vector<BonusScoreAward>& pointAwards() const { return pointAwards_; }
    const std::vector<EndlessImpact>& impacts() const { return impacts_; }
    const std::vector<RemovedEgg>& crushedEggs() const { return crushed_; }
    const std::vector<FallingEgg>& fallingEggs() const { return falling_; }
    const EggDebris& debris() const { return debris_; }
    const std::vector<EggShellFragment>& shells() const { return shells_; }
    const std::vector<EggExplosion>& explosions() const { return explosions_; }
    const std::vector<FallingDynamite>& fallingDynamites() const { return fallingDynamites_; }
    std::optional<std::pair<int,int>> fragmentDrawAnchor() const;
    bool fragmentCollected() const { return collected_; }
    unsigned collectionAlpha() const { return collectionAlpha_; }
    unsigned collectionTicks() const { return collectionTicks_; }
    bool collectionBonusAwarded() const { return collectionBonusAwarded_; }
    unsigned rawFossilPoints() const { return rawFossilPoints_; }
    unsigned fragmentPulseAlpha() const { return pulseAlpha_; }
    unsigned titleAlpha() const { return titleAlpha_; }
    unsigned promptAlpha() const { return promptAlpha_; } // Native game+612.
    bool museumRequested() const { return museumRequested_; }
    bool takeMuseumRequest();
    void setMuseumActive(bool value) { museumActive_ = value; }
    bool museumActive() const { return museumActive_; }
    std::uint64_t ticks() const { return ticks_; }
    std::uint64_t gameTime() const { return gameTime_; }
    int cachedBottom() const { return cachedBottom_; }
    unsigned dangerTicks() const { return dangerTicks_; }
    bool flash() const { return flash_; }
    int aimAngle() const { return angle_; }
    std::pair<int,int> aimPoint() const { return {aimX_,aimY_}; }
    Phase phase() const { return phase_; }
    bool lost() const { return phase_ != Phase::Playing; }
    unsigned gameOverAlpha() const { return gameOverAlpha_; }
    int recoilY() const { return recoilY_; }
    int recoilX() const { return recoilX_; }
    int takeDrawRecoil();
    std::pair<int,int> takeDrawOffset(); // 0x408BF0 Draw-only MT/recoil clock.
    unsigned pendingBonus() const { return queue_.pendingBonus(); }
    std::uint64_t babiesHatched() const { return babiesHatched_; }
    std::uint64_t rewardsIssued() const { return rewardsIssued_; }
    EggRandom randomState() const { return random_; }
    std::shared_ptr<Sexy::LegacyMTRand> visualRandom() const { return random_.visualRandom(); }
    std::pair<unsigned,std::uint32_t> randomPreview() const;
    void clearScriptedGrid();
    void placeScriptedEgg(EggCellPosition, unsigned type, unsigned bonus = 0);
    void setScriptedHatch(EggCellPosition, int remaining);
    void beginScriptedCharge(unsigned type,std::optional<unsigned> bonus = {});
    bool activeChargeSwap() const { return chargeSwap_.active(); }
    int chargeOffset() const { return chargeSwap_.offset(); }
    bool beginThunderbolt();
    void cancelThunderbolt();
    const BombFlash* bombFlash() const { return bombFlash_ ? &*bombFlash_ : nullptr; }
    bool activeBombFlash() const { return bool(bombFlash_); }
private:
    friend struct StompedSnapshotCodec;
    void updateGame(bool ending);
    std::optional<QueuedEgg> nextCharge();
    void sampleGrid();
    unsigned updateEffects();
    void sound(const char*) const;
    void reactTank(unsigned);
    void syncAudioLoops();
    void updateCollection();
    void collectedFragment();
    void updateTransition();
    void destroyEgg(const RemovedEgg&, bool destroyed);
    void removeDynamite(EggCellPosition, bool destroyed);
    void resolveImpact(const EndlessImpact&);
    void addScorePopups(const EggResolution* = nullptr,std::optional<std::pair<int,int>> origin = {});
    EggRandom random_;
    FossilField field_;
    FossilMotion motion_;
    FossilEggQueue queue_;
    EndlessShots shots_{250};
    FossilScore scoring_;
    std::vector<ScorePopup> scorePopups_;
    std::vector<unsigned> comboAnnouncements_;
    std::function<std::pair<int,int>(const std::string&)> scoreMeasure_;
    Tank tank_;
    Kroney kroney_;
    Kroney::Events kroneyEvents_;
    GridHatchMarks hatchMarks_;
    TimedBonuses bonuses_;
    EndlessShotGates gates_;
    ChargeSwap chargeSwap_;
    std::optional<BombFlash> bombFlash_;
    std::optional<QueuedEgg> pendingSwap_;
    Phase phase_ = Phase::Playing;
    bool paused_ = false, tutorial_ = false, ready_ = false, collected_ = false;
    bool museumRequested_ = false, museumRequestPending_ = false, museumActive_ = false;
    bool collectionBonusAwarded_ = false;
    bool fragmentStarted_ = false, campaignComplete_ = false;
    int targetWidth_;
    bool grindLoopDesired_ = false;
    struct PendingRound { FossilRoundConfig config; FossilFragmentMask mask; };
    std::optional<PendingRound> pendingRound_;
    std::uint64_t roundGeneration_ = 0;
    unsigned rawFossilPoints_ = 0;
    unsigned completionBonusScore_ = 0;
    unsigned fossilsAssembled_ = 0, fragmentOrdinal_ = 1;
    std::uint64_t ticks_ = 0, gameTime_ = 0, nextSceneOrder_ = 0, babiesHatched_ = 0, rewardsIssued_ = 0;
    int cachedBottom_ = 0, angle_ = 0, aimX_ = 250, aimY_ = 0, recoilX_ = 0, recoilY_ = 0;
    unsigned bonusMask_ = 0, dangerTicks_ = 0, flashTicks_ = 0, gameOverAlpha_ = 0;
    bool flash_ = false;
    unsigned collectionAlpha_ = 0, collectionTicks_ = 0, pulseAlpha_ = 128, titleAlpha_ = 0, promptAlpha_ = 0;
    int pulseStep_ = 2, titleDelay_ = 500;
    int titleFossil_ = 1, titlePart_ = 1;
    std::vector<BonusScoreAward> pointAwards_;
    std::vector<EndlessImpact> impacts_;
    std::vector<RemovedEgg> crushed_;
    std::vector<FallingEgg> falling_;
    EggDebris debris_;
    std::vector<EggShellFragment> shells_;
    std::vector<EggExplosion> explosions_;
    std::vector<FallingDynamite> fallingDynamites_;
    AudioSink* audio_ = nullptr;
    bool audioSuspended_ = false, audioResults_ = false;
    std::optional<bool> publishedGrind_,publishedTickTock_;
    std::function<void()> beforeCommonUpdate_;
};
