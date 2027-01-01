#pragma once

#include <optional>
#include <vector>
#include <cstdint>

enum class IntroPage { Main = 0, Modes = 1, Difficulty = 2, SavedGames = 3, StompedSets = 5, FossilRules = 6 };
enum class GameMode { Stomped = 1, Endless = 2, Fossil = 3, TimeTrial = 4 };

// Supported branches of IntroScreen::ButtonPress/Depress (0x424740/0x42AF50).
// Navigation and launches are deferred; the owner creates gameplay backends.
class IntroMenuState {
public:
    IntroPage page() const { return page_; }
    int mainSelection() const { return mainSelection_; }
    GameMode mode() const { return mode_; }
    int difficulty() const { return difficulty_; }
    int fossilRule() const { return fossilRule_; }
    int selectedButton() const;
    void press(int id);
    void release(int id);
    void newGame();
    bool transitionPending() const { return pending_.has_value() || stompedStart_ || timeTrialStart_ || endlessStart_ || fossilStart_ || continueRequested_ || tutorialRequested_; }
    bool commitTransition();
    void setStompedSets(std::vector<std::uint8_t> masks);
    void chooseStompedSet(std::size_t index);
    std::size_t stompedSet() const { return stompedSet_; }
    bool difficultyEnabled(int difficulty) const;
    bool takeStompedStart();
    bool takeTimeTrialStart() { const bool result = timeTrialStart_; timeTrialStart_ = false; return result; }
    bool takeEndlessStart() { const bool result = endlessStart_; endlessStart_ = false; return result; }
    bool takeFossilStart() { const bool result=fossilStart_;fossilStart_=false;return result; }
    bool takeContinueRequest() { const bool result = continueRequested_; continueRequested_ = false; return result; }
    bool takeTutorialRequest() { const bool result = tutorialRequested_; tutorialRequested_ = false; return result; }
    void setSaveGames(std::size_t count, int preferred = -1);
    void chooseSaveGame(std::size_t index);
    int saveGame() const { return saveGame_; }
private:
    void next();
    void fixDifficulty();
    IntroPage page_ = IntroPage::Main;
    GameMode mode_ = GameMode::Endless;
    int mainSelection_ = 0;
    int difficulty_ = 1;
    int fossilRule_ = 0;
    std::optional<IntroPage> pending_;
    bool resetMain_ = false;
    std::vector<std::uint8_t> stompedMasks_;
    std::size_t stompedSet_ = 0;
    bool stompedStart_ = false, timeTrialStart_ = false, endlessStart_ = false, fossilStart_ = false, continueRequested_ = false, tutorialRequested_ = false;
    std::size_t saveCount_ = 0;
    int saveGame_ = -1;
};
