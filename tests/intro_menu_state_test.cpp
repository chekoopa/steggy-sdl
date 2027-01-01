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
    expect(state.transitionPending()&&state.takeFossilStart()&&!state.takeFossilStart(),"Fossil Play did not defer exactly one start request");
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
    commit(state, IntroPage::StompedSets);
    state.release(7);
    expect(!state.transitionPending(), "An empty Stomped catalog allows Next");
    state.release(9);
    commit(state, IntroPage::Modes);
    state.release(9);
    commit(state, IntroPage::Main);
    state.press(11);
    state.release(7);
    expect(state.mainSelection() == 1 && !state.takeContinueRequest() && state.page() == IntroPage::Main && state.transitionPending(),
        "Continue did not defer entering slot selection");
    commit(state,IntroPage::SavedGames);
    state.release(9); commit(state,IntroPage::Main);
    state.press(12);
    state.release(7);
    expect(state.mainSelection() == 2 && state.transitionPending() && state.page() == IntroPage::Main,
        "Tutorial did not defer its launch on the Main page");
    state.newGame();
    commit(state, IntroPage::Main);
    expect(state.mainSelection() == 0 && state.mode() == GameMode::Stomped && state.difficulty() == 3 && !state.takeTutorialRequest(),
        "Sidebar New Game reset unrelated configuration");
    state.press(10);
    commit(state, IntroPage::Modes);
    state.press(12);
    expect(state.mode() == GameMode::Stomped && !state.transitionPending(),
        "A hidden page's control changes state");
}

void testStomped()
{
    IntroMenuState state;
    state.setStompedSets({5}); // Easy and Hard.
    state.release(7); commit(state, IntroPage::Modes);
    state.press(3); state.release(7); commit(state, IntroPage::Difficulty);
    expect(state.difficultyEnabled(1) && !state.difficultyEnabled(2) && state.difficultyEnabled(3),
        "Single-set difficulty mask ignored");
    state.press(1);
    expect(state.difficulty() == 1, "A missing difficulty can be selected");
    state.press(2);
    state.release(9); commit(state, IntroPage::Modes);
    expect(state.difficulty() == 3, "Back lost the difficulty for a single set");
    state.setStompedSets({1, 2, 4});
    state.release(7); commit(state, IntroPage::StompedSets);
    state.chooseStompedSet(1);
    expect(state.stompedSet() == 1 && !state.transitionPending(), "Changing a set advances immediately");
    state.chooseStompedSet(1);
    commit(state, IntroPage::Difficulty);
    expect(state.difficulty() == 2, "Difficulty did not wrap to the next available value");
    state.release(9); commit(state, IntroPage::StompedSets);
    expect(state.stompedSet() == 1, "Back lost the selected set");
    state.chooseStompedSet(20);
    expect(state.stompedSet() == 1, "Out-of-range set was accepted");
    state.chooseStompedSet(2); state.release(7); commit(state, IntroPage::Difficulty);
    expect(state.difficulty() == 3, "Hard-only set selected another difficulty");
    state.release(9); commit(state, IntroPage::StompedSets);
    state.chooseStompedSet(0); state.release(7); commit(state, IntroPage::Difficulty);
    expect(state.difficulty() == 1, "Easy-only set did not wrap from Hard");
    state.release(7);
    expect(state.transitionPending() && state.takeStompedStart() && !state.takeStompedStart(),
        "Let's Play does not emit exactly one Stomped launch request");
    expect(state.page() == IntroPage::Difficulty && !state.transitionPending(),
        "Taking the launch request changes the configuration page");
}
}

