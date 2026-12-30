#include "stomped_pressure.h"

#include <iostream>
#include <cmath>
#include <stdexcept>

namespace {
void expect(bool condition, const char* message)
{
    if (!condition) { throw std::runtime_error(message); }
}
StompedGrid grid()
{
    StompedGrid result;
    result.originY = 25;
    result.lastRow = 0;
    result.cells[400] = 1;
    return result;
}
void testCompletedShotsAndMeter()
{
    auto board = grid();
    StompedPressure state(3,board);
    state.completedShot(board);
    expect(state.remaining() == 2 && state.meter() == 0,"First attachment did not decrement remaining shots");
    for (unsigned i = 0; i < 66; ++i) { state.updateMeter(); }
    expect(state.meter() == 66,"Meter did not ease by one toward its first target");
    state.completedShot(board);
    expect(state.remaining() == 1,"Second attachment did not decrement remaining shots");
    for (unsigned i = 0; i < 66; ++i) { state.updateMeter(); }
    expect(state.meter() == 132,"Last-shot meter target differs");
    state.completedShot(board);
    expect(state.remaining() == 3 && state.meter() == 132,"Interval did not reset or meter jumped immediately");
    for (unsigned i = 0; i < 17; ++i) { state.beginTick(board,306); state.finishTick(board); }
    expect(board.originY == 59,"A target 33 pixels below must overshoot to 34 using two-pixel steps");
    for (unsigned i = 0; i < 150; ++i) { state.beginTick(board,306); state.finishTick(board); }
    expect(board.originY == 59 && state.meter() == 0,"Settled pressure continued moving without more completed shots");
    state.clearRound();
    expect(state.remaining() == 100,"Winning branch did not suppress the last-shot indicator");
    state.reset(5,board);
    expect(state.remaining() == 5 && state.meter() == 0 && !state.lost(),"Next round retained old pressure state");
}
void testWarningRescueAndLoss()
{
    auto board = grid();
    board.lastRow = 10;
    board.cells[410] = 0x1203;
    board.originY = 38; // 10*33-16+38 == 352: equality is safe.
    StompedPressure state(3,board);
    state.beginTick(board,306);
    expect(state.dangerTicks() == 0,"Equality at the loss boundary triggered a warning");
    board.originY = 39;
    for (unsigned i = 0; i < 325; ++i) {
        state.beginTick(board,306);
        expect(!state.lost(),"Loss occurred before strict dangerTicks >325");
        state.finishTick(board);
        if (i == 0) { expect(state.flash(),"First unsafe tick did not enable the warning flash"); }
        if (i == 25) { expect(!state.flash(),"Warning flash period differs from 26 ticks"); }
    }
    state.beginTick(board,306);
    expect(state.phase() == StompedPressure::Phase::Crushing && state.dangerTicks() == 326 && board.originY == 39,
        "326th unsafe tick did not set the sticky loss flag before movement");
    state.finishTick(board);
    expect(board.originY == 71 && board.cell(4,10) == 0x1203,"Loss did not move by 32 or destroyed cells too early");
    state.beginTick(board,306);
    expect(board.cell(4,10) == 0x1200 && board.cell(4,0) == 1,"Destructive mode did not clear lower types while preserving upper cells and bonus bits");
    state.finishTick(board);
    for (unsigned i = 0; i < 20 && state.phase() != StompedPressure::Phase::GameOver; ++i) {
        state.beginTick(board,306); state.finishTick(board);
    }
    expect(state.phase() == StompedPressure::Phase::GameOver && board.originY == 496 && state.gameOverAlpha() == 0,
        "Loss animation did not clamp at 496 before the GameOver fade");
    for (unsigned i = 0; i < 128; ++i) { state.beginTick(board,306); state.finishTick(board); }
    expect(state.gameOverAlpha() == 255,"GameOver fade did not saturate at 255");
    const auto danger = state.dangerTicks(); board.cells[400] = 0x303;
    state.beginTick(board,306);
    expect(board.cell(4,0) == 0x200 && state.dangerTicks() == danger+1,
        "Game Over stopped destroying late eggs or froze the serialized danger clock");

    board = grid(); board.lastRow = 10; board.originY = 39;
    StompedPressure rescued(3,board);
    for (unsigned i = 0; i < 3; ++i) { rescued.completedShot(board); }
    for (unsigned i = 0; i < 100; ++i) { rescued.beginTick(board,306); rescued.finishTick(board); }
    expect(board.originY == 39 && rescued.dangerTicks() == 100,"Warning did not freeze pending descent");
    board.lastRow = 9;
    rescued.beginTick(board,306); rescued.finishTick(board);
    expect(rescued.dangerTicks() == 0 && !rescued.lost() && board.originY == 41,
        "Rescue did not reset the warning and resume the pending descent");
}
void testCrushCallback()
{
    auto board = grid(); board.originY = 39; board.lastRow = 10;
    board.cells[409] = 0x101; board.cells[509] = 0x602; board.cells[410] = 0x1203;
    board.cells[610] = 50; board.cells[710] = 51; board.cells[1010] = 2; // Outside width=306.
    StompedPressure state(3,board);
    unsigned calls = 0;
    const auto removed = [&](EggCellPosition p,std::uint32_t word) {
        expect(board.cell(p.column,p.row) == word,"Crush callback ran after clearing source flags");
        const EggCellPosition positions[] = {{4,9},{5,9},{4,10}};
        expect(calls < 3 && p.column == positions[calls].column && p.row == positions[calls].row,
            "Crush callbacks did not preserve row-major order or the visible column bound");
        ++calls;
    };
    for (unsigned i = 0; i < 326; ++i) { state.beginTick(board,306,0,removed); }
    expect(calls == 0 && state.phase() == StompedPressure::Phase::Crushing,"Crushing emitted effects on the loss-flag tick");
    state.finishTick(board);
    state.beginTick(board,306,0,removed);
    expect(calls == 3 && board.cell(4,9) == 0 && board.cell(5,9) == 0x600 && board.cell(4,10) == 0x1200 &&
        board.cell(6,10) == 50 && board.cell(7,10) == 51 && board.cell(10,10) == 2,
        "Crushing removed special/outside cells or failed to preserve bonus bits");
    state.beginTick(board,306,0,removed);
    expect(calls == 3,"Cleared eggs emitted destruction effects twice");
}
void testRaiseAndDanger()
{
    auto board = grid();
    StompedPressure state(3,board);
    state.beginTick(board,306,16);
    state.applyRaise(board,16); state.finishTick(board);
    expect(std::abs(board.originY-24.9f) < 0.00001f,"Raise above zero did not move by 0.1");
    board.originY = 0;
    state.beginTick(board,306,16); state.applyRaise(board,16);
    expect(board.originY == -0.1f,"Raise at zero did not retain the 0.1 step");
    board.originY = -27;
    state.beginTick(board,306,16); state.applyRaise(board,16);
    expect(board.originY == -27,"Cached bottom equal to -43 must stop raising");
    board.originY = -26.5f;
    state.beginTick(board,306,16); state.applyRaise(board,16);
    expect(std::abs(board.originY+26.55f) < 0.00001f,"Bottom truncation or negative-Y raise differs");

    // A projectile can change lastRow after beginTick: this tick still uses the old bottom.
    board.originY = -100; board.lastRow = 10;
    state.beginTick(board,306,16);
    board.lastRow = 0;
    state.applyRaise(board,16);
    expect(board.originY == -100.05f,"Raise recomputed the bottom after a projectile changed the grid");
    state.beginTick(board,306,16); state.applyRaise(board,16);
    expect(board.originY == -100.05f,"Raise ignored the new cached bottom on the next tick");

    board = grid(); board.lastRow = 12; board.originY = 39;
    StompedPressure protectedState(3,board);
    for (unsigned i = 0; i < 400; ++i) {
        protectedState.beginTick(board,306,16);
        protectedState.applyRaise(board,16); protectedState.finishTick(board);
    }
    expect(!protectedState.lost() && protectedState.dangerTicks() == 400,
        "Raise did not suppress loss while preserving accumulated danger");
    protectedState.beginTick(board,306);
    expect(protectedState.lost(),"Expired raise did not expose an already unsafe grid to loss");
    protectedState.applyRaise(board,16);
    expect(protectedState.lost(),"A late raise cleared the sticky loss flag");

    board = grid(); board.lastRow = 10; board.originY = 39;
    StompedPressure rescued(3,board);
    for (unsigned i = 0; i < 100; ++i) {
        rescued.beginTick(board,306,16); rescued.applyRaise(board,16); rescued.finishTick(board);
    }
    expect(!rescued.lost() && rescued.dangerTicks() == 0 && board.originY < 35,
        "Raise did not move a warned grid back across the safe boundary");

    board = grid();
    StompedPressure descending(3,board);
    for (unsigned i = 0; i < 3; ++i) { descending.completedShot(board); }
    descending.beginTick(board,306,16); descending.applyRaise(board,16); descending.finishTick(board);
    expect(std::abs(board.originY-26.9f) < 0.00001f && descending.remaining() == 3,
        "Raise incorrectly cancelled pending descent or changed the shot countdown");
}
void testArrivalPressure()
{
    auto board = grid(); board.lastRow = 10; board.originY = 39;
    StompedPressure state(3,board); state.descendTo(100);
    for (unsigned i = 0; i < 326; ++i) { state.beginArrivalTick(board,306); }
    expect(state.dangerTicks() == 326 && !state.lost(),"Arrival evaluated the playing branch's loss condition");
    state.finishArrivalTick(board);
    expect(board.originY == 41,"Entry danger suppressed its unconditional two-pixel descent");
    state.beginTick(board,306);
    expect(state.lost(),"Ordinary play did not evaluate danger accumulated during entry");

    board = grid(); board.originY = -300;
    StompedPressure early(3,board); early.descendTo(25);
    for (unsigned i = 0; i < 3; ++i) { early.completedShot(board); }
    for (unsigned i = 0; i < 18; ++i) { early.beginArrivalTick(board,306); early.finishArrivalTick(board); }
    expect(board.originY == -266 && early.remaining() == 3,
        "Early completed shots did not replace the entry descent target with currentY+33");

    // A late projectile during Cleared can produce a negative meter target.
    // Neither the header read nor the grid reload resets that easing state.
    early.clearRound(); early.completedShot(board); early.updateMeter();
    expect(early.remaining() == 99 && early.meter() == -1,"Late Cleared hit did not update pressure");
    early.loadEntry(5,board,false); early.updateMeter();
    expect(early.remaining() == 99 && early.meter() == -2,"Round header reset the previous shot counter/meter");
    early.loadEntry(5,board,true); early.updateMeter();
    expect(early.remaining() == 5 && early.meter() == -3,"Body reload did not reset shots or discarded meter easing");
}
void testVerticalImpulse()
{
    auto board = grid(); StompedPressure state(3,board);
    state.descendTo(58); state.setImpulse(4);
    state.beginTick(board,306); state.finishTick(board);
    expect(board.originY == 21,"Impulse did not take priority over the pending descent");
    state.beginTick(board,306); state.finishTick(board);
    expect(std::abs(board.originY-17.2f) < 0.00001f,"Impulse damping is not the native float 0.95");
    for (unsigned tick = 2; tick < 28; ++tick) { state.beginTick(board,306); state.finishTick(board); }
    const auto bottom = board.originY;
    state.beginTick(board,306); state.finishTick(board);
    expect(board.originY == bottom+2,"Expired impulse did not resume the saved descent");

    board = grid(); board.lastRow = 10; board.originY = 39;
    state.reset(3,board); state.setImpulse(4);
    for (unsigned tick = 0; tick < 20; ++tick) { state.beginTick(board,306); state.finishTick(board); }
    expect(board.originY == 39,"Danger failed to freeze the vertical impulse");
    board.lastRow = 9; state.beginTick(board,306); state.finishTick(board);
    expect(board.originY == 35,"Danger consumed the suspended impulse's speed");

    board = grid(); state.reset(3,board); state.setImpulse(-2); state.descendTo(60);
    state.beginTick(board,306); state.finishTick(board);
    expect(board.originY == 27,"Signed imported impulse did not move once before its cutoff");
    state.beginTick(board,306); state.finishTick(board);
    expect(board.originY == 29,"Negative impulse did not expire after one update");
    state.setImpulse(.5f); state.beginTick(board,306); state.finishTick(board);
    expect(board.originY == 28.5f,"Sub-unit impulse was discarded before moving the grid");

    state.setImpulse(4); state.loadEntry(5,board,false);
    state.beginArrivalTick(board,306); state.finishArrivalTick(board);
    expect(board.originY == 28.5f,"Arrival advanced a suspended impulse");
    state.loadEntry(5,board,true); state.beginTick(board,306); state.finishTick(board);
    expect(board.originY == 24.5f,"EGG header/body reload discarded a pending impulse");
}
void testTutorialCounterOverride()
{
    auto board = grid(); StompedPressure state(3,board);
    state.completedShot(board);
    for (unsigned tick = 0; tick < 7; ++tick) { state.updateMeter(); }
    state.descendTo(90); state.setImpulse(4);
    const auto meter = state.meter(), bottom = state.cachedBottom();
    state.setTutorialCounters(5,5);
    expect(state.remaining() == 5 && state.meter() == meter && state.cachedBottom() == bottom && !state.lost(),
        "Tutorial counter override reset unrelated meter, bottom or loss state");
    state.beginTick(board,306); state.finishTick(board);
    expect(board.originY == 21 && state.meter() == meter+1,"Tutorial counter override lost pending impulse or meter target");
    for (unsigned tick = 0; tick < 180; ++tick) { state.beginTick(board,306); state.finishTick(board); }
    expect(board.originY >= 90 && board.originY < 92,"Tutorial counter override lost the pending descent target");
    for (int expected : {4,3,2,1,5}) { state.completedShot(board); expect(state.remaining() == expected,"Tutorial interval did not wrap at five completed shots"); }
    board = grid(); board.lastRow = 10; board.originY = 39;
    StompedPressure warning(3,board);
    for (unsigned tick = 0; tick < 30; ++tick) { warning.beginTick(board,306); }
    const auto flash = warning.flash(); warning.setTutorialCounters(5,5);
    expect(warning.dangerTicks() == 30 && warning.flash() == flash && warning.cachedBottom() == 353,
        "Tutorial counter override reset sampled danger or flash");
}
} // namespace
int main()
{
    try { testCompletedShotsAndMeter(); testWarningRescueAndLoss(); testCrushCallback(); testRaiseAndDanger(); testArrivalPressure(); testVerticalImpulse(); testTutorialCounterOverride(); }
    catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
    std::cout << "Stomped pressure, meter, descent, rescue and loss checks passed\n";
}
