#include "stomped_progress.h"

#include <iostream>
#include <stdexcept>

namespace {
void expect(bool condition, const char* message)
{
    if (!condition) { throw std::runtime_error(message); }
}
StompedLevels levels()
{
    StompedLevels result;
    result.header.difficultyEntries = {0,1,2};
    result.header.difficultyMask = 7;
    result.rounds.resize(3);
    return result;
}
void testCounting()
{
    StompedGrid grid;
    grid.originY = 25;
    grid.lastRow = 20;
    grid.cells[0] = 1;
    grid.cells[20] = 18;
    // Nonzero special type at the bottom prevents trimming; ordinary top row is outside the scan.
    expect(StompedProgress::countOrdinaryEggs(grid,306) == 0 && grid.lastRow == 20,
        "Original bottom-row scan or special type filtering changed");
    grid.cells[20] = 0;
    expect(StompedProgress::countOrdinaryEggs(grid,306) == 1 && grid.lastRow == 0,
        "Zero-count retry did not trim and discover the upper ordinary egg");
    grid.lastRow = 0;
    grid.cells.fill(0);
    grid.cells[0] = 0x1201;
    grid.cells[100] = 17;
    grid.cells[200] = 18;
    grid.cells[300] = 19;
    grid.cells[1000] = 2;
    expect(StompedProgress::countOrdinaryEggs(grid,306) == 2,"Count ignored type bits or board width");
    expect(StompedProgress::countOrdinaryEggs(grid,490) == 3,"Wide board did not count its additional columns");
    grid.cells.fill(0);
    expect(StompedProgress::countOrdinaryEggs(grid,306) == 0 && grid.lastRow == 0,"Empty grid lastRow differs");
}
void finish(StompedProgress& state)
{
    StompedGrid grid;
    grid.originY = 25;
    state.fired();
    expect(state.beginClear(grid,306),"Empty fired round did not enter clearing");
    for (unsigned tick = 1; tick <= 450; ++tick) {
        const bool ready = state.updateClear(grid);
        expect(ready == (tick == 450),"Round transition clock differs from 0x411630");
        if (tick == 50) { expect(state.fade() == 250 && state.settlementTicks() == 0,"Fade gate opened too early"); }
        if (tick == 51) { expect(state.fade() == 255 && state.settlementTicks() == 1,"Settlement gate opened at the wrong tick"); }
    }
    const float y = grid.originY;
    expect(state.updateClear(grid) && grid.originY == y,"Ready transition continued changing the grid");
}
void testClockAndWrap()
{
    const auto source = levels();
    StompedProgress state(source,2);
    StompedGrid grid;
    grid.originY = 25;
    expect(!state.beginClear(grid,306),"Round won before any shot was fired");
    state.fired();
    grid.cells[0] = 17;
    expect(!state.beginClear(grid,306),"Round won with an ordinary egg remaining");
    expect(state.index() == 1 && state.roundNumber() == 1 && state.interval(10) == 10,
        "Difficulty entry or initial round number differs");
    finish(state);
    expect(state.nextIndex() == 2,"Next record differs");
    state.advance();
    expect(state.index() == 2 && state.roundNumber() == 2 && !state.clearing(),"Advance did not reset the round state");
    expect(!state.beginClear(grid,306),"Advance retained the fired flag");
    finish(state);
    expect(state.nextIndex() == 1,"End of EGG did not wrap to the selected difficulty's entry");
    state.advance();
    expect(state.index() == 1 && state.roundNumber() == 3 && state.cycles() == 1 && state.interval(10) == 8,
        "Wrap did not increment the cycle or shorten its interval");
    for (unsigned i = 0; i < 10; ++i) { finish(state); state.advance(); }
    expect(state.interval(10) == 3 && state.interval(-10) == 3,"Interval is not clamped to at least three");

    // Low cached bottom freezes vertical motion; settlement still depends strictly on Y < -20.
    StompedProgress unusual(source,1);
    grid = {};
    grid.originY = -20;
    unusual.fired();
    expect(unusual.beginClear(grid,306),"Negative-origin empty round did not enter clearing");
    for (unsigned i = 0; i < 500; ++i) { expect(!unusual.updateClear(grid),"Settlement ignored its strict Y gate"); }
    expect(grid.originY == -20 && unusual.settlementTicks() == 0,"Cached-bottom gate changed");
}
} // namespace
int main()
{
    try { testCounting(); testClockAndWrap(); }
    catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
    std::cout << "Stomped completion count, transition clock, wrap and interval checks passed\n";
}
