#include "stomped_pressure.h"

#include <iostream>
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
} // namespace
int main()
{
    try { testCompletedShotsAndMeter(); testWarningRescueAndLoss(); }
    catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
    std::cout << "Stomped pressure, meter, descent, rescue and loss checks passed\n";
}
