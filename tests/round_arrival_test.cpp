#include "round_arrival.h"

#include <iostream>
#include <stdexcept>

namespace {
void expect(bool value, const char* message) { if (!value) { throw std::runtime_error(message); } }
void testGeometryAndHold()
{
    StompedGrid source; source.originY = 25; source.lastRow = 3; source.cells[0] = 5;
    auto grid = source;
    RoundArrival arrival(306,0);
    arrival.begin(312,-3,grid);
    expect(grid.originY == -148 && arrival.active() && arrival.clearedAlpha() == 255,"Arrival did not hide the full grid above the field");
    expect(arrival.inputBlocked(),"Geometry transition did not initially block firing");
    expect(arrival.gameTimeActive() && arrival.firstTransitionTick(),"Next-round entry lost its single initially armed time tick");
    for (unsigned tick = 1; tick <= 95; ++tick) {
        const bool reload = arrival.update(grid,source);
        expect(!arrival.firstTransitionTick() && arrival.gameTimeActive() == (tick >= 95),"Entry time gate did not suspend after its first tick and resume after hold");
        expect(reload == (tick == 55),"Body reload did not wait for geometry plus the 49-tick tail");
        expect(arrival.inputBlocked() == (tick < 55),"Input gate followed the title clock instead of geometry readiness");
        expect(arrival.grinding() == (tick <= 6),"Grind did not include the last moving frame or continued through settling");
        if (tick == 3) { expect(arrival.width() == 309 && arrival.offset() == -3,"Geometry did not move one pixel per axis"); }
        if (tick == 6) { expect(arrival.width() == 312 && arrival.offset() == -3,"Geometry overshot its target"); }
        if (tick == 50) { expect(arrival.clearedAlpha() == 5,"Old Cleared fade differs"); }
        if (tick == 85) { expect(arrival.titleAlpha() == 255 && arrival.active(),"Title fade skipped the ten-tick hold"); }
        expect(arrival.active() == (tick < 95),"Title phase ended at the wrong fade/hold boundary");
    }
    expect(grid.cells == source.cells && grid.originY == -148,"Reload modified source cells or descended without the pressure model");
    for (unsigned i = 0; i < 499; ++i) { arrival.updatePlaying(false); }
    expect(arrival.titleAlpha() == 255,"Idle title fade started before 500 playing ticks");
    arrival.updatePlaying(false);
    expect(arrival.titleAlpha() == 254,"Idle title fade did not start at tick 500");
    arrival.updatePlaying(true);
    expect(arrival.titleAlpha() == 252,"Fired title fade did not use two opacity units");
    arrival.beginClear();
    expect(arrival.titleAlpha() == 0,"Winning branch retained the previous round title");
}
void testEqualGeometryAndSwap()
{
    StompedGrid grid; grid.originY = 25; grid.lastRow = 10;
    const auto source = grid;
    RoundArrival arrival(306,0);
    arrival.begin(306,0,grid);
    expect(grid.originY == -379 && arrival.update(grid,source),"Unchanged geometry should reload on the first update");
    expect(!arrival.inputBlocked() && arrival.active(),"Equal geometry retained the title's input block");
    expect(!arrival.update(grid,source),"Body reloaded more than once");
    ChargeSwap swap; swap.begin();
    for (unsigned tick = 1; tick <= 112; ++tick) {
        expect(swap.update() == (tick == 56),"Charge replacement did not happen only on tick 56");
        expect(swap.active() == (tick < 112),"Charge input block did not last the full down/up cycle");
        const int expected = tick <= 56 ? int(tick) : 112-int(tick);
        expect(swap.offset() == expected,"Charge vertical displacement differs");
    }
    expect(!swap.update() && swap.offset() == 0,"Settled charge kept changing");
}
void testInitialArrival()
{
    StompedGrid source; source.originY = 25; source.lastRow = 10; source.cells[0] = 2;
    auto grid = source;
    RoundArrival arrival(304,22);
    arrival.beginInitial(grid);
    expect(!arrival.gameTimeActive() && !arrival.firstTransitionTick(),"Initial entry inherited the next-round time tick");
    expect(grid.originY == -379 && arrival.active() && !arrival.clearedAlpha() && !arrival.titleAlpha(),
        "Initial entry did not hide the grid or showed a previous Cleared/title");
    for (unsigned tick = 1; tick <= 95; ++tick) {
        expect(arrival.update(grid,source) == (tick == 1),"Initial entry did not reload exactly once on its first update");
        expect(arrival.width() == 304 && arrival.offset() == 22,"First entry animated the constructor geometry");
        expect(!arrival.clearedAlpha(),"First entry faded a nonexistent Cleared overlay");
        expect(!arrival.inputBlocked(),"First entry blocked input after its first geometry/reload tick");
        expect(arrival.active() == (tick < 95),"First title phase did not retain its fade and hold");
    }
    expect(arrival.titleAlpha() == 255 && grid.cells == source.cells && source.originY == 25,
        "Initial title or preserved source grid differs");
}
}
int main()
{
    try { testGeometryAndHold(); testEqualGeometryAndSwap(); testInitialArrival(); }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
    std::cout << "Round arrival geometry, reload, fade/hold, title and charge swap checks passed\n";
}
