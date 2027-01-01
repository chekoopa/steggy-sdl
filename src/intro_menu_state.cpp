#include "intro_menu_state.h"

#include <stdexcept>
#include <utility>

int IntroMenuState::selectedButton() const
{
    switch (page_) {
    case IntroPage::Main: return 10 + mainSelection_;
    case IntroPage::Modes: return 2 + static_cast<int>(mode_);
    case IntroPage::Difficulty: return difficulty_ - 1;
    case IntroPage::FossilRules: return fossilRule_;
    case IntroPage::StompedSets: return -1;
    case IntroPage::SavedGames: return -1;
    }
    return -1;
}

void IntroMenuState::next()
{
    if (page_ == IntroPage::Main && mainSelection_ == 1) { pending_ = IntroPage::SavedGames; }
    else if (page_ == IntroPage::Main && mainSelection_ == 2) { tutorialRequested_ = true; }
    else if (page_ == IntroPage::SavedGames && saveGame_ >= 0 && std::size_t(saveGame_) < saveCount_) {
        continueRequested_ = true;
    }
    else if (page_ == IntroPage::Main && mainSelection_ == 0) {
        pending_ = IntroPage::Modes;
    } else if (page_ == IntroPage::Modes) {
        if (mode_ == GameMode::Fossil) {
            pending_ = IntroPage::FossilRules;
        } else if (mode_ == GameMode::Endless || mode_ == GameMode::TimeTrial) {
            pending_ = IntroPage::Difficulty;
        } else if (mode_ == GameMode::Stomped) {
            pending_ = IntroPage::StompedSets;
            if (stompedMasks_.size() == 1) {
                fixDifficulty();
                pending_ = IntroPage::Difficulty;
            }
        }
    } else if (page_ == IntroPage::StompedSets && !stompedMasks_.empty()) {
        fixDifficulty();
        pending_ = IntroPage::Difficulty;
    } else if (page_ == IntroPage::Difficulty && mode_ == GameMode::Stomped && difficultyEnabled(difficulty_)) {
        stompedStart_ = true;
    } else if (page_ == IntroPage::Difficulty && mode_ == GameMode::TimeTrial && difficultyEnabled(difficulty_)) {
        timeTrialStart_ = true;
    } else if (page_ == IntroPage::Difficulty && mode_ == GameMode::Endless && difficultyEnabled(difficulty_)) {
        endlessStart_ = true;
    } else if(page_==IntroPage::FossilRules&&mode_==GameMode::Fossil) {
        fossilStart_=true;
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
    } else if (page_ == IntroPage::Difficulty && id >= 0 && id <= 2 && difficultyEnabled(id + 1)) {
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
        if (page_ == IntroPage::Modes || page_ == IntroPage::SavedGames) { pending_ = IntroPage::Main; }
        else if (page_ == IntroPage::Difficulty && mode_ == GameMode::Stomped && stompedMasks_.size() > 1) {
            pending_ = IntroPage::StompedSets;
        } else if (page_ == IntroPage::Difficulty || page_ == IntroPage::FossilRules ||
            page_ == IntroPage::StompedSets) {
            pending_ = IntroPage::Modes;
        }
    }
}

void IntroMenuState::newGame()
{
    stompedStart_ = timeTrialStart_ = endlessStart_ = fossilStart_ = continueRequested_ = tutorialRequested_ = false;
    pending_ = IntroPage::Main;
    resetMain_ = true;
}

bool IntroMenuState::takeStompedStart()
{
    const bool result = stompedStart_;
    stompedStart_ = false;
    return result;
}

bool IntroMenuState::commitTransition()
{
    if (!pending_) { return false; }
    page_ = *pending_;
    pending_.reset();
    if (resetMain_) { mainSelection_ = 0; resetMain_ = false; }
    return true;
}

void IntroMenuState::setStompedSets(std::vector<std::uint8_t> masks)
{
    for (const auto mask : masks) {
        if (mask == 0 || mask > 7) { throw std::invalid_argument("Invalid Stomped difficulty mask"); }
    }
    stompedMasks_ = std::move(masks);
    stompedSet_ = 0;
}

bool IntroMenuState::difficultyEnabled(int difficulty) const
{
    if (difficulty < 1 || difficulty > 3) { return false; }
    if (mode_ != GameMode::Stomped) { return true; }
    return stompedSet_ < stompedMasks_.size() &&
        (stompedMasks_[stompedSet_] & (1u << (difficulty - 1))) != 0;
}

void IntroMenuState::fixDifficulty()
{
    // Original code increments and wraps until it finds an available skill.
    for (unsigned i = 0; i < 3 && !difficultyEnabled(difficulty_); ++i) {
        difficulty_ = difficulty_ % 3 + 1;
    }
}

void IntroMenuState::chooseStompedSet(std::size_t index)
{
    if (transitionPending() || page_ != IntroPage::StompedSets || index >= stompedMasks_.size()) { return; }
    if (index == stompedSet_) { next(); }
    else { stompedSet_ = index; }
}

void IntroMenuState::setSaveGames(std::size_t count, int preferred)
{
    if (count > 17 || preferred < -1 || (preferred >= 0 && std::size_t(preferred) >= count)) {
        throw std::invalid_argument("Invalid save catalog selection");
    }
    saveCount_ = count; saveGame_ = preferred;
}
void IntroMenuState::chooseSaveGame(std::size_t index)
{
    if (transitionPending() || page_ != IntroPage::SavedGames || index >= saveCount_) { return; }
    if (saveGame_ == int(index)) { next(); }
    else { saveGame_ = int(index); }
}
