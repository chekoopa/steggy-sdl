#include "tutorial_session.h"
#include "tutorial_scenes.h"
#include "stomped_board_preview.h"
#include "fossil_session.h"
#include "time_trial_runtime.h"
#include <stdexcept>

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
    "NOW_LETS_LOOK_AT_THIS_SITUATION__SOMETIMES_AN_EGG_GETS_A_LITTLE_SHAKY__SO_TO_SPEAK",
    "WHEN_YOU_SEE_A_WIGGLING_EGG_LIKE_THIS_IT_MEANS_A_BONUS_BABY_IS_READY_TO_HATCH__IT_WONT_LAST_FOREVER_SO_YOU_HAVE_TO_BE_ON_THE_BALL",
    "SO_BE_QUICK__FIRE_AT_THE_GREEN_EGGS_TO_GET_THE_BONUS_BABY",
    "HATCHING_A_BONUS_BABY_WILL_GET_YOU_SOME_BONUS_POINTS__AND_A_LITTLE_SOMETHING_EXTRA_TOO__FIRE_A_COUPLE_MORE_EGGS_AND_WATCH_THE_EGGS_THAT_STEGGY_PICKS",
    "WELL_FOR_BREAKING_THE_BONUS_BABY_WE_GET_TO_FIRE_AN_EGG_WITH_A_BONUS_ITEM_ON_IT",
    "YOU_CAN_FIRE_A_BONUS_EGG_INTO_THE_PUZZLE_AND_THEN_DETONATE_IT_TO_USE_THE_BONUS_ITEM",
    "THERE_ARE_MANY_DIFFERENT_BONUS_TYPES__SOME_WILL_HELP_YOU_GET_HIGHER_SCORES_AND_OTHERS_WILL_HELP_YOU_PLAY_LONGER",
    "THIS_IS_THE_LIGHTBULB_BONUS__WHEN_THIS_ITEM_IS_ACTIVE_YOU_CAN_TELL_EXACTLY_WHERE_YOUR_EGGS_WILL_END_UP_WHEN_YOU_SHOOT",
    "THIS_IS_A_SCORE_MULTIPLIER_BONUS__WHEN_THIS_IS_ACTIVE_ANY_POINTS_YOU_SCORE_WILL_BE_DOUBLED_TRIPLED_OR_EVEN_QUADRUPLED",
    "THIS_RAISE_BONUS_WILL_PUSH_THE_WHOLE_PUZZLE_UPWARD",
    "THE_WIDEN_BONUS_WILL_EXPAND_YOUR_SCREEN_GIVING_YOU_MORE_EGGS_TO_BREAK",
    "THE_NARROW_BONUS_DOES_JUST_THE_OPPOSITE",
    "MEANWHILE_THE_VIRTUAL_EGG_BONUS_WILL_GIVE_YOU_EXTRA_POINTS_AS_THOUGH_YOU_BROKE_THIS_MANY_EXTRA_EGGS",
    "EACH_BONUS_ITEM_HAS_A_DIFFERENT_DURATION__SOME_LIKE_THE_LIGHTBULB_LAST_A_LONG_TIME__OTHERS_LIKE_THE_VIRTUAL_EGG_HAPPEN_INSTANTLY",
    "SO_LETS_TRY_A_LIGHTBULB_BONUS__FIRE_AT_WILL",
    "WHEN_YOU_DETONATE_A_BONUS_ITEM_ITLL_SPIN_AROUND_KRONEY_UNTIL_IT_RUNS_OUT",
    "AND_NOW_WEVE_GOT_TO_BROACH_A_DIFFICULT_SUBJECT__LOSING_THE_GAME",
    "THIS_IS_THE_WARNING_LINE__WHEN_AN_EGG_GETS_BELOW_THE_WARNING_LINE_YOU_ARE_IN_DANGER_OF_LOSING_THE_GAME",
    "GO_AHEAD_AND_FIRE_SOME_EGGS_INTO_THE_PUZZLE__FIRE_AWAY_UNTIL_YOU_GET_AN_EGG_BELOW_THE_WARNING_LINE",
    "NOW_YOUVE_DONE_IT__YOUVE_GOT_AN_EGG_THATS_TOO_LOW__YOU_HAVE_ABOUT_THREE_SECONDS_TO_BREAK_THAT_EGG_OR_ELSE",
    "NOW_YOUVE_DONE_IT__YOUVE_GOT_AN_EGG_THATS_TOO_LOW__YOU_HAVE_ABOUT_THREE_SECONDS_TO_BREAK_THAT_EGG_OR_ELSE", // 45 retains 44's text off screen.
    "OUCH",
    "BUT_ALL_IS_NOT_LOST__THERES_A_LITTLE_BUTTON_OVER_HERE_THAT_YOU_CAN_USE_TO_SAVE_YOUR_GAME_WHEN_THINGS_GET_HAIRY",
    "THAT_MEANS_YOU_CAN_SAVE_YOUR_GAME_AND_CONTINUE_IT_FROM_THE_MAIN_MENU_AT_ANY_TIME",
    "AND_THATS_HOW_TO_PLAY_DYNOMITE__YOU_CAN_QUIT_THE_TUTORIAL_NOW_BY_CLICKING_THE_NEW_GAME_BUTTON_OR_STICK_AROUND_AND_ILL_TELL_YOU_ABOUT_EACH_OF_THE_GAME_TYPES",
    "", // 50 replaces the game and immediately advances without a presentation.
    "OKAY__GLAD_YOU_COULD_STICK_AROUND__WHEN_YOU_START_A_NEW_GAME_YOU_GET_A_CHOICE_OF_FOUR_GAMES_TO_PLAY__ENDLESS_PUZZLE__STOMPED_PUZZLE__FOSSIL_CHALLENGE__AND_TIME_TRIAL",
    "SO_LETS_TALK_ABOUT_ENDLESS_PUZZLES",
    "IN_THE_ENDLESS_PUZZLE_YOU_ARE_FACED_WITH_AN_EVER_DESCENDING_WALL_OF_EGGS__YOUR_GOAL_IS_TO_KEEP_THEM_ABOVE_THE_WARNING_LINE",
    "LETS_TRY_IT_FOR_A_FEW_SECONDS__FIRE_AWAY",
    "ITS_EASY_ENOUGH__BUT_THERES_A_CATCH__AS_YOU_CLEAR_AWAY_MORE_EGGS_THE_PUZZLE_WILL_START_FALLING_FASTER_BUT_IF_THE_EGGS_GET_TOO_LOW_ITLL_SLOW_DOWN_AGAIN",
    "AND_YOU_NEED_TO_KEEP_AN_EYE_ON_KRONEYS_HOURGLASS",
    "LET_ME_SPEED_UP_KRONEY_A_BIT__AND_WATCH_WHAT_HE_DOES_AS_THE_SAND_RUNS_OUT",
    "THIS_IS_WHIRLEY",
    "WHIRLEY_APPEARS_IN_ENDLESS_PUZZLES_CARRYING_AN_EGG_COLOR_THATS_NOT_ON_THE_SCREEN",
    "IF_WHIRLEY_GETS_TO_THE_TOP_OF_THE_SCREEN_HELL_ADD_THAT_EGG_TO_THE_PUZZLE__THE_MORE_COLORS_IN_THE_PUZZLE_THE_HARDER_IT_IS_TO_GET_GROUPS_OF_THREE_OR_MORE",
    "SO_WHEN_YOU_SEE_WHIRLEY_YOU_CAN_SHOOT_AT_HIS_EGG__THIS_PREVENTS_A_NEW_EGG_FROM_GETTING_ADDED_TO_THE_PUZZLE",
    "GO_AHEAD__IVE_STOPPED_WHIRLEY_IN_HIS_TRACKS__LET_HIM_HAVE_IT",
    "NICE__BUT_WHEN_YOU_SHOOT_WHIRLEY_THE_PUZZLE_SPEEDS_UP_VERY_SLIGHTLY__IT_WONT_SLOW_DOWN_AGAIN_UNTIL_WHIRLEY_MANAGES_TO_GET_TO_THE_TOP",
    "SO_ITS_YOUR_CHOICE__DO_YOU_WANT_A_FASTER_PUZZLE_OR_DO_YOU_WANT_MORE_EGGS",
    "THATS_THE_ENDLESS_PUZZLE__IT_CAN_BE_VERY_EASY_OR_VERY_HARD_DEPENDING_ON_HOW_YOU_CHOOSE_TO_PLAY",
    "", // 66 replaces Endless with the actual Stomped game.
    "THE_SECOND_TYPE_OF_PUZZLE_IS_THE_STOMPED_PUZZLE",
    "IN_THE_STOMPEd_PUZZLE_YOUR_GOAL_IS_TO_CLEAR_LEVELS_OF_CREATIVELY_ARRANGED_EGGS",
    "YOU_CAN_USE_THE_EDITOR_AVAILABLE_IN_THE_OPTIONS_SCREEN_TO_SET_UP_YOUR_OWN_LEVELS_TO_TRADE_WITH_FRIENDS_TOO",
    "NOW_KRONEY_DOESNT_APPEAR_IN_THE_STOMPED_PUZZLE__INSTEAD_WE_HAVE_THE_MAMA_METER",
    "MAMA_BRONTOSAURUS_DOESNT_CARE_MUCH_FOR_FOLKS_FIRING_HER_EGGS_AROUND__YOULL_NOTICE_THAT_EVERY_TIME_YOU_FIRE_AN_EGG_MAMAS_TEMPER_RISES",
    "FIRE_A_FEW_EGGS_NOW_AND_WATCH_THE_MAMA_METER",
    "MAMAS_GETTING_MAD_NOW",
    "GO_AHEAD_AND_FIRE_A_FEW_MORE_EGGS",
    "WHEN_THE_MAMA_METER_GETS_TO_THE_TOP_MAMA_COOLS_OFF_BY_PUTTING_HER_FOOT_DOWN",
    "SO_IF_YOU_FIRE_ENOUGH_EGGS_MAMA_WILL_SQUASH_YOU_FLAT",
    "STOMPED_PUZZLES_CAN_BE_SLOW_PACED_GAMES_THAT_GIVE_YOU_TIME_TO_THINK_ABOUT_WHERE_AND_WHY_YOURE_GOING_TO_SHOOT_EACH_EGG",
    "BUT_BEWARE__SOME_OF_THE_HARDER_PUZZLES_CAN_TWIST_YOUR_MIND",
    "", // 79 replaces the active game with actual Strategic Fossil.
    "NOW_I_WANT_TO_TALK_TO_YOU_ABOUT_THE_FOSSIL_CHALLENGE",
    "THERES_ONLY_ONE_SKILL_LEVEL_IN_THE_FOSSIL_CHALLENGE__IT_STARTS_OUT_EASY_AND_ENDS_UP_HARD",
    "HERES_A_FOSSIL",
    "WELL_ITS_A_FRAGMENT_OF_A_FOSSIL__EVERY_FOSSIL_HERE_IS_MADE_UP_OF_THREE_FRAGMENTS",
    "YOUR_GOAL_IS_TO_BREAK_ALL_THE_EGGS_AROUND_THE_FOSSIL_SO_THAT_IT_FALLS",
    "THE_FOSSIL_PUZZLE_HAS_TWO_PLAY_MODES__STRATEGIC_AND_PANIC",
    "STRATEGIC_MODE_IS_GEARED_MORE_TOWARD_PEOPLE_WHO_PREFER_A_THOUGHFUL_PUZZLE_AND_RELY_LESS_ON_THEIR_REFLEXES",
    "IN_STRATEGIC_MODE_THE_EGGS_DONT_MOVE__YET___THINK_OF_IT_AS_A_STOMPED_PUZZLE_WITHOUT_THE_MAMA_METER",
    "AND_KRONEYS_BACK",
    "WHEN_KRONEYS_SAND_RUNS_OUT_THE_WHOLE_PUZZLE_WILL_SHIFT_DOWN_A_BIT__SO_STRATEGIC_MODE_GIVES_YOU_MORE_TIME_TO_MAKE_DECISIONS__BUT_NOT_ALL_THE_TIME_IN_THE_WORLD",
    "BUT_PANIC_MODE_IS_MORE_INTENSE__THE_WALL_OF_EGGS_WILL_SLOWLY_COME_DOWN_TOWARD_YOU_CONSTANTLY_AND_YOU_HAVE_TO_SHOOT_AS_QUICKLY_AS_YOU_CAN",
    "TO_MAKE_MATTERS_WORSE_WHENEVER_KRONEYS_SAND_RUNS_OTU_THE_PUZZLE_WILL_SPEED_UP_PERMANENTLY",
    "SO_CHOOSE_YOUR_FOSSIL_GAME_MODE_CAREFULLY__IF_YOURE_A_THINKER_GO_STRATEGIC__IF_YOU_WANT_ACTION_PANIC_IS_RIGHT_FOR_YOU",
    "DOWN_HERE_YOULL_SEE_THE_MUSEUM_BUTTON__GO_AHEAD_AND_CLICK_IT",
    "WELCOME_TO_THE_GLORIOUS_DYNOMITE_MUSEUM",
    "THE_MUSEUM_SHOWS_YOU_ALL_THE_FOSSILS_YOU_HAVE_COMPLETED_AND_ALL_THE_FOSSILS_YOU_HAVE_LEFT_TO_GO",
    "THE_TWO_ARROWS_AT_THE_BOTTOM_OF_THE_SCREEN_WILL_LET_YOU_VIEW_FOSSILS_THAT_ARE_OFFSCREEN__TRY_IT",
    "AND_I_DONT_MIND_TELLING_YOU_IF_YOU_MANAGE_TO_ASSEMBLE_ALL_THE_FOSSILS_YOULL_GET_A_RATHER_LARGE_BONUS",
    "THATS_THE_FOSSIL_CHALLENGE__CLOSE_THE_MUSEUM_AND_WELL_GO_ON_TO_TIME_TRIAL",
    "", // 99 replaces the active game with actual Normal Time Trial.
    "THE_LAST_GAME_TYPE_IS_THE_TIME_TRIAL",
    "IT_LOOKS_FORMIDABLE_BUT_DONT_BE_INTIMIDATED__THE_GOAL_HERE_IS_JUST_TO_CLEAR_THE_WHOLE_PUZZLE_OF_EGGS_AS_QUICKLY_AS_YOU_CAN",
    "THE_TIME_TRIAL_IS_A_FAIRLY_RELAXING_GAME__YOU_HAVE_NOTHING_TO_FEAR_FROM_MAMAS_FOOT_BECAUSE_IN_TIME_TRIAL_YOU_CANT_LOSE",
    "GO_AHEAD__FIRE_SOME_EGGS_AT_THE_PUZZLE_AND_WATCH_WHAT_HAPPENS_WHEN_YOU_GET_EGGS_BELOW_THE_WARNING_LINE",
    "EASY_ENOUGH__YOU_CAN_SHOOT_TO_YOUR_HEARTS_CONTENT_AND_THE_PUZZLE_JUST_KEEPS_MOVING_UP",
    "LOOKY_HERE",
    "THE_ROWS_TO_GO_COUNTER_LETS_YOU_KNOW_HOW_MANY_ROWS_OF_EGGS_ARE_UP_ABOVE",
    "AS_YOU_BREAK_EGGS_THE_WHOLE_PUZZLE_WILL_SLIP_DOWNWARD_TO_THE_WARNING_LINE_AND_YOU_CAN_CONTINUE_CLEARING_OFF_EGGS",
    "SPEED_IS_ESSENTIAL_FOR_GETTING_A_HIGH_SCORE_BUT_THE_TIME_TRIAL_GAME_IS_A_GOOD_PLACE_TO_RELAX_AND_PRACTICE_YOUR_TRICK_SHOTS",
    "WELL_THATS_ALL_I_CAN_TELL_YOU_ABOUT_DYNOMITE__YOURE_READY_FOR_YOUR_FIRST_GAME",
    "SO_GET_OUT_THERE_AND_IMPRESS_ME_WITH_SOME_HIGH_SCORES",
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
    case 17: case 18: case 20: case 22: case 24: case 26: case 30: step.y=200; break;
    case 19: step.y=220; break;
    case 23: step.y=180; step.height=125; step.insetY=25; step.target=TutorialPoint{402,138}; break;
    case 25: step.x=330; step.y=130; step.width=380; step.height=135; step.insetY=35; step.target=TutorialPoint{415,85}; break;
    case 27: step.y=250; step.waitForGame=true; break;
    case 28: step.x=250; step.y=220; step.height=150; step.target=TutorialPoint{275,450}; step.waitForGame=true; break;
    case 29: step.x=255; step.y=305; step.height=150; step.target=TutorialPoint{395,460}; break;
    case 31: step.x=200; step.y=150; break;
    case 32: step.x=300; step.y=80; step.height=150; step.target=TutorialPoint{379,227}; break;
    case 33: step.x=250; step.y=10; step.height=150; step.target=TutorialPoint{315,159}; break;
    case 34: step.x=400; step.y=190; step.width=320; step.height=135; step.insetY=35; step.target=TutorialPoint{497,193}; break;
    case 35: step.x=320; step.y=105; step.height=135; step.insetY=35; step.target=TutorialPoint{430,125}; break;
    case 36: step.x=320; step.y=125; step.height=135; step.insetY=35; step.target=TutorialPoint{365,125}; break;
    case 37: step.x=370; step.y=59; step.width=370; step.height=145; step.insetY=35; step.target=TutorialPoint{462,59}; break;
    case 38: step.x=180; step.y=200; step.width=520; step.height=110; break;
    case 39: step.y=200; step.waitForGame=true; break;
    case 40: step.x=400; step.y=155; step.width=320; step.height=140; step.insetY=30; step.target=TutorialPoint{563,130}; break;
    case 41: step.y=200; step.height=140; step.insetY=30; break;
    case 42: step.x=300; step.y=225; step.height=180; step.insetY=30; step.target=TutorialPoint{405,388}; break;
    case 43: step.y=180; step.waitForGame=true; break;
    case 44: step.y=200; break;
    case 45: step.x=-5000; step.y=200; step.height=150; step.waitForGame=true; break;
    case 46: step.x=300; step.y=160; step.width=300; step.height=150; break;
    case 47: step.x=30; step.y=280; step.width=470; step.height=150; step.insetX=50; step.target=TutorialPoint{45,296}; break;
    case 48: case 49: step.y=180; step.height=150; break;
    case 51: case 55: step.y=200; step.height=150; break;
    case 52: step.y=180; step.height=150; break;
    case 53: step.y=200; step.height=175; step.insetY=25; step.target=TutorialPoint{395,40}; break;
    case 54: step.y=40; step.height=150; step.waitForGame=true; break;
    case 56: step.x=400; step.y=170; step.width=330; step.height=125; step.insetY=25; step.target=TutorialPoint{569,103}; break;
    case 57: step.x=350; step.y=200; step.width=330; step.waitForGame=true; break;
    case 58: step.width=330; step.height=130; break; // Coordinates are sampled from the actual carrier on entry.
    case 59: step.y=200; step.height=130; break;
    case 60: step.y=150; step.height=130; break;
    case 61: case 62: step.y=160; step.height=130; step.waitForGame=state==62; break;
    case 63: case 64: step.y=170; step.height=130; break;
    case 65: step.y=180; step.height=130; break;
    case 67: case 69: case 71: case 75: step.y=200; step.height=130; break;
    case 68: step.y=180; step.height=130; break;
    case 70: step.x=400; step.y=300; step.width=330; step.height=145; step.insetY=25; step.target=TutorialPoint{540,220}; break;
    case 72: step.x=380; step.y=50; step.width=320; step.height=130; step.target=TutorialPoint{540,220}; step.waitForGame=true; break;
    case 73: step.x=431; step.y=226; step.width=320; step.height=130; step.target=TutorialPoint{560,412}; break;
    case 74: step.y=50; step.height=130; step.waitForGame=true; break;
    case 76: step.y=250; step.height=130; break;
    case 77: step.y=220; step.height=130; break;
    case 78: step.y=210; step.height=130; break;
    case 80: case 81: case 84: case 96: case 97: case 98: step.y=210; step.height=130; break;
    case 82: step.x=380; step.y=113; step.width=320; step.height=160; step.insetY=30; step.target=TutorialPoint{384,113}; break;
    case 83: case 86: case 87: case 94: step.y=200; step.height=130; break;
    case 85: step.y=215; step.height=130; break;
    case 88: step.x=400; step.y=170; step.width=330; step.height=155; step.insetY=25; step.target=TutorialPoint{569,103}; break;
    case 89: case 90: case 91: case 92: step.y=170; step.height=155; step.insetY=25;
        if(state==91) { step.x=200; } if(state==92) { step.x=205; } break;
    case 93: step.x=124; step.y=370; step.width=455; step.height=130; step.insetX=35; step.target=TutorialPoint{109,402}; step.waitForGame=true; break;
    case 95: step.y=205; step.height=130; break;
    case 100: case 107: case 110: step.y=210; step.height=130; break;
    case 101: case 102: case 104: case 106: case 108: case 109: step.y=200; step.height=130; break;
    case 103: step.y=100; step.height=130; step.waitForGame=true; break;
    case 105: step.x=470; step.y=313; step.width=260; step.height=155; step.insetY=25; step.target=TutorialPoint{595,313}; break;
    default: break;
    }
    return step;
}
}
TutorialSession::TutorialSession(std::uint32_t seed, StompedFactory factory, FossilFactory fossilFactory, TimeTrialFactory timeTrialFactory)
    : TutorialSession(EggRandom(seed>>1,seed),std::move(factory),std::move(fossilFactory),std::move(timeTrialFactory)) {}
