#pragma once
#include "endless_motion.h"
#include "endless_egg_queue.h"
#include "endless_shots.h"
#include "tank.h"
#include "kroney.h"
#include "round_arrival.h"
#include "egg_effects.h"
#include "timed_bonuses.h"
#include "whirley.h"
#include "endless_score.h"
#include "bomb_flash.h"
#include <functional>
#include <utility>
struct AudioSink;

struct WhirleyScoreAward { int x, y; unsigned raw = 25; bool allowCombo = true; };

// Native Endless simulation, including charge transforms, scoring and loss.
// Portable saves preserve its supported state; native imports restore the
// serialized subset. Initialization starts at field generation; whole-application
// constructor RNG equivalence is not claimed. Draw must not call update(); takeDrawRecoil is the explicit
// native per-draw clock and legacy sling drawing may retain its hand state.
class EndlessRuntime {
    friend struct CommonGameplayEffects;
    friend struct StompedSnapshotCodec;
public:
    explicit EndlessRuntime(int difficulty = 1, std::uint32_t seed = 12345, bool tutorial = false);
    EndlessRuntime(int difficulty, EggRandom random, bool tutorial);
    void update();
    void aim(int pointerX, int pointerY); // Coordinates local to the 490x480 field.
    EndlessShotRequest click();
    void setPaused(bool value) { paused_ = value; syncAudioLoops(); }
    void setAudio(AudioSink*);
    void suspendAudio(bool value) { audioSuspended_ = value; syncAudioLoops(); }
    void setResultsAudio(bool value) { audioResults_ = value; syncAudioLoops(); }
    bool paused() const { return paused_; }
    bool isTutorial() const { return tutorial_; }
    int difficulty() const { return scoring_.difficulty(); }
    std::pair<int,int> aimPoint() const { return {aimX_,aimY_}; }
    void resetForTutorialSection(); // Replaces the game, retaining application RNG and width phase.
    std::uint64_t sectionResetCount() const { return sectionResetCount_; }
    const std::vector<Whirley>& whirleys() const { return whirleys_; }
    void stopFirstTutorialWhirley() { if (!whirleys_.empty()) { whirleys_.front().stop(); } }
    std::uint64_t whirleysShot() const { return whirleysShot_; }
    const std::vector<WhirleyScoreAward>& whirleyAwards() const { return whirleyAwards_; }
    int whirleySpeedRank() const { return whirleySpeedRank_; }
    void setGates(EndlessShotGates value) { gates_ = value; syncAudioLoops(); }
    EndlessShotGates gates() const;
    const EndlessShotGates& scriptGates() const { return gates_; } // Excludes derived swap/loss gates.
    unsigned bonusMask() const { return bonusMask_; }
    std::int32_t score() const { return scoring_.total(); }
    int comboIndex() const { return scoring_.comboIndex(); }
    int bestCombo() const { return scoring_.bestCombo(); }
    int scoreRank() const { return scoring_.rank(); }
    const std::vector<unsigned>& comboAnnouncements() const { return comboAnnouncements_; }
    const std::vector<ScorePopup>& scorePopups() const { return scorePopups_; }
    // Presentation metrics are borrowed; the provider must outlive the runtime.
    void setScoreMeasure(std::function<std::pair<int,int>(const std::string&)> measure) { scoreMeasure_ = std::move(measure); }
    const TimedBonuses& bonuses() const { return bonuses_; }
    std::pair<int,int> bonusTarget() const { return {field_.center+field_.width/2-12,int(double(kroney_.bodyY())-4.0)}; }
    const std::vector<BonusScoreAward>& pointAwards() const { return pointAwards_; }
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
    const EggDebris& debris() const { return debris_; }
    const std::vector<EggExplosion>& explosions() const { return explosions_; }
    const std::vector<EggShellFragment>& shells() const { return shells_; }
    const std::vector<FallingDynamite>& fallingDynamites() const { return fallingDynamites_; }
    unsigned pendingBonus() const { return queue_.pendingBonus(); }
    std::uint64_t rewardsIssued() const { return rewardsIssued_; }
    std::uint64_t babiesHatched() const { return babiesHatched_; }
    std::uint64_t ticks() const { return ticks_; }
    std::uint64_t gameTime() const { return gameTime_; }
    bool started() const { return shots_.started(); }
    unsigned gameOverTicks() const { return gameOverTicks_; }
    bool widthPhase() const { return widthPhase_; }
    void continueWidthPhase(bool value) { widthPhase_ = value; } // Application-owned alternating clock.
    std::int32_t resultScore() const { return resultScore_.value_or(score()); }
    int cachedBottom() const { return cachedBottom_; }
    unsigned dangerTicks() const { return dangerTicks_; }
    bool flash() const { return flash_; }
    int aimAngle() const { return angle_; }
    int recoilX() const { return recoilX_; }
    int recoilY() const { return recoilY_; }
    int takeDrawRecoil(); // Game Over only: applies current Y then halves toward zero.
    std::pair<int,int> takeDrawOffset(); // Native bonus shake or recoil; advances only its Draw-owned state.
    std::pair<unsigned,std::uint32_t> randomPreview() const; // Passive test/diagnostic probe.
    EggRandom randomState() const { return random_; } // Continued application streams when replacing the game.
    std::shared_ptr<Sexy::LegacyMTRand> visualRandom() const { return random_.visualRandom(); }
    void clearScriptedGrid();
    void placeScriptedEgg(EggCellPosition cell, unsigned type, unsigned bonus = 0);
    void setScriptedBonus(EggCellPosition cell, unsigned bonus);
    void setScriptedHatch(EggCellPosition cell, int remaining);
    void generateScriptedRow(int row);
    void beginScriptedCharge(unsigned type, std::optional<unsigned> bonus = {});
    void aimScripted(int pointerX, int pointerY);
    bool activeChargeSwap() const { return chargeSwap_.active(); }
    bool beginThunderbolt(); // Sidebar reward; false keeps its pending completion latch.
    void cancelThunderbolt();
    const BombFlash* bombFlash() const { return bombFlash_ ? &*bombFlash_ : nullptr; }
    bool activeBombFlash() const { return bool(bombFlash_); }
private:
    std::optional<QueuedEgg> nextCharge();
    void sampleGrid();
    void removeDynamite(EggCellPosition cell, bool destroyed);
    void destroyEgg(const RemovedEgg& egg, bool destroyed);
    void destroyAirborneEgg(int x, int y, unsigned type);
    void resolveImpact(const EndlessImpact& impact);
    unsigned updateEffects();
    void sound(const char*) const;
    void reactTank(unsigned);
    void syncAudioLoops();
    void addScorePopups(const EggResolution* resolution = nullptr, std::optional<std::pair<int,int>> origin = {});
    EggRandom random_;
    EndlessField field_;
    EndlessEggQueue queue_;
    EndlessShots shots_;
    EndlessMotion motion_;
    EndlessScore scoring_;
    std::vector<ScorePopup> scorePopups_;
    std::vector<unsigned> comboAnnouncements_;
    std::function<std::pair<int,int>(const std::string&)> scoreMeasure_;
    Tank tank_;
    Kroney kroney_;
    Kroney::Events kroneyEvents_;
    std::vector<Whirley> whirleys_;
    std::vector<WhirleyScoreAward> whirleyAwards_;
    int whirleySpeedRank_ = 0;
    std::uint64_t whirleysShot_ = 0, sectionResetCount_ = 0;
    EndlessShotGates gates_;
    ChargeSwap chargeSwap_;
    std::optional<BombFlash> bombFlash_;
    std::optional<QueuedEgg> pendingSwap_;
    unsigned bonusMask_ = 0, dangerTicks_ = 0, flashTicks_ = 0;
    unsigned gameOverTicks_ = 0;
    std::optional<std::int32_t> resultScore_;
    int cachedBottom_ = 0, angle_ = 0, recoilX_ = 0, recoilY_ = 0,aimX_=250,aimY_=0;
    bool paused_ = false, flash_ = false, tutorial_ = false;
    std::uint64_t ticks_ = 0, gameTime_ = 0;
    std::uint64_t kroneyElapsedEvents_ = 0;
    std::uint64_t nextSceneOrder_ = 0, rewardsIssued_ = 0, babiesHatched_ = 0;
    std::vector<FallingEgg> falling_;
    EggDebris debris_;
    TimedBonuses bonuses_;
    std::vector<BonusScoreAward> pointAwards_;
    bool widthPhase_ = false; // Standalone diagnostic clock; the native app shares this phase between Endless games.
    std::vector<EggExplosion> explosions_;
    std::vector<EggShellFragment> shells_;
    std::vector<FallingDynamite> fallingDynamites_;
    std::vector<EndlessImpact> impacts_;
    std::vector<RemovedEgg> crushed_;
    AudioSink* audio_ = nullptr;
    bool audioSuspended_ = false, audioResults_ = false;
    std::optional<bool> publishedGrind_,publishedTickTock_;
};
