#include "egg_flight.h"

#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
void expect(bool condition, const char* message)
{
    if (!condition) { throw std::runtime_error(message); }
}
StompedGrid emptyGrid()
{
    StompedGrid grid;
    grid.originY = 25;
    grid.lastRow = -1;
    return grid;
}
void finish(EggFlight& egg, StompedGrid& grid)
{
    for (unsigned i = 0; i < 4097 && egg.state() == EggFlight::State::Flying; ++i) { egg.update(grid,306); }
    expect(egg.state() == EggFlight::State::Attached || egg.state() == EggFlight::State::Detonated,
        "Shot did not reach an impact within the bounded simulation");
}
void testAimAndSpeed()
{
    expect(EggFlight::aimAngle(250,250,0) == 0,"Vertical aim differs");
    expect(EggFlight::aimAngle(250,350,332) == 45,"Right aim differs");
    expect(EggFlight::aimAngle(250,150,332) == 314,"Left aim truncation differs");
    expect(EggFlight::aimAngle(250,350,480) == EggFlight::aimAngle(250,350,422),"Aim Y is not clamped");
    auto grid = emptyGrid();
    auto egg = EggFlight::launch(250,0,3);
    expect(egg.x() == 250 && egg.y() == 457,"Loaded position differs");
    egg.update(grid,306);
    expect(egg.x() == 250 && egg.y() == 447,"A 10 ms update must advance ten substeps");
    auto caught = EggFlight::launch(250,0,2);
    caught.placeLoaded(269,491.5f);
    caught.update(grid,306);
    expect(caught.x() == 269 && caught.y() == 481.5f,
        "A shot fired before the next aim update lost the carrier's catch position");
    auto diagonal = EggFlight::launch(250,45,2);
    const float x = diagonal.x(), y = diagonal.y();
    diagonal.update(grid,306);
    expect(std::abs(diagonal.x()-x-std::sqrt(50.f)) < 0.001f &&
        std::abs(diagonal.y()-y+std::sqrt(50.f)) < 0.001f,"Diagonal speed differs");
}
void testCeilingAndGrid()
{
    auto grid = emptyGrid();
    grid.cells[400] = 0x10001f00; // Empty low byte with stale serialized bonus/state bits.
    auto egg = EggFlight::launch(250,0,3);
    for (unsigned i = 0; i < 41; ++i) { egg.update(grid,306); }
    expect(egg.state() == EggFlight::State::Flying && egg.y() == 47,"Ceiling contact occurred too early");
    egg.update(grid,306);
    expect(egg.state() == EggFlight::State::Attached && egg.y() == 40,"First probe must hit at center Y=40");
    expect(egg.landing().column == 4 && egg.landing().row == 0 && grid.cell(4,0) == 0x10000003 && grid.lastRow == 0,
        "Ceiling insertion mapped to the wrong cell");
    expect(grid.eggTypeLimit() == 3,"Insertion did not raise the grid's random type limit");
    egg.update(grid,306);
    expect(egg.y() == 40,"Attached egg kept moving");

    grid = emptyGrid();
    grid.cells[400] = 2;
    grid.lastRow = 0;
    grid.setEggTypeLimit(20);
    egg = EggFlight::launch(250,0,1);
    finish(egg,grid);
    expect(egg.landing().column == 4 && egg.landing().row == 1 && grid.cell(4,0) == 2 && grid.cell(4,1) == 1,
        "Cell collision did not insert into the staggered next row");
    expect(grid.eggTypeLimit() == 20,"Insertion reduced the grid's random type limit");
    // Both existing and inserted eggs remain: match callbacks are deliberately outside this module.

    grid = emptyGrid();
    grid.originY = 450; // Start inside an occupied target to exercise the rewind path.
    grid.cells[400] = 2;
    grid.lastRow = 0;
    egg = EggFlight::launch(250,0,1);
    egg.update(grid,306);
    expect(egg.state() == EggFlight::State::Attached && egg.y() == 471 && grid.cell(4,0) == 2 && grid.cell(4,1) == 1,
        "Occupied target did not rewind in a group of 15 substeps");
}
void testWallsAndGuards()
{
    for (const int angle : {60,300}) {
        auto grid = emptyGrid();
        auto egg = EggFlight::launch(250,angle,4);
        const bool rightward = egg.velocityX() > 0;
        bool bounced = false;
        for (unsigned i = 0; i < 50 && egg.state() == EggFlight::State::Flying; ++i) {
            egg.update(grid,306);
            if ((egg.velocityX() > 0) != rightward) { bounced = true; break; }
        }
        expect(bounced,"Shot did not reflect from the side wall");
        finish(egg,grid);
        expect(grid.cell(egg.landing().column,egg.landing().row) == 4,"Reflected shot lost its type");
    }
    auto grid = emptyGrid();
    const auto cells = grid.cells;
    auto egg = EggFlight::launch(250,0,2);
    egg.update(grid,10);
    expect(egg.state() == EggFlight::State::Stopped && grid.cells == cells,"Unsupported width changed the grid");
    grid.originY = -1000;
    egg = EggFlight::launch(250,0,2);
    finish(egg,grid);
    expect(egg.landing().row == 0,"Negative grid origin mapped incorrectly");
}
void testDynamicCollision()
{
    auto grid = emptyGrid(); const auto cells = grid.cells;
    int live = 0, preview = 0;
    const auto collision = [&](int, int, bool predicted) { if (predicted) { ++preview; } else { ++live; } return 8; };
    auto egg = EggFlight::launch(250,0,2,7);
    const auto landing = egg.predictLanding(grid,306,collision);
    const auto trace = egg.traceAim(grid,306,250,-1000,collision);
    expect(landing && trace.landing && preview > 0 && live == 0 && grid.cells == cells && egg.y() == 457,"Preview hit Whirley, stopped trajectory or changed live grid");
    egg.update(grid,306,collision);
    expect(egg.state() == EggFlight::State::Intercepted && egg.y() == 447 && live == 80 && grid.cells == cells,"Kind8 did not finish ten substeps or placed an egg");
    auto bomb = EggFlight::launch(250,0,0);
    bomb.update(grid,306,collision);
    expect(bomb.state() == EggFlight::State::Flying && bomb.y() == 447,"Whirley collision destroyed a bomb");
    grid.originY = 435;
    egg = EggFlight::launch(250,0,2);
    egg.update(grid,306,collision);
    expect(egg.state() == EggFlight::State::Attached,"Kind8 overrode ceiling collision priority");
}
void testBombImpactAndPrediction()
{
    for (const int angle : {0,60,300}) {
        auto grid = emptyGrid();
        grid.cells[400] = 18;
        grid.lastRow = 0;
        grid.setEggTypeLimit(5);
        const auto cells = grid.cells;
        auto bomb = EggFlight::launch(250,angle,0,9);
        const auto predicted = bomb.predictLanding(grid,306);
        expect(predicted.has_value() && grid.cells == cells && grid.lastRow == 0 && grid.eggTypeLimit() == 5,
            "Bomb prediction changed the grid or did not return an impact cell");
        finish(bomb,grid);
        expect(bomb.state() == EggFlight::State::Detonated && bomb.type() == 0 && bomb.bonus() == 9 &&
            bomb.landing().column == predicted->column && bomb.landing().row == predicted->row,
            "Bomb impact differs from preview or lost its metadata on a ricochet");
        expect(grid.cells == cells && grid.lastRow == 0 && grid.eggTypeLimit() == 5,
            "Bomb inserted a cell or changed lastRow/random color bounds before the blast");
    }
}
} // namespace
int main()
{
    try { testAimAndSpeed(); testCeilingAndGrid(); testWallsAndGuards(); testDynamicCollision(); testBombImpactAndPrediction(); }
    catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
    std::cout << "Aim, flight, wall reflection and grid insertion checks passed\n";
}
