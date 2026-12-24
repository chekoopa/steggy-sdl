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
    for (unsigned tick = 1; tick <= 95; ++tick) {
        const bool reload = arrival.update(grid,source);
        expect(reload == (tick == 55),"Body reload did not wait for geometry plus the 49-tick tail");
        if (tick == 3) { expect(arrival.width() == 309 && arrival.offset() == -3,"Geometry did not move one pixel per axis"); }
        if (tick == 6) { expect(arrival.width() == 312 && arrival.offset() == -3,"Geometry overshot its target"); }
        if (tick == 50) { expect(arrival.clearedAlpha() == 5,"Old Cleared fade differs"); }
        if (tick == 85) { expect(arrival.titleAlpha() == 255 && arrival.active(),"Title fade skipped the ten-tick hold"); }
        expect(arrival.active() == (tick < 95),"Entry input block ended at the wrong fade/hold boundary");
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
}
int main()
{
    try { testGeometryAndHold(); testEqualGeometryAndSwap(); }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
    std::cout << "Round arrival geometry, reload, fade/hold, title and charge swap checks passed\n";
}
