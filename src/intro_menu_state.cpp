#include "intro_menu_state.h"

int IntroMenuState::selectedButton() const
{
    switch (page_) {
    case IntroPage::Main: return 10 + mainSelection_;
    case IntroPage::Modes: return 2 + static_cast<int>(mode_);
    case IntroPage::Difficulty: return difficulty_ - 1;
    case IntroPage::FossilRules: return fossilRule_;
    }
    return -1;
}

void IntroMenuState::next()
{
    if (page_ == IntroPage::Main && mainSelection_ == 0) {
        pending_ = IntroPage::Modes;
    } else if (page_ == IntroPage::Modes) {
        if (mode_ == GameMode::Fossil) {
            pending_ = IntroPage::FossilRules;
        } else if (mode_ == GameMode::Endless || mode_ == GameMode::TimeTrial) {
            pending_ = IntroPage::Difficulty;
        }
    }
}

void IntroMenuState::press(int id)
{
    if (transitionPending()) { return; }
    const int previous = selectedButton();
    bool choice = false;
    if (page_ == IntroPage::Main && id >= 10 && id <= 12) {
        mainSelection_ = id - 10;
        choice = true;
    } else if (page_ == IntroPage::Modes && id >= 3 && id <= 6) {
        mode_ = static_cast<GameMode>(id - 2);
        choice = true;
    } else if (page_ == IntroPage::Difficulty && id >= 0 && id <= 2) {
        difficulty_ = id + 1;
        choice = true;
    } else if (page_ == IntroPage::FossilRules && id >= 0 && id <= 1) {
        fossilRule_ = id;
        choice = true;
    }
    if (choice && previous == selectedButton()) { next(); }
}

void IntroMenuState::release(int id)
{
    if (transitionPending()) { return; }
    if (id == 7 || id == 8) {
        next();
    } else if (id == 9) {
        if (page_ == IntroPage::Modes) { pending_ = IntroPage::Main; }
        else if (page_ == IntroPage::Difficulty || page_ == IntroPage::FossilRules) {
            pending_ = IntroPage::Modes;
        }
    }
}

void IntroMenuState::newGame()
{
    pending_ = IntroPage::Main;
    resetMain_ = true;
}

bool IntroMenuState::commitTransition()
{
    if (!pending_) { return false; }
    page_ = *pending_;
    pending_.reset();
    if (resetMain_) { mainSelection_ = 0; resetMain_ = false; }
    return true;
}
