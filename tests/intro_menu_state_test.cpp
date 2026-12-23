#include "intro_menu_state.h"

#include <iostream>
#include <stdexcept>

namespace {
void expect(bool condition, const char* message)
{
    if (!condition) { throw std::runtime_error(message); }
}

void commit(IntroMenuState& state, IntroPage expected)
{
    expect(state.transitionPending(), "Expected a queued transition");
    expect(state.commitTransition() && state.page() == expected, "Wrong destination page");
    expect(!state.commitTransition(), "Transition applied twice");
}

void testNavigation()
{
    IntroMenuState state;
    expect(state.page() == IntroPage::Main && state.mainSelection() == 0 &&
        state.mode() == GameMode::Endless && state.difficulty() == 1 && state.fossilRule() == 0,
        "Initial choices differ from the EXE constructors");
    state.press(7);
    expect(!state.transitionPending(), "Next activated before release");
    state.release(7);
    expect(state.page() == IntroPage::Main, "Transition changed page inside callback");
    state.press(11); // An old-page event later in the same event batch.
    state.release(9);
    expect(state.mainSelection() == 0, "Queued navigation accepts stale input");
    commit(state, IntroPage::Modes);
    expect(state.selectedButton() == 4, "Default Endless choice differs");
    state.press(5);
    expect(state.mode() == GameMode::Fossil && !state.transitionPending(),
        "Changing the mode advances without a second activation");
    state.release(5);
    expect(!state.transitionPending(), "Releasing a changed choice advances");
    state.press(5); // Selecting the current option has the same effect as Next.
    commit(state, IntroPage::FossilRules);
    state.press(1);
    expect(state.fossilRule() == 1 && !state.transitionPending(), "Panic selection failed");
    state.release(7);
    expect(!state.transitionPending(), "Unported gameplay branch changes page");
    state.release(9);
    commit(state, IntroPage::Modes);
    expect(state.mode() == GameMode::Fossil && state.fossilRule() == 1,
        "Back lost the selected mode or Fossil rule");
    state.press(6);
    state.release(7);
    commit(state, IntroPage::Difficulty);
    expect(state.mode() == GameMode::TimeTrial && state.difficulty() == 1,
        "Time Trial did not select the difficulty page");
    state.press(2);
    expect(state.difficulty() == 3 && !state.transitionPending(), "Hard difficulty selection failed");
    state.release(9);
    commit(state, IntroPage::Modes);
    state.press(4);
    state.release(7);
    commit(state, IntroPage::Difficulty);
    expect(state.mode() == GameMode::Endless && state.difficulty() == 3,
        "Difficulty did not persist across mode selection");
    state.release(9);
    commit(state, IntroPage::Modes);
    state.press(3);
    state.release(7);
    expect(state.mode() == GameMode::Stomped && !state.transitionPending(),
        "Unported Stomped level-list branch takes an invented route");
    state.release(9);
    commit(state, IntroPage::Main);
    state.press(11);
    state.release(7);
    expect(state.mainSelection() == 1 && !state.transitionPending(), "Continue takes a New Game route");
    state.press(12);
    state.release(7);
    expect(state.mainSelection() == 2 && !state.transitionPending(), "Tutorial takes a New Game route");
    state.newGame();
    commit(state, IntroPage::Main);
    expect(state.mainSelection() == 0 && state.mode() == GameMode::Stomped && state.difficulty() == 3,
        "Sidebar New Game reset unrelated configuration");
    state.press(10);
    commit(state, IntroPage::Modes);
    state.press(12);
    expect(state.mode() == GameMode::Stomped && !state.transitionPending(),
        "A hidden page's control changes state");
}
}

int main()
{
    try { testNavigation(); std::cout << "IntroScreen navigation checks passed\n"; return 0; }
    catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
}
