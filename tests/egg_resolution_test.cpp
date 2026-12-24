#include "egg_resolution.h"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
void expect(bool condition, const char* message)
{
    if (!condition) { throw std::runtime_error(message); }
}
void put(StompedGrid& grid, int col, int row, std::uint32_t word)
{
    grid.cells[std::size_t(col*100+row)] = word;
    if (float(row) > grid.lastRow) { grid.lastRow = float(row); }
}
void testThresholdAndBits()
{
    StompedGrid grid;
    put(grid,0,0,1); put(grid,1,0,1); put(grid,14,9,2);
    const auto original = grid.cells;
    auto result = resolveEggMatch(grid,{0,0},1);
    expect(result.matched.empty() && result.detached.empty() && grid.cells == original && grid.lastRow == 9,
        "A pair was removed or triggered detachment");
    put(grid,2,0,0x80001301u);
    result = resolveEggMatch(grid,{2,0},1);
    expect(result.matched.size() == 3 && result.detached.size() == 1,"Triple or unanchored egg was not removed");
    expect(result.matched[0].cell == 0x80001301u && grid.cell(2,0) == 0x80001200u,
        "Removal did not preserve the effect word or clear just the type and bit 8");
    expect(grid.lastRow == 0,"Empty grid must retain lastRow=0 as in the EXE");
    for (const unsigned type : {18u,19u}) {
        grid = {};
        put(grid,0,0,type); put(grid,1,0,type); put(grid,2,0,type);
        const auto cells = grid.cells;
        result = resolveEggMatch(grid,{1,0},type);
        expect(result.matched.empty() && grid.cells == cells,"Special type entered ordinary matching");
    }
}
void testParityAndPropagation()
{
    // Connected zigzag requires both stagger parities and propagation above the seed.
    StompedGrid grid;
    put(grid,4,0,3); put(grid,4,1,3); put(grid,5,2,3); put(grid,5,3,3);
    put(grid,9,0,3); // Disconnected same color remains anchored.
    const auto result = resolveEggMatch(grid,{5,3},3);
    expect(result.matched.size() == 4 && grid.cell(9,0) == 3,"Staggered component or reverse propagation differs");
    expect(result.matched[1].position.column == 5 && result.matched[1].position.row == 2 &&
        result.matched[2].position.column == 4 && result.matched[2].position.row == 1,
        "Match removal order differs from repeated row-major scans");
    grid = {};
    put(grid,4,0,2); put(grid,5,1,2); put(grid,6,2,2);
    expect(resolveEggMatch(grid,{4,0},2).matched.empty(),"Non-adjacent diagonal was treated as a match");
    // Cover the outer columns and final row without indexing a nonexistent neighbor.
    grid = {};
    put(grid,0,99,4); put(grid,1,99,4); put(grid,2,99,4);
    expect(resolveEggMatch(grid,{0,99},4).matched.size() == 3,"Boundary match failed");
    grid = {};
    put(grid,12,0,4); put(grid,13,0,4); put(grid,14,0,4);
    expect(resolveEggMatch(grid,{14,0},4).matched.size() == 3,"Right boundary match failed");
}
void testDetachment()
{
    StompedGrid grid;
    // Left chain stays linked through a side/diagonal route to an unlike ceiling egg.
    put(grid,0,0,18); put(grid,0,1,2); put(grid,1,1,3); put(grid,1,2,4);
    // Floating loop, mixed colors: connection search must ignore color and terminate cycles.
    put(grid,8,2,1); put(grid,9,2,2); put(grid,8,3,3); put(grid,9,3,4); put(grid,9,4,5);
    const auto detached = detachUnanchoredEggs(grid);
    expect(detached.size() == 5 && grid.cell(0,0) == 18 && grid.cell(1,2) == 4,
        "Detachment lost a ceiling-connected branch or retained a floating loop");
    expect(detached.front().position.column == 8 && detached.front().position.row == 2 &&
        detached.back().position.row == 4,"Detached scan order differs");

    // Original DFS returns 'connected' at call 400, even in a large floating island.
    grid = {};
    for (int row = 1; row <= 60; ++row) {
        for (int col = 0; col < 15; ++col) { put(grid,col,row,2); }
    }
    const auto original = grid.cells;
    expect(detachUnanchoredEggs(grid).empty() && grid.cells == original,"Original connectivity search limit changed");
}
int hexDistance(EggCellPosition a, EggCellPosition b)
{
    const int ax = a.column-(a.row-(a.row&1))/2, bx = b.column-(b.row-(b.row&1))/2;
    return std::max(std::abs(ax-bx),std::max(std::abs(a.row-b.row),std::abs(-ax-a.row+bx+b.row)));
}
void testBombFootprint()
{
    for (const EggCellPosition center : {EggCellPosition{7,4}, {7,5}, {0,0}, {14,0}, {7,79}}) {
        StompedGrid grid;
        for (int col = 0; col < 15; ++col) {
            for (int row = 0; row <= center.row+3; ++row) { put(grid,col,row,1); }
        }
        grid.cells[std::size_t(center.column*100+center.row)] = 0;
        const auto before = grid.cells;
        const auto result = resolveBombBlast(grid,center);
        unsigned expected = 0;
        for (int col = 0; col < 15; ++col) {
            for (int row = 0; row <= center.row+3; ++row) {
                const int distance = hexDistance(center,{col,row});
                const bool hit = row < 80 && distance > 0 && distance <= 2;
                if (hit) { ++expected; }
                expect((grid.cell(col,row)&255) == (hit ? 0u : (before[std::size_t(col*100+row)]&255)),
                    "Blast footprint differs from a radius-two hex ring or crossed its row/allocation boundary");
            }
        }
        expect(result.bombHits == expected && result.matched.size() == expected && result.detached.empty(),
            "Dense blast unexpectedly detached eggs or miscounted its occupied footprint");
        expect(grid.lastRow == center.row+3,"Bomb unexpectedly trimmed lastRow");
    }
}
void testBombTypesBonusesAndDetachment()
{
    StompedGrid grid;
    put(grid,4,0,0x80000512u); // Special type 18 with baby bit and x2 pickup.
    put(grid,4,4,0x1202u); // Outside the blast, detached afterward; its bonus stays on the falling egg.
    const auto result = resolveBombBlast(grid,{4,1});
    expect(result.bombHits == 1 && result.matched.size() == 1 && result.matched[0].cell == 0x80000512u &&
        grid.cell(4,0) == 0x80000400u && result.detached.size() == 1 && result.detached[0].cell == 0x1202u &&
        grid.lastRow == 4,"Blast failed to break a special egg, retain bonus bits or detach without trimming");
    grid = {};
    put(grid,4,0,19); put(grid,5,0,50);
    const auto special = resolveBombBlast(grid,{4,1});
    expect(special.bombHits == 2 && special.matched.size() == 1 && grid.cell(4,0) == 0 && grid.cell(5,0) == 50,
        "Blast must count type>=50 but only destroy types 1..49");
    const auto cells = grid.cells;
    expect(resolveBombBlast(grid,{-1,0}).bombHits == 0 && grid.cells == cells,"Invalid blast changed the grid");
}
void testFalling()
{
    StompedGrid grid;
    grid.originY = 25.75f;
    FallingEgg egg({{4,1},0x1202},grid,306);
    expect(egg.x() == 261 && egg.y() == 74 && egg.type() == 2 && egg.bonus() == 9,
        "Falling egg origin or bonus differs");
    expect(egg.update() && egg.y() == 74,"First fall tick should only initialize velocity");
    expect(std::abs(egg.velocityY()-1.1121212f) < 0.00001f,"Initial-height acceleration differs");
    expect(egg.update() && std::abs(egg.y()-74.18535f) < 0.0001f,"Fall position integration differs");
    unsigned ticks = 2;
    while (egg.update() && ticks < 1000) { ++ticks; }
    expect(ticks < 1000 && egg.y() > 650,"Falling egg did not leave the scene");
    grid.originY = 634;
    FallingEgg boundary({{0,0},1},grid,306);
    expect(boundary.update() && boundary.y() == 650 && !boundary.update(),"Y=650 lifetime comparison differs");
}
} // namespace
int main()
{
    try {
        testThresholdAndBits(); testParityAndPropagation(); testDetachment(); testFalling();
        testBombFootprint(); testBombTypesBonusesAndDetachment();
    }
    catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
    std::cout << "Matching, ceiling connectivity, removal order and falling checks passed\n";
}
