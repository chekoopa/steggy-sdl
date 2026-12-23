#pragma once

#include <optional>

enum class IntroPage { Main = 0, Modes = 1, Difficulty = 2, FossilRules = 6 };
enum class GameMode { Stomped = 1, Endless = 2, Fossil = 3, TimeTrial = 4 };

// Supported branches of IntroScreen::ButtonPress/Depress (0x424740/0x42AF50).
// Stomped level lists, saved games, tutorial and launching gameplay are pending.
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
    bool transitionPending() const { return pending_.has_value(); }
    bool commitTransition();
private:
    void next();
    IntroPage page_ = IntroPage::Main;
    GameMode mode_ = GameMode::Endless;
    int mainSelection_ = 0;
    int difficulty_ = 1;
    int fossilRule_ = 0;
    std::optional<IntroPage> pending_;
    bool resetMain_ = false;
};
