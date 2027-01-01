#pragma once

#include "menu_preview.h"
#include "stomped_board_preview.h"
#include "options_dialog.h"
#include "confirmation_dialog.h"
#include "credits_dialog.h"
#include "high_scores_dialog.h"
#include "score_name_dialog.h"
#include "stomped_end_screen.h"
#include "stomped_snapshot.h"
#include "time_trial_snapshot.h"
#include "endless_snapshot.h"
#include "fossil_snapshot.h"
#include "save_game_dialog.h"
#include <functional>

class TutorialHost;
class TutorialSession;
class TimeTrialHost;
class TimeTrialRuntime;
class TimeTrialEndScreen;
class EndlessHost;
class EndlessRuntime;
class EndlessEndScreen;
class FossilHost;
class FossilRuntime;
class FossilSession;
class FossilEndScreen;

// Title -> IntroScreen -> native gameplay hosts, using the original resources.
class TitlePreview : private Sexy::ButtonListener {
public:
    using ApplySettings = std::function<bool(const GameSettings&)>;
    using OpenUrl = std::function<bool(const std::string&)>;
    TitlePreview(SDL_Renderer* renderer, Uint32 windowId, const ImageLoader& resources,
        const std::string& propertiesFile, GameSettings settings = {}, ApplySettings applySettings = {}, OpenUrl openUrl = {}, std::filesystem::path scoresDirectory = {}, std::filesystem::path saveFile = {});
    ~TitlePreview();
    TitlePreview(TitlePreview&&) = delete;
    TitlePreview& operator=(TitlePreview&&) = delete;
    void handleEvent(const SDL_Event& event, bool focused);
    void update();
    void draw();
    // Load a user-provided original SLOTn.SAV resource before entering the loop.
    void setAudio(AudioSink* audio);
    void loadNativeSave(const std::string& resource);
    bool ready() const { return menu_->ready(); }
    bool showingMenu() const { return showingMenu_; }
    unsigned introTicks() const { return introTicks_; }
    InchyIntroPose introPose() const { return inchyIntroPose(introGreeting_ ? InchyIntroKind::Welcome : InchyIntroKind::Silent,introTicks_); }
    InchyIntroPose gameOverPose() const { return inchyIntroPose(InchyIntroKind::GameOver,gameOverTicks_); }
    double progress() const { return menu_->progress(); }
    int menuSelection() const { return menu_->selection(); }
    IntroPage menuPage() const { return menu_->page(); }
    const SaveGameCatalog& saves() const { return menu_->saves(); }
    int selectedSave() const { return menu_->saveGame(); }
    GameMode gameMode() const;
    int difficulty() const;
    int fossilRule() const;
    std::size_t stompedCount() const { return menu_->stompedCount(); }
    std::size_t stompedSet() const { return menu_->stompedSet(); }
    std::string stompedResource() const { return board_ ? activeResource_ : menu_->stompedResource(); }
    bool showingBoard() const { return bool(board_); }
    bool showingTutorial() const { return bool(tutorial_); }
    const TutorialSession* tutorial() const;
    bool showingTimeTrial() const { return bool(timeTrial_); }
    const TimeTrialRuntime* timeTrial() const;
    const TimeTrialEndScreen* timeTrialEndScreen() const;
    bool showingEndless() const { return bool(endless_); }
    const EndlessRuntime* endless() const;
    const EndlessEndScreen* endlessEndScreen() const;
    bool showingFossil() const { return bool(fossil_); }
    const FossilRuntime* fossil() const;
    const FossilSession* fossilSession() const;
    const FossilEndScreen* fossilEndScreen() const;
    FossilCampaignState fossilCampaignState() const;
    bool paused() const;
    const SaveGameDialog* saveDialog() const { return saveDialog_.get(); }
    const ScoreNameDialog* saveDescription() const { return saveDescription_.get(); }
    const ConfirmationDialog* saveOverwrite() const { return saveOverwrite_.get(); }
    const ConfirmationDialog* saveNotice() const { return saveNotice_.get(); }
    bool showingOptions() const { return optionsPending_ || bool(options_); }
    const StompedEndScreen* endScreen() const { return endScreen_.get(); }
    std::optional<NativeSavePresentation> nativePresentation() const {
        if (!board_ || board_->pressure().phase() != StompedPressure::Phase::GameOver) { return {}; }
        return NativeSavePresentation{gameOverTicks_,endScreen_ ? std::optional<int>{endScreen_->offset()} : std::nullopt};
    }
    bool showingScoreName() const { return bool(scoreName_); }
    const ScoreNameDialog* scoreName() const { return scoreName_.get(); }
    const HighScores& scores() const { return scores_; }
    bool showingHighScores() const { return highScoresPending_ || bool(highScores_); }
    const HighScoresDialog* highScores() const { return highScores_.get(); }
    bool showingCredits() const { return creditsPending_ || bool(credits_); }
    const CreditsDialog* credits() const { return credits_.get(); }
    bool showingNewGameConfirmation() const { return newGamePending_ || bool(newGame_); }
    const ConfirmationDialog* newGameConfirmation() const { return newGame_.get(); }
    bool showingExitConfirmation() const { return exitPending_ || bool(exit_); }
    const ConfirmationDialog* exitConfirmation() const { return exit_.get(); }
    bool quitRequested() const { return quitRequested_; }
    const OptionsDialog* options() const { return options_.get(); }
    const GameSettings& settings() const { return settings_; }
    const StompedBoardPreview* board() const { return board_.get(); }
    const ComboAnnouncements& sidebarAnnouncer() const { return *sidebarActor_; }
    std::string boardTitle() const { return board_ ? board_->round().title : ""; }
    std::size_t boardRound() const { return board_ ? board_->roundIndex() : 0; }
private:
    void ButtonDepress(int id) override;
    void ensureCursors();
    void returnToMenu();
    void startBoard(bool replay = false);
    void startTutorial();
    void startTimeTrial(bool replay = false);
    void startEndless(bool replay = false);
    void startFossil(bool replay = false);
    void adoptTimeTrial(RestoredTimeTrial);
    void adoptEndless(RestoredEndless);
    void adoptFossil(RestoredFossil);
    void setGameModalPaused(bool);
    bool canSaveGame() const;
    void adoptSidebar();
    void drawCursor();
    void requestSaveDialog();
    void openSaveDescription();
    SDL_Renderer* renderer_;
    Uint32 windowId_;
    const ImageLoader& resources_;
    Properties properties_;
    GameSettings settings_;
    ApplySettings applySettings_;
    OpenUrl openUrl_;
    std::filesystem::path scoresDirectory_, saveFile_;
    std::string activeResource_, status_;
    int activeDifficulty_ = 1;
    unsigned statusTicks_ = 0;
    unsigned introTicks_ = 0;
    bool introGreeting_ = true;
    AudioSink* audio_ = nullptr;
    std::shared_ptr<ComboAnnouncements> sidebarActor_ = std::make_shared<ComboAnnouncements>();
    std::shared_ptr<Sexy::LegacyMTRand> sidebarRandom_ = std::make_shared<Sexy::LegacyMTRand>(SDL_GetTicks());
    EggRandom applicationRandom_{SDL_GetTicks()>>1,0,sidebarRandom_};
    bool savePending_ = false;
    bool saveDialogPending_ = false;
    std::unique_ptr<SaveGameDialog> saveDialog_;
    std::unique_ptr<ScoreNameDialog> saveDescription_;
    std::unique_ptr<ConfirmationDialog> saveOverwrite_;
    std::unique_ptr<ConfirmationDialog> saveNotice_;
    std::optional<StompedSnapshot> slotSnapshot_;
    std::optional<TimeTrialSnapshot> timeTrialSlotSnapshot_;
    std::optional<EndlessSnapshot> endlessSlotSnapshot_;
    std::optional<FossilSnapshot> fossilSlotSnapshot_;
    HighScores scores_;
    std::string lastScoreName_;
    std::unique_ptr<ScoreNameDialog> scoreName_;
    unsigned gameOverTicks_ = 0;
    bool scoreChecked_ = false, replayPending_ = false;
    std::unique_ptr<StompedEndScreen> endScreen_;
    UiImage title_, greenbar_;
    SdlUiFont font_;
    Sexy::HyperlinkWidget play_;
    WidgetHost host_;
    std::unique_ptr<MenuPreview> menu_;
    std::unique_ptr<StompedBoardPreview> board_;
    std::unique_ptr<TutorialHost> tutorial_;
    std::unique_ptr<TimeTrialHost> timeTrial_;
    std::int32_t timeTrialScoreTag_ = 0;
    std::unique_ptr<EndlessHost> endless_;
    std::int32_t endlessScoreTag_ = 0;
    bool endlessWidthPhase_ = false;
    std::unique_ptr<FossilHost> fossil_;
    std::int32_t fossilScoreTag_ = 0;
    std::unique_ptr<OptionsDialog> options_;
    std::unique_ptr<ConfirmationDialog> exit_, newGame_;
    bool newGamePending_ = false;
    std::unique_ptr<CreditsDialog> credits_;
    bool creditsPending_ = false, highScoresPending_ = false;
    std::unique_ptr<HighScoresDialog> highScores_;
    std::array<std::unique_ptr<UiImage>,3> cursors_;
    bool exitPending_ = false, quitRequested_ = false;
    bool optionsPending_ = false, focused_ = false, pointerInside_ = false;
    SDL_Point pointer_{};
    bool playRequested_ = false, showingMenu_ = false;
};
