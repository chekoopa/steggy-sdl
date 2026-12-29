#include "tutorial_session.h"
#include "tutorial_scenes.h"

namespace {
const char* const messages[] = {
    "",
    "HI_THERE__MY_NAME_IS_INCHY_AND_IM_HERE_TO_SHOW_YOU_HOW_TO_PLAY_DYNOMITE",
    "YOU_CAN_EXIT_THIS_TUTORIAL_AT_ANY_TIME_BY_CLICKING_THE_NEW_GAME_BUTTON",
    "IF_YOU_WANT_TO_SKIP_THE_GAME_BASICS_AND_VIEW_INFORMATION_ABOUT_EACH_OF_THE_INDIVIDUAL_GAME_TYPES_CLICK_ONE_OF_THE_LINKS_BELOW__OTHERWISE_CLICK_CONTINUE",
    "LETS_START_WITH_SOME_INTRODUCTIONS_TO_MAKE_SURE_WERE_ALL_ON_THE_SAME_PAGE",
    "THIS_IS_THE_SLINGSHOT_MANNED_BY_THE_CLAW__THIS_IS_WHAT_YOU_HAVE_CONTROL_OVER",
    "THIS_IS_STEGGY__HE_HAS_THE_ENVIABLE_JOB_OF_LOADING_THE_SLINGSHOT",
    "THIS_IS_KRONEY__HE_TAKES_CARE_OF_TIMEKEEPING_DUTIES",
    "AND_THIS_IS_TANK__HE_HANDLES_THE_DETONATOR",
    "YOUVE_ALREADY_MET_ME__ILL_BE_AROUND_DURING_THE_GAME_TO_MAKE_ANNOUNCEMENTS",
    "AND_WE_CALL_THIS_BIG_MESS_OF_EGGS__THE_PUZZLE",
    "OKAY_THEN__THE_GOAL_OF_DYNOMITE_IS_TO_AIM_THE_SLINGSHOT_AND_FIRE_EGGS_AT_THE_PUZZLE",
    "SWEEP_YOUR_MOUSE_CURSOR_AROUND_THE_SCREEN_AND_OBSERVE_THE_SLINGSHOT_AND_AIM",
    "NOW_YOU_CAN_FIRE_AN_EGG_BY_CLICKING_THE_MOUSE_BUTTON__GO_AHEAD_AND_FIRE_A_FEW_EGGS_AND_CLICK_CONTINUE_WHEN_YOURE_FINISHED__NOTE_THAT_YOU_CAN_BOUNCE_EGGS_OFF_THE_WALLS",
    "UP_ABOVE_ME_YOULL_NOTICE_THAT_I_HAVE_TWO_EGGS_OF_THE_SAME_COLOR_RIGHT_NEXT_TO_EACH_OTHER",
    "FURTHERMORE_THERES_A_VERY_TEMPTING_STICK_OF_DYNAMITE_WEDGED_IN_THERE_WITH_THEM",
    "NOW_FIRE_THE_RED_EGG_IN_THE_SLINGSHOT_RIGHT_AT_THE_REG_EGGS_UP_ABOVE",
    "GREAT__HERES_THE_RULE_GET_THREE_OR_MORE_EGGS_OF_ONE_COLOR_IN_A_ROW_AND_TANK_WILL_DETONATE_THEM__THIS_IS_HOW_YOU_CLEAR_OUT_THE_PUZZLE",
    "WHEN_YOU_BREAK_SEVERAL_GROUPS_OF_EGGS_ONE_AFTER_ANOTHER_YOU_START_ACCUMULATING_COMBOS__COMBOS_MEAN_EXTRA_POINTS",
    "PLUS_IF_YOU_CAN_SCORE_SEVEN_COMBOS_IN_A_ROW_YOULL_RECEIVE_A_SPECIAL_SECRET_DYNOMITE_BONUS",
    "BUT_THERES_ONE_OTHER_LITTLE_WRINKLE_TO_BE_EXPLAINED",
    "DETONATE_THE_BLUE_EGGS_IN_THE_PUZZLE__AND_WATCH_THE_RED_EGGS",
    "AHA__IF_ANY_EGGS_ARE_LEFT_UNSUPPORTED_IN_THE_PUZZLE__THEYLL_FALL__USE_THIS_TO_YOUR_ADVANTAGE",
    "ROCKS_CAN_APPEAR_IN_THE_PUZZLE_AND_THE_ONLY_WAY_TO_GET_RID_OF_THEM_IS_TO_MAKE_THEM_FALL_BY_BREAKING_THE_EGGS_ABOVE_THEM",
    "YOU_SCORE_POINTS_FOR_EVERY_EGG_YOU_BREAK_AND_THAT_SCORE_WILL_BE_MULTIPLIED_BY_HOW_MANY_EGGS_OR_ROCKS_FALL",
};
TutorialStep presentation(int state)
{
    TutorialStep step{state,messages[state],230,100,420,100,0,0,{},false,false};
    switch (state) {
    case 2: step.x=110; step.width=470; step.insetX=50; step.target=TutorialPoint{75,172}; break;
    case 3: step.height=300; step.modeLinks=true; break;
    case 5: step.x=270; step.y=250; step.height=150; step.target=TutorialPoint{397,480}; break;
    case 6: step.x=250; step.y=220; step.height=150; step.target=TutorialPoint{275,450}; break;
    case 7: step.x=400; step.y=170; step.width=330; step.height=125; step.insetY=25; step.target=TutorialPoint{569,103}; break;
    case 8: step.x=380; step.y=270; step.width=350; step.height=150; step.target=TutorialPoint{515,434}; break;
    case 9: step.x=126; step.y=300; step.width=455; step.insetX=35; step.target=TutorialPoint{80,346}; break;
    case 10: step.x=200; step.y=150; step.height=135; step.insetY=35; step.target=TutorialPoint{370,72}; break;
    case 12: case 13: step.y=80; break;
    case 14: step.y=120; step.height=125; step.insetY=25; step.target=TutorialPoint{408,65}; break;
    case 15: step.y=120; break;
    case 16: case 21: step.y=200; step.waitForGame=true;
        if (state==21) { step.height=125; step.insetY=25; step.target=TutorialPoint{470,0}; }
        break;
    case 17: case 18: case 20: case 22: case 24: step.y=200; break;
    case 19: step.y=220; break;
    case 23: step.y=180; step.height=125; step.insetY=25; step.target=TutorialPoint{402,138}; break;
    default: break;
    }
    return step;
}
}
TutorialSession::TutorialSession(std::uint32_t seed) : runtime_(1,seed,true)
{
    // 0x43A530 sets the initial aim before blocking the game's input.
    runtime_.aimScripted(305,300);
}
TutorialObservations TutorialSession::observe() const
{
    TutorialObservations observations;
    const auto& grid = runtime_.field().grid;
    observations.gridY = grid.originY; observations.gridLastRow = grid.lastRow;
    observations.gridBottom = runtime_.cachedBottom();
    observations.grid1632 = (grid.cell(4,3)&255) != 0;
    observations.grid2028 = (grid.cell(5,2)&255) != 0;
    observations.bonusMask = runtime_.bonusMask(); observations.dangerTicks = int(runtime_.dangerTicks());
    observations.game180 = int(runtime_.shots().acceptedClicks());
    observations.gameOver305 = runtime_.motion().phase() == EndlessMotion::Phase::GameOver ? 1 : 0;
    observations.gameOverAlpha = int(runtime_.motion().gameOverAlpha());
    return observations;
}
std::optional<TutorialFlow::Entry> TutorialSession::enter(int state, TutorialObservations& observations)
{
    if (state < 0 || state > 24) { return {}; }
    if (state == 0) { step_.reset(); observations=observe(); return TutorialFlow::Entry{}; }
    auto gates = runtime_.scriptGates();
    if (state == 11 || state == 23) {
        runtime_.editMotion().setReady(true); runtime_.editMotion().setEntryTarget(-35);
    }
    if (state == 12) { gates.inputBlocked580=0; gates.aimOnly128=1; runtime_.clearScriptedGrid(); }
    else if (state == 13 || state == 16 || state == 21) { gates.inputBlocked580=0; gates.aimOnly128=0; }
    else if (state >= 14) { gates.inputBlocked580=1; gates.aimOnly128=1; }
    runtime_.setGates(gates);
    if (const auto recipe = tutorialStaticScene(unsigned(state))) {
        runtime_.clearScriptedGrid();
        for (const auto& cell : recipe->cells) { runtime_.placeScriptedEgg(cell.position,cell.type); }
        auto& grid = runtime_.editField().grid;
        grid.originY = float(-((double(grid.lastRow)+1.0)*33.0+16.0));
        if (recipe->loadedType) { runtime_.beginScriptedCharge(*recipe->loadedType); }
    }
    step_ = presentation(state);
    observations = observe();
    return TutorialFlow::Entry{step_->waitForGame};
}
void TutorialSession::update()
{
    if (paused() || unsupported_) { return; }
    // Root-widget order: game Update precedes Tutor Update.
    runtime_.update();
    auto observations = observe();
    const auto action = flow_.update(observations,[this](int state, TutorialObservations& sample) { return enter(state,sample); });
    if (action.clearGrid) { runtime_.clearScriptedGrid(); }
    if (action.gridY) { runtime_.editField().grid.originY = *action.gridY; }
    if (action.game616Field28) { runtime_.editField().descent.setRate(*action.game616Field28); }
    if (action.kroneyDuration) { runtime_.editKroney().setDuration(*action.kroneyDuration); }
    if (flow_.state() != flow_.enteredState()) { step_.reset(); }
    if (action.entryRequested) { unsupported_ = *action.entryRequested; }
}
bool TutorialSession::button(int id)
{
    if (paused() || unsupported_ || !step_) { return false; }
    if (id == 100) { if (step_->waitForGame) { return false; } }
    else if (id < 1000 || id > 1003 || !step_->modeLinks) { return false; }
    if (!flow_.button(id)) { return false; }
    step_.reset();
    return true;
}
