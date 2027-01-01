#pragma once

struct StompedSnapshotCodec;

#include "stomped_levels.h"
#include "egg_flight.h"
#include "egg_resolution.h"
#include "egg_effects.h"
#include "slingshot.h"
#include "aim_guide.h"
#include "egg_queue.h"
#include "grid_objects.h"
#include "egg_feeder.h"
#include "tank.h"
#include "stomped_progress.h"
#include "round_arrival.h"
#include "timed_bonuses.h"
#include "stomped_score.h"
#include "stomped_pressure.h"
#include "mama_warning.h"
#include "ui_bridge.h"
#include "audio_state.h"
#include "inchy_sidebar_view.h"
#include <optional>

// Stomped simulation and drawing; snapshots can skip the initial entrance.
class StompedBoardPreview : private Sexy::ButtonListener {
    friend struct CommonGameplayEffects;
    friend struct StompedSnapshotCodec;
public:
    enum class Start { Arrival, SettledSnapshot };
    StompedBoardPreview(SDL_Renderer* renderer, Uint32 windowId, const ImageLoader& resources,
        StompedLevels levels, int difficulty, std::uint32_t randomSeed = SDL_GetTicks(), Start start = Start::Arrival,
        std::shared_ptr<ComboAnnouncements> announcer = {}, std::shared_ptr<Sexy::LegacyMTRand> visual = {},
        std::optional<EggRandom> continuedRandom = {}, bool tutorial = false);
    StompedBoardPreview(StompedBoardPreview&&) = delete;
    StompedBoardPreview& operator=(StompedBoardPreview&&) = delete;
    void handleEvent(const SDL_Event& event, bool focused);
    void update();
    bool isTutorial() const { return tutorial_; }
    void setTutorialGates(std::uint8_t input580, std::uint8_t aim128, int countdown336);
    void tutorialAim(int localX, int y);
    bool tutorialClick();
    void clearTutorialDynamites(); // 0x416500, after the scene66 game initialization.
    void setTutorialPressure(int interval, int remaining);
    void setTutorialPaused(bool value) { setPaused(value); }
    std::uint64_t tutorialTicks() const { return tutorialTicks_; }
    std::uint64_t acceptedTutorialClicks() const { return acceptedTutorialClicks_; }
    EggRandom randomState() const { return random_; }
    std::pair<unsigned,std::uint32_t> randomPreview() const;
    void draw();
    void drawGameOver() const;
    SDL_Point fieldDrawOffset() const { return drawOffset_; }
    SDL_Point gameOverRecoil() const { return {recoilX_,recoilY_}; }
    void setDangerLineShake(bool enabled) { dangerLineShake_ = enabled; }
    bool dangerLineShake() const { return dangerLineShake_; }
    void setAudio(AudioSink* audio);
    void startMusicOnShot() { audioStartOnShot_ = true; }
    const ComboAnnouncements& announcer() const { return *announcements_; }
    std::shared_ptr<ComboAnnouncements> sidebarActor() const { return announcements_; }
    std::shared_ptr<Sexy::LegacyMTRand> visualRandom() const { return random_.visualRandom(); }
    void bindSidebar(std::shared_ptr<ComboAnnouncements> actor, std::shared_ptr<Sexy::LegacyMTRand> visual) {
        announcements_ = std::move(actor); random_.bindVisualRandom(std::move(visual)); appSidebar_ = true;
    }
    void drawSidebar() const { SdlUiGraphics screen(renderer_); inchyView_.draw(screen,*announcements_); }
    unsigned pendingEggBonus() const { return queue_.pendingBonus(); }
    bool takeNewGameRequest() { const bool value = newGameRequested_; newGameRequested_ = false; return value; }
    bool paused() const { return paused_ || modalPaused_; }
    void setModalPaused(bool paused);
    bool takeOptionsRequest() { const bool value = optionsRequested_; optionsRequested_ = false; return value; }
    bool takeExitRequest() { const bool value = exitRequested_; exitRequested_ = false; return value; }
    bool takeSaveRequest() { const bool value = saveRequested_; saveRequested_ = false; return value; }
    void showEndScreen() { endScreen_ = true; host_.setFocused(false); }
    std::uint64_t gameTime() const { return gameTime_; }
    std::uint64_t babiesHatched() const { return babiesHatched_; }
    int bestCombo() const { return scoring_.bestCombo(); }
    int cursorKind() const { return host_.cursorKind(); }
    std::size_t roundIndex() const { return progress_.index(); }
    const StompedRound& round() const { return levels_.rounds.at(roundIndex()); }
    bool clearingRound() const { return progress_.clearing(); }
    bool enteringRound() const { return arrival_.active(); }
    bool changingCharge() const { return chargeSwap_.active(); }
    int boardWidth() const { return arrival_.width(); }
    int horizontalOffset() const { return arrival_.offset(); }
    int aimAngle() const { return angle_; }
    std::uint64_t roundNumber() const { return progress_.roundNumber(); }
    int roundInterval() const { return progress_.interval(round().intervalParameter); }
    std::size_t visibleEggs() const;
    const StompedGrid& grid() const { return grid_; }
    bool shotInFlight() const { return !flights_.empty(); }
    std::size_t flyingEggs() const { return flights_.size(); }
    const EggFeeder& feeder() const { return feeder_; }
    const Tank& tank() const { return tank_; }
    bool hasLoadedEgg() const { return loaded_.has_value(); } // Type 0 is a loaded bomb, too.
    unsigned loadedType() const { return loaded_ ? loaded_->type() : 0; }
    unsigned loadedBonus() const { return loaded_ ? loaded_->bonus() : 0; }
    const TimedBonuses& bonuses() const { return bonuses_; }
    std::optional<EggCellPosition> aimHint() const;
    const EggResolution& lastResolution() const { return resolution_; }
    std::size_t fallingEggs() const { return falling_.size(); }
    const GridHatchMarks& hatchMarks() const { return hatchMarks_; }
    const GridDynamites& dynamites() const { return gridDynamites_; }
    std::size_t fallingDynamites() const { return fallingDynamites_.size(); }
    std::size_t explosions() const { return explosions_.size(); }
    const std::vector<EggShellFragment>& shellEffects() const { return shells_; }
    const std::vector<FallingDynamite>& fallingDynamiteEffects() const { return fallingDynamites_; }
    std::size_t shellFragments() const { return shells_.size(); }
    const EggDebris& debris() const { return debris_; }
    const std::vector<ScorePopup>& scorePopups() const { return popups_; }
    const SlingshotMotion& slingshotMotion() const { return launcher_; }
    const AimGuide& aimGuide() const { return aimGuide_; }
    std::int32_t scoreTag() const { return std::int32_t(scoreTag_ <= 0x7fffffffu ? std::int64_t(scoreTag_) : std::int64_t(scoreTag_)-0x100000000ll); }
    std::uint64_t score() const { return tutorial_ ? 0 : scoring_.total(); }
    const StompedPressure& pressure() const { return pressure_; }
    const MamaWarning& mamaWarning() const { return mamaWarning_; }
private:
    void loadNextEgg();
    std::optional<QueuedEgg> nextQueuedEgg();
    void updateFeeder();
    void updateTank();
    void reactTank(unsigned matched);
    void syncAudioLoops();
    bool grinding() const;
    void playSound(const char* name, unsigned delay = 0);
    void updateFlights();
    void positionLoaded();
    void aimAtPointer();
    bool launchLoadedEgg();
    void updateHatchMarks();
    void updateChargeFlash();
    void advanceRound();
    void removeDynamite(EggCellPosition cell, bool destroyed);
    void addEggEffects(EggCellPosition cell, std::uint32_t word, bool destroyed);
    void drawSceneEffects(SdlUiGraphics& field);
    void drawScorePopup(const ScorePopup& popup);
    void addDestructionEffects(std::optional<EggCellPosition> bombImpact);
    void addScorePopups(bool updateImmediately);
    void setPaused(bool paused);
    static void validateRound(const StompedRound& round);
    void ButtonDepress(int id) override;
    SDL_Renderer* renderer_;
    Uint32 windowId_, scoreTag_;
    StompedLevels levels_;
    StompedProgress progress_;
    StompedScore scoring_;
    StompedGrid grid_;
    GridDynamites gridDynamites_;
    GridHatchMarks hatchMarks_;
    EggShake eggShake_;
    std::vector<FallingDynamite> fallingDynamites_;
    StompedPressure pressure_;
    MamaWarning mamaWarning_;
    RoundArrival arrival_;
    EggQueue queue_;
    EggRandom random_;
    UiImage sidebar_, background_, eggs_, bomb_, sparks_, buttons_, score_, leftWall_, rightWall_, overlap_, sling_, cleared_;
    UiImage dynamiteSheet_;
    UiImage bonusEggs_, bonusViews_, aimX_, pauseButtons_;
    UiImage gameOver_, mamaMeter_, mamaPortrait_, thermoGlow_;
    UiImage booms_, yolkSheet_, eggWhite_, wowStars_, babySheet_, rubberBand_, handSheet_, steggy_, steggyTerror_, alert_;
    UiImage eggPiles_, rope_, ceiling_, foot_, tankSheet_, tankEyes_, tankMouth_, tankTerror_, tankSweat_, textBalloons_, textWords_;
    InchySidebarView inchyView_;
    std::vector<UiImage> shellAtlases_;
    BitmapFont popupFont_;
    TextRenderer popupText_;
    AtlasButton newGame_, optionsButton_, exitButton_, pauseButton_, saveButton_;
    WidgetHost host_;
    std::optional<EggFlight> loaded_;
    // Native game+340: temporarily alternate the loaded egg with a bomb.
    struct ChargeFlash { int remaining = 175, toggleTicks = 15; unsigned originalType = 1; bool bomb = true; };
    std::optional<ChargeFlash> chargeFlash_;
    ChargeSwap chargeSwap_;
    std::optional<QueuedEgg> pendingSwap_;
    std::string roundCaptionTemplate_;
    std::string pausedCaption_;
    struct FlyingEgg { EggFlight egg; float spark = 0; std::uint64_t id; bool foreground = true; };
    std::vector<FlyingEgg> flights_;
    std::uint64_t nextFlightId_ = 0;
    std::optional<std::uint64_t> bandFlight_;
    EggFeeder feeder_;
    Tank tank_;
    EggResolution resolution_;
    std::vector<FallingEgg> falling_;
    std::vector<EggExplosion> explosions_;
    std::vector<EggShellFragment> shells_;
    std::uint64_t nextSceneOrder_ = 0;
    EggDebris debris_;
    std::vector<ScorePopup> popups_;
    TimedBonuses bonuses_;
    SlingshotMotion launcher_;
    AimGuide aimGuide_;
    float loadedSpark_ = 0;
    int angle_ = 0;
    int mouseX_ = 250;
    int mouseY_ = 382;
    bool newGameRequested_ = false;
    bool endScreen_ = false;
    std::uint64_t gameTime_ = 0, babiesHatched_ = 0;
    bool transitionFailed_ = false;
    bool paused_ = false, modalPaused_ = false, optionsRequested_ = false, exitRequested_ = false;
    bool saveRequested_ = false;
    AudioSink* audio_ = nullptr;
    struct PendingSound { unsigned ticks; const char* name; };
    std::vector<PendingSound> pendingSounds_;
    bool audioDanger_ = false;
    bool audioStartOnShot_ = false;
    std::shared_ptr<ComboAnnouncements> announcements_;
    bool appSidebar_ = false;
    SDL_Point drawOffset_{}; // Current frame only; MT already belongs to the snapshot.
    int recoilX_ = 0, recoilY_ = 0; // Native +312/+316: applied then halved by Game Over Draw.
    bool dangerLineShake_ = false; // App preference, outside SAV/DSV state.
    bool tutorial_ = false; // Tutorial state is neither a SAV nor a DSV projection.
    std::uint8_t tutorialInput580_ = 0, tutorialAim128_ = 0;
    int tutorialCountdown336_ = 0;
    unsigned tutorialHatchPeriod_ = 5000000; // 0x439FC0; a later round header replaces it.
    std::uint64_t tutorialTicks_ = 0, acceptedTutorialClicks_ = 0;
};
