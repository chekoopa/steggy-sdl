#include "endless_runtime.h"
#include <iostream>
#include <stdexcept>

namespace {
void expect(bool value, const char* message) { if (!value) { throw std::runtime_error(message); } }
void fixedMarkers()
{
    StompedGrid grid; grid.cells[403] = 3|(7u<<9);
    GridHatchMarks marks;
    expect(marks.mark(grid,{4,3},2) && grid.cells[403] == (0x103u|(7u<<9)) && marks.objects().back().remaining == 2,
        "Fixed constructor did not retain cell, bonus and exact lifetime");
    const auto noRandom = []() -> std::uint32_t { throw std::runtime_error("Fixed marker consumed random numbers"); };
    marks.updateWithPeriod(grid,306,5000000,noRandom);
    expect(marks.objects().size() == 1 && marks.objects()[0].remaining == 1 && (grid.cells[403]&0x100),"Fixed marker expired early");
    marks.updateWithPeriod(grid,306,5000000,noRandom);
    expect(marks.objects().empty() && grid.cells[403] == (3u|(7u<<9)),"Fixed marker timeout changed other cell bits");
    grid.cells[0] = 0x100; expect(!marks.mark(grid,{0,0},100) && grid.cells[0] == 0,"Empty fixed constructor was registered");
    grid.cells[403] |= 0x100;
    expect(!marks.mark(grid,{4,3},0) && !(grid.cells[403]&0x100),"Rejected constructor skipped its clearing destructor");
    grid.cells[403] = 18;
    expect(marks.mark(grid,{4,3},100),"Fixed constructor incorrectly applied the random constructor's ordinary-color restriction");
}
EndlessRuntime greenLesson()
{
    EndlessRuntime game(1,12345,true); game.clearScriptedGrid();
    game.editMotion().setReady(true); game.editField().grid.originY = -11;
    game.editField().descent.setRate(0); game.editField().grid.serializedTail[23] = 0; game.setGates({});
    for (int row = 0; row <= 4; ++row) { for (int col = 3; col <= 5; ++col) { game.placeScriptedEgg({col,row},3); } }
    const auto random = game.randomPreview(); game.setScriptedHatch({4,3},100000000);
    expect(game.randomPreview() == random,"Fixed script hatch changed either random stream");
    game.shots().reset(QueuedEgg{3,0},QueuedEgg{2,0}); game.aim(250,40);
    expect(bool(game.click().flightId),"Green lesson did not fire");
    for (int tick = 0; tick < 200 && game.debris().hatchlings.empty(); ++tick) { game.update(); }
    expect(game.babiesHatched() == 1 && game.debris().hatchlings.size() == 1 && game.rewardsIssued() == 0 && game.pendingBonus() == 0,
        "Actual marked match did not hatch exactly one baby without an early reward");
    expect(!game.debris().whites.empty() && !game.shells().empty() && !game.explosions().empty(),"Shared destruction path omitted whites, shells or dynamite explosions");
    return game;
}
void naturalReward()
{
    auto game = greenLesson();
    const auto first = game.debris().hatchlings.front();
    expect(first.hold == 49 && first.vy == 0,"New baby missed the native birth update");
    game.setPaused(true); const auto random = game.randomPreview(); const auto ticks = game.ticks();
    for (int tick = 0; tick < 100; ++tick) { game.update(); }
    expect(game.ticks() == ticks && game.randomPreview() == random && game.debris().hatchlings.front().hold == 49 && !game.rewardsIssued(),
        "Pause advanced baby or granted its reward");
    game.setPaused(false);
    for (int tick = 0; tick < 49; ++tick) {
        game.update(); expect(game.debris().hatchlings.front().y == first.y && !game.rewardsIssued(),"Baby moved before its native hold ended");
    }
    game.update(); expect(game.debris().hatchlings.front().y == first.y && game.debris().hatchlings.front().vy > 0,"First free-fall update moved the initially stationary baby");
    game.update(); expect(game.debris().hatchlings.front().y > first.y,"Baby never began falling");
    for (int tick = 0; tick < 500 && !game.debris().hatchlings.empty(); ++tick) {
        expect(game.debris().hatchlings.front().y <= 650 && game.rewardsIssued() == 0,"Reward preceded removal past Y=650"); game.update();
    }
    expect(game.debris().hatchlings.empty() && game.rewardsIssued() == 1 && game.pendingBonus() == 20 &&
        game.editField().pendingBonus == 20,"Off-screen baby did not grant one pending random bonus");
    expect(game.shots().loaded() && game.shots().loaded()->bonus() == 0,"Reward rewrote the already loaded charge");
    for (int tick = 0; tick < 50; ++tick) { game.update(); }
    expect(game.rewardsIssued() == 1 && game.pendingBonus() == 20,"Removed baby granted repeated rewards");
    unsigned fired = 0;
    for (int tick = 0; tick < 500 && !(game.shots().loaded() && game.shots().loaded()->bonus()); ++tick) {
        if (game.shots().loaded()) { game.aim(250,40); if (game.click().flightId) { ++fired; } }
        game.update();
    }
    expect(fired >= 2 && game.shots().loaded() && game.shots().loaded()->bonus() >= 1 && game.shots().loaded()->bonus() <= 10 && game.pendingBonus() == 0,
        "Reward did not travel through NextEgg, the carrier and the slingshot");
}
void crushingDoesNotHatch()
{
    EndlessRuntime game(1,12,true); game.clearScriptedGrid(); game.editField().grid.lastRow = 0;
    game.placeScriptedEgg({4,0},3,7); game.setScriptedHatch({4,0},100000000);
    game.editField().grid.originY = 400; game.editMotion().setReady(true); game.editMotion().lose(); game.update();
    expect(game.crushedEggs().size() == 1 && game.debris().hatchlings.empty() && game.babiesHatched() == 0 &&
        game.debris().yolks.size() == 1 && game.shells().size() == 4 && game.rewardsIssued() == 0,
        "Crushing failed to mask the native baby/bonus flags");
}
}
int main()
{
    try { fixedMarkers(); naturalReward(); crushingDoesNotHatch(); std::cout << "Fixed hatch markers, real hatch, native hold/fall, pause, natural reward/carrier and crushing passed\n"; return 0; }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
