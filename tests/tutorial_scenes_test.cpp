#include "tutorial_scenes.h"
#include "egg_resolution.h"
#include <iostream>
#include <stdexcept>

namespace {
void expect(bool value, const char* message) { if (!value) { throw std::runtime_error(message); } }
StompedGrid gridFor(unsigned state)
{
    const auto scene = tutorialStaticScene(state);
    expect(bool(scene),"Missing fixed tutorial scene");
    StompedGrid grid;
    for (const auto& cell : scene->cells) {
        grid.cells.at(std::size_t(cell.position.column*100+cell.position.row)) = cell.type;
        if (cell.position.row > grid.lastRow) { grid.lastRow = float(cell.position.row); }
    }
    return grid;
}
void matchingLessons()
{
    auto grid = gridFor(14);
    expect(grid.cell(4,0) == 2 && grid.cell(4,1) == 2 && grid.cell(4,2) == 1 && grid.cell(4,3) == 1,"First demonstration layout changed");
    // A red shot joins the lower pair; the blue ceiling anchor survives.
    grid.cells[5*100+3] = 1;
    const auto first = resolveEggMatch(grid,{5,3},1);
    expect(first.matched.size() == 3 && first.detached.empty() && grid.cell(4,0) == 2,"First demonstration cannot teach a triple");
    grid = gridFor(20); grid.cells[4*100+2] = 2;
    const auto falling = resolveEggMatch(grid,{4,2},2);
    expect(falling.matched.size() == 5 && falling.detached.size() == 2,"Support demonstration does not detach the red pair");
    grid = gridFor(23);
    expect(grid.cell(4,4) == 18 && grid.cell(4,5) == 19,"Rock demonstration lost its special types");
    grid = gridFor(39); grid.cells[4*100+2] = 2;
    const auto light = resolveEggMatch(grid,{4,2},2);
    expect(light.matched.size() == 7 && light.detached.empty(),"Lightbulb demonstration layout disconnected");
}
void chargeAndHatch()
{
    expect(tutorialStaticScene(14)->loadedType == 1 && tutorialStaticScene(20)->loadedType == 2,"Scripted charge types changed");
    expect(!tutorialStaticScene(23)->loadedType && !tutorialStaticScene(39)->loadedType,"Scene replaced a charge that must be retained");
    const auto scene = *tutorialStaticScene(25);
    expect(scene.cells.size() == 15 && scene.loadedType == 3 && scene.hatch && scene.hatch->position.column == 4 &&
        scene.hatch->position.row == 3 && scene.hatch->lifetime == 100000000,"Bonus baby demonstration setup changed");
    auto grid = gridFor(25);
    grid.cells[4*100+3] |= 0x100;
    const auto baby = resolveEggMatch(grid,{4,3},3);
    expect(baby.matched.size() == 15,"Baby demonstration did not remove the green group");
    unsigned marked = 0; for (const auto& egg : baby.matched) { if (egg.cell & 0x100) { ++marked; } }
    expect(marked == 1,"Baby marker did not survive the common match callback");
    expect(!tutorialStaticScene(31) && !tutorialStaticScene(66),"Generated or mode-specific scene was replaced with a static approximation");
}
}
int main()
{
    try { matchingLessons(); chargeAndHatch(); std::cout << "Tutorial fixed scenes, real match/detach outcomes and charge/hatch directives passed\n"; return 0; }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