void testContinueRequest()
{
    IntroMenuState continueMenu;
    continueMenu.press(11); continueMenu.release(7);
    expect(continueMenu.transitionPending() && !continueMenu.takeContinueRequest() &&
        continueMenu.page() == IntroPage::Main,"Continue bypassed deferred slot selection");
    continueMenu.chooseSaveGame(0); // Old-page input cannot choose a new-page slot.
    commit(continueMenu,IntroPage::SavedGames);
    continueMenu.setSaveGames(0); continueMenu.release(7);
    expect(!continueMenu.transitionPending() && continueMenu.saveGame() == -1,"Empty catalog can launch");
    continueMenu.setSaveGames(8); continueMenu.release(7);
    expect(!continueMenu.takeContinueRequest(),"Let's Play accepts no selection");
    continueMenu.chooseSaveGame(2);
    expect(continueMenu.saveGame() == 2 && !continueMenu.transitionPending(),"Slot choice launches immediately");
    continueMenu.chooseSaveGame(8);
    expect(continueMenu.saveGame() == 2,"Missing slot can be selected");
    continueMenu.chooseSaveGame(2); continueMenu.chooseSaveGame(4); continueMenu.release(9);
    expect(continueMenu.transitionPending() && continueMenu.saveGame() == 2 && continueMenu.takeContinueRequest() &&
        !continueMenu.takeContinueRequest(),"Active-slot click did not confirm once or accepted stale input");
    continueMenu.release(9); commit(continueMenu,IntroPage::Main);
    expect(continueMenu.mainSelection() == 1,"Back lost Continue selection");
    continueMenu.press(11); commit(continueMenu,IntroPage::SavedGames);
    continueMenu.setSaveGames(9,8); continueMenu.chooseSaveGame(8);
    expect(continueMenu.takeContinueRequest() && continueMenu.saveGame() == 8,"F5 entry was not preferred");
    continueMenu.newGame(); commit(continueMenu,IntroPage::Main);
    expect(!continueMenu.takeContinueRequest() && continueMenu.mainSelection() == 0,"New Game retained a load request");
}

void testTutorialRequest()
{
    IntroMenuState state;
    state.press(12);
    expect(state.mainSelection() == 2 && !state.transitionPending() && !state.takeTutorialRequest(),
        "Choosing Tutorial launched before confirmation");
    state.release(12); state.press(7);
    expect(!state.transitionPending(), "Tutorial launched on a choice release or Next press");
    state.release(7);
    expect(state.transitionPending() && state.page() == IntroPage::Main && !state.commitTransition(),
        "Tutorial created a page transition inside its callback");
    state.press(10); state.release(9); state.press(11); state.release(7);
    expect(state.mainSelection() == 2 && state.page() == IntroPage::Main,
        "Pending Tutorial request accepted stale menu input");
    expect(state.takeTutorialRequest() && !state.takeTutorialRequest() && !state.transitionPending() &&
        !state.takeStompedStart() && !state.takeContinueRequest(), "Tutorial request was not isolated and one-shot");
    state.press(12); state.release(12);
    expect(state.transitionPending() && state.takeTutorialRequest() && !state.takeTutorialRequest(),
        "Clicking the active Tutorial option did not confirm exactly once");
    state.press(12); state.newGame(); commit(state,IntroPage::Main);
    expect(state.mainSelection() == 0 && !state.takeTutorialRequest() && !state.transitionPending(),
        "New Game retained a Tutorial request");
    state.press(10); commit(state,IntroPage::Modes); state.press(12);
    expect(!state.takeTutorialRequest() && state.mode() == GameMode::Endless && !state.transitionPending(),
        "A hidden Tutorial control requested a launch from another page");
}

void testTimeTrialRequest()
{
    IntroMenuState state;
    state.release(7); commit(state,IntroPage::Modes);
    state.press(6); state.release(7); commit(state,IntroPage::Difficulty);
    state.press(1);
    expect(state.difficulty()==2 && !state.transitionPending(),"Changing Time Trial skill launched a game");
    state.press(1); state.release(1); state.press(2); state.release(9);
    expect(state.transitionPending() && state.difficulty()==2 && state.page()==IntroPage::Difficulty &&
        !state.commitTransition(),"Time Trial did not defer launch or accepted stale input");
    expect(state.takeTimeTrialStart() && !state.takeTimeTrialStart() && !state.transitionPending() &&
        !state.takeStompedStart() && !state.takeTutorialRequest(),"Time Trial launch was not isolated and one-shot");
    state.release(7);
    expect(state.takeTimeTrialStart(),"Let's Play did not launch Time Trial");
    state.press(1); state.newGame(); commit(state,IntroPage::Main);
    expect(!state.takeTimeTrialStart() && state.mode()==GameMode::TimeTrial && state.difficulty()==2,
        "Returning to Main retained the pending launch or lost Time Trial settings");
}

int main()
{
    try { testNavigation(); testStomped(); testContinueRequest(); testTutorialRequest(); testTimeTrialRequest();
        std::cout << "IntroScreen navigation and deferred gameplay request checks passed\n"; return 0; }
    catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
}