TutorialSession::TutorialSession(EggRandom random, StompedFactory factory, FossilFactory fossilFactory, TimeTrialFactory timeTrialFactory)
    : runtime_(1,std::move(random),true), stompedFactory_(std::move(factory)), fossilFactory_(std::move(fossilFactory)),timeTrialFactory_(std::move(timeTrialFactory))
{
    // 0x43A530 sets the initial aim before blocking the game's input.
    runtime_.aimScripted(305,300);
}
TutorialSession::~TutorialSession() = default;
EggRandom TutorialSession::randomState() const
{
    if(timeTrial_) { return timeTrial_->randomState(); }
    if(fossil_) { return fossil_->runtime().randomState(); }
    if(stomped_) { return stomped_->randomState(); }
    return runtime_.randomState();
}
std::shared_ptr<Sexy::LegacyMTRand> TutorialSession::activeVisualRandom() const
{
    if(timeTrial_) { return timeTrial_->visualRandom(); }
    if(fossil_) { return fossil_->runtime().visualRandom(); }
    if(stomped_) { return stomped_->visualRandom(); }
    return runtime_.visualRandom();
}
bool TutorialSession::paused() const { return timeTrial_ ? timeTrial_->paused() : fossil_ ? fossil_->paused() : stomped_ ? stomped_->paused() : runtime_.paused(); }
void TutorialSession::setPaused(bool value)
{
    if(timeTrial_) { timeTrial_->setPaused(value); } else if (fossil_) { fossil_->setPaused(value); } else if (stomped_) { stomped_->setTutorialPaused(value); } else { runtime_.setPaused(value); }
}
void TutorialSession::aim(int x, int y)
{
    if (unsupported_ || completed_) { return; }
    if(timeTrial_) { timeTrial_->aim(x,y); } else if (fossil_) { fossil_->runtime().aim(x,y); } else if (stomped_) { stomped_->tutorialAim(x,y); } else { runtime_.aim(x,y); }
}
bool TutorialSession::click()
{
    if (unsupported_ || completed_) { return false; }
    if(timeTrial_) { return bool(timeTrial_->click().flightId); }
    if (fossil_) { return bool(fossil_->runtime().click().flightId); }
    if (stomped_) { return stomped_->tutorialClick(); }
    return bool(runtime_.click().flightId);
}
std::uint64_t TutorialSession::activeTicks() const { return timeTrial_ ? timeTrial_->ticks() : fossil_ ? fossil_->runtime().ticks() : stomped_ ? stomped_->tutorialTicks() : runtime_.ticks(); }
TutorialObservations TutorialSession::observe() const
{
    TutorialObservations observations;
    if(timeTrial_) {
        const auto& game=*timeTrial_;const auto& grid=game.field().grid;
        observations.gridY=grid.originY;observations.gridLastRow=grid.lastRow;observations.gridBottom=game.cachedBottom();
        observations.dangerTicks=int(game.dangerTicks());observations.game180=int(game.shots().acceptedClicks());
        observations.gameOver305=game.phase()==TimeTrialRuntime::Phase::GameOver ? 1 : 0;
        observations.gameOverAlpha=int(game.gameOverAlpha());return observations;
    }
    if(fossil_) {
        const auto& game=fossil_->runtime();const auto& grid=game.field().grid;
        observations.gridY=grid.originY;observations.gridLastRow=grid.lastRow;observations.gridBottom=game.cachedBottom();
        observations.dangerTicks=int(game.dangerTicks());observations.bonusMask=game.bonusMask();
        observations.game180=int(game.shots().acceptedClicks());
        observations.gameOver305=game.phase()==FossilRuntime::Phase::GameOver ? 1 : 0;
        observations.gameOverAlpha=int(game.gameOverAlpha());observations.museumOpen=fossil_->museum()!=nullptr;
        return observations;
    }
    if (stomped_) {
        const auto& grid = stomped_->grid(); const auto& pressure = stomped_->pressure();
        observations.gridY = grid.originY; observations.gridLastRow = grid.lastRow;
        observations.gridBottom = pressure.cachedBottom(); observations.dangerTicks = int(pressure.dangerTicks());
        observations.remaining920 = pressure.remaining(); observations.bonusMask = stomped_->bonuses().mask();
        observations.game180 = int(stomped_->acceptedTutorialClicks());
        observations.gameOver305 = pressure.phase() == StompedPressure::Phase::GameOver ? 1 : 0;
        observations.gameOverAlpha = int(pressure.gameOverAlpha());
        return observations;
    }
    const auto& grid = runtime_.field().grid;
    observations.gridY = grid.originY; observations.gridLastRow = grid.lastRow;
    observations.gridBottom = runtime_.cachedBottom();
    observations.grid1632 = (grid.cell(4,3)&255) != 0;
    observations.grid2028 = (grid.cell(5,2)&255) != 0;
    observations.game92Object12Object8 = runtime_.shots().loaded() && runtime_.shots().loaded()->bonus() != 0;
    observations.bonusMask = runtime_.bonusMask(); observations.dangerTicks = int(runtime_.dangerTicks());
    observations.game180 = int(runtime_.shots().acceptedClicks());
    observations.gameOver305 = runtime_.motion().phase() == EndlessMotion::Phase::GameOver ? 1 : 0;
    observations.gameOverAlpha = int(runtime_.motion().gameOverAlpha());
    observations.whirleyCount = int(runtime_.whirleys().size());
    if (!runtime_.whirleys().empty()) { observations.firstWhirleyY = runtime_.whirleys().front().y(); }
    return observations;
}
std::optional<TutorialFlow::Entry> TutorialSession::enter(int state, TutorialObservations& observations)
{
    if (state < 0 || state > 111) { return {}; }
    if(state==111) { completed_=true;step_.reset();observations=observe();return TutorialFlow::Entry{}; }
    if (state == 0) { step_.reset(); observations=observe(); return TutorialFlow::Entry{}; }
    if (state == 50) {
        runtime_.resetForTutorialSection();
        auto gates = runtime_.scriptGates(); gates.inputBlocked580=1; gates.aimOnly128=1; gates.countdown336=0;
        runtime_.setGates(gates); step_.reset(); observations=observe(); return TutorialFlow::Entry{};
    }
    if (state == 66) {
        if (!stompedFactory_) { return {}; }
        auto board = stompedFactory_(runtime_.randomState());
        if (!board || !board->isTutorial()) { throw std::runtime_error("Tutorial requires a real Stomped backend"); }
        board->clearTutorialDynamites();
        stompedGates_ = {}; stompedGates_.inputBlocked580=1; stompedGates_.aimOnly128=1;
        board->setTutorialGates(1,1,0);
        stomped_ = std::move(board); step_.reset(); observations=observe(); return TutorialFlow::Entry{};
    }
    if(state==79) {
        if(!fossilFactory_) { return {}; }
        auto game=fossilFactory_(stomped_ ? stomped_->randomState() : runtime_.randomState());
        if(!game || !game->runtime().isTutorial() || game->runtime().field().config.mode!=FossilMode::Strategic ||
            game->runtime().field().config.fossil!=1 || game->runtime().field().config.part!=1) {
            throw std::runtime_error("Tutorial requires a real first-fragment Strategic Fossil backend");
        }
        auto gates=game->runtime().scriptGates();gates.inputBlocked580=1;gates.aimOnly128=1;gates.countdown336=0;
        game->runtime().setGates(gates);game->runtime().editKroney().setDuration(100000.f);
        fossil_=std::move(game);step_.reset();observations=observe();return TutorialFlow::Entry{};
    }
    if(state==99) {
        if(!timeTrialFactory_) { return {}; }
        auto game=timeTrialFactory_(fossil_ ? fossil_->runtime().randomState() : stomped_ ? stomped_->randomState() : runtime_.randomState());
        if(!game || !game->isTutorial() || game->field().difficulty!=2) { throw std::runtime_error("Tutorial requires a real Normal Time Trial backend"); }
        auto gates=game->scriptGates();gates.inputBlocked580=1;gates.aimOnly128=1;gates.countdown336=0;game->setGates(gates);
        timeTrial_=std::move(game);step_.reset();observations=observe();return TutorialFlow::Entry{};
    }
    if(state>=100) {
        if(!timeTrial_) { return {}; }
        const auto blocked=std::uint8_t(state==103 ? 0 : 1);
        auto gates=timeTrial_->scriptGates();gates.inputBlocked580=blocked;gates.aimOnly128=blocked;gates.countdown336=0;timeTrial_->setGates(gates);
        step_=presentation(state);observations=observe();return TutorialFlow::Entry{step_->waitForGame};
    }
    if(state>=80) {
        if(!fossil_) { return {}; }
        auto gates=fossil_->runtime().scriptGates();gates.inputBlocked580=1;gates.aimOnly128=1;gates.countdown336=0;
        fossil_->runtime().setGates(gates);step_=presentation(state);
        if(state==98) {
            step_->waitForGame=fossil_->museum()!=nullptr;
            if(!step_->waitForGame) { step_->messageKey="AND_THATS_THE_FOSSIL_CHALLENGE"; }
        }
        observations=observe();return TutorialFlow::Entry{step_->waitForGame};
    }
    if (state >= 67) {
        if (!stomped_) { return {}; }
        const auto blocked = std::uint8_t(state == 72 || state == 74 ? 0 : 1);
        stompedGates_.inputBlocked580=blocked; stompedGates_.aimOnly128=blocked; stompedGates_.countdown336=0;
        stomped_->setTutorialGates(blocked,blocked,0);
        if (state == 72) { stomped_->setTutorialPressure(5,5); }
        step_ = presentation(state); observations=observe(); return TutorialFlow::Entry{step_->waitForGame};
    }
    if ((state == 58 || state == 62) && runtime_.whirleys().empty()) { return {}; }
    auto gates = runtime_.scriptGates();
    if (state == 11 || state == 23 || state == 36 || state == 38) {
        runtime_.editMotion().setReady(true); runtime_.editMotion().setEntryTarget(-35);
    }
    if (state == 12) { gates.inputBlocked580=0; gates.aimOnly128=1; runtime_.clearScriptedGrid(); }
    else if (state == 13 || state == 16 || state == 21 || state == 27 || state == 28 || state == 39 || (state >= 43 && state <= 49)) { gates.inputBlocked580=0; gates.aimOnly128=0; }
    else if (state >= 14 && state <= 49) { gates.inputBlocked580=1; gates.aimOnly128=1; }
    if (state == 44 || (state >= 46 && state <= 49)) { gates.countdown336=1; }
    if ((state >= 51 && state <= 53) || state == 55) { gates.inputBlocked580=1; gates.aimOnly128=1; gates.countdown336=0; }
    if (state == 54 || state == 62) { gates.inputBlocked580=0; gates.aimOnly128=0; gates.countdown336=0; }
    if ((state >= 58 && state <= 61) || (state >= 63 && state <= 65)) { gates.countdown336=1; }
    runtime_.setGates(gates);
    if (const auto recipe = tutorialStaticScene(unsigned(state))) {
        runtime_.clearScriptedGrid();
        for (const auto& cell : recipe->cells) { runtime_.placeScriptedEgg(cell.position,cell.type); }
        auto& grid = runtime_.editField().grid;
        grid.originY = float(-((double(grid.lastRow)+1.0)*33.0+16.0));
        if (recipe->loadedType) { runtime_.beginScriptedCharge(*recipe->loadedType); }
        if (recipe->hatch) { runtime_.setScriptedHatch(recipe->hatch->position,recipe->hatch->lifetime); }
    }
    if ((state >= 27 && state <= 30) || (state >= 32 && state <= 37)) { runtime_.editField().grid.setEggTypeLimit(2); }
    if (state == 28 || state == 31 || state == 41) {
        if (state == 31) { runtime_.editField().grid.setEggTypeLimit(3); }
        if (state == 41) { runtime_.editField().grid.setEggTypeLimit(9); }
        runtime_.clearScriptedGrid();
        for (int row = 0; row <= (state == 28 ? 2 : 9); ++row) { runtime_.generateScriptedRow(row); }
        auto& grid = runtime_.editField().grid;
        grid.originY = float(-((double(grid.lastRow)+1.0)*33.0+16.0));
        if (state == 31) {
            // Generation consumes all native attachment RNG before 0x416500
            // removes those objects. These bonus writes do not call SetCell.
            runtime_.editField().dynamites = GridDynamites{};
            runtime_.setScriptedBonus({3,7},1); runtime_.setScriptedBonus({1,5},2);
            runtime_.setScriptedBonus({7,6},5); runtime_.setScriptedBonus({5,4},6);
            runtime_.setScriptedBonus({3,4},7); runtime_.setScriptedBonus({6,2},9);
        }
        if (state == 41) { grid.setEggTypeLimit(4); }
    }
    if (state == 38) { runtime_.beginScriptedCharge(2,1); }
    if (state == 57) { runtime_.editKroney().setDuration(10.f); }
    if (state == 62) { runtime_.stopFirstTutorialWhirley(); }
    step_ = presentation(state);
    if (state == 58) {
        const auto& bird = runtime_.whirleys().front();
        step_->x=int(bird.x()); step_->y=int(double(bird.y())-110.0);
        step_->target=TutorialPoint{int(double(bird.x())+150.0),int(bird.y())};
    }
    observations = observe();
    return TutorialFlow::Entry{step_->waitForGame};
}
void TutorialSession::update()
{
    if (paused() || unsupported_ || completed_) { return; }
    // Root-widget order: game Update precedes Tutor Update.
    if(timeTrial_) { timeTrial_->update(); } else if (fossil_) { fossil_->update(); } else if (stomped_) { stomped_->update(); } else { runtime_.update(); }
    auto observations = observe();
    const auto action = flow_.update(observations,[this](int state, TutorialObservations& sample) { return enter(state,sample); });
    if (action.clearGrid) { runtime_.clearScriptedGrid(); }
    if (action.gridY) { runtime_.editField().grid.originY = *action.gridY; }
    if (action.game616Field28) { runtime_.editField().descent.setRate(*action.game616Field28); }
    if (action.kroneyDuration) { runtime_.editKroney().setDuration(*action.kroneyDuration); }
    if (action.clearGame336) {
        if(timeTrial_) { auto gates=timeTrial_->scriptGates();gates.countdown336=0;timeTrial_->setGates(gates); }
        else if(fossil_) { auto gates=fossil_->runtime().scriptGates();gates.countdown336=0;fossil_->runtime().setGates(gates); }
        else if (stomped_) { stompedGates_.countdown336=0; stomped_->setTutorialGates(stompedGates_.inputBlocked580,stompedGates_.aimOnly128,0); }
        else { auto gates = runtime_.scriptGates(); gates.countdown336=0; runtime_.setGates(gates); }
    }
    if (flow_.state() != flow_.enteredState()) { step_.reset(); }
    if (action.entryRequested) { unsupported_ = *action.entryRequested; }
}
bool TutorialSession::button(int id)
{
    if (paused() || unsupported_ || completed_ || !step_) { return false; }
    if (id == 100) { if (step_->waitForGame) { return false; } }
    else if (id < 1000 || id > 1003 || !step_->modeLinks) { return false; }
    if (!flow_.button(id)) { return false; }
    if (flow_.takeClearGame336()) { auto gates = runtime_.scriptGates(); gates.countdown336=0; runtime_.setGates(gates); }
    step_.reset();
    return true;
}
