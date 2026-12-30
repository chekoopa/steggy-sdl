#include "endless_runtime.h"
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
void expect(bool v, const char* message) { if (!v) { throw std::runtime_error(message); } }
TimedBonuses& editBonuses(EndlessRuntime& game) { return const_cast<TimedBonuses&>(game.bonuses()); }
void queueBonus(EndlessRuntime& game, unsigned type)
{
    const auto target = game.bonusTarget();
    editBonuses(game).collectTo({{4,0},2u|(type<<9)},game.field().grid,game.field().width,target.first,target.second);
    for (int tick = 0; tick < 20; ++tick) { editBonuses(game).updateScene(); }
}
void actualLightbulb()
{
    EndlessRuntime game(1,12345,true); game.clearScriptedGrid();
    game.editField().grid.originY = -50; game.editField().descent.setRate(0);
    game.editMotion().setReady(true); game.setGates({});
    game.placeScriptedEgg({4,0},2); game.placeScriptedEgg({5,0},2);
    game.shots().reset(QueuedEgg{2,1},QueuedEgg{3,0}); game.aim(250,40);
    expect(bool(game.click().flightId),"Lightbulb fixture did not fire");
    std::pair<int,int> target{}; float gridY = 0;
    for (int tick = 0; tick < 200 && game.impacts().empty(); ++tick) {
        target = game.bonusTarget(); gridY = game.field().grid.originY; game.update();
    }
    expect(game.impacts().size() == 1 && game.impacts()[0].resolution.matched.size() == 3 &&
        game.bonuses().collections().size() == 1 && game.bonusMask() == 0,"Real Lightbulb match did not collect exactly one inactive item");
    const auto& impact = game.impacts()[0]; const auto icon = game.bonuses().collections()[0];
    const int x = 250-game.field().width/2+impact.cell.column*33+(impact.cell.row%2 ? 16 : 0)+16;
    const int y = int(double(gridY)+impact.cell.row*33)+6;
    const float vx = float(double(target.first-x)*double(0.05f)), vy = float(double(target.second-y)*double(0.05f));
    expect(icon.type == 1 && icon.ticks == 19 && icon.vx == vx && icon.vy == vy && icon.x == float(x)+vx && icon.y == float(y)+vy,
        "Impact icon missed its birth update or sampled the wrong Kroney target");
    expect(icon.drawOrder < game.debris().yolks.front().drawOrder && icon.drawOrder < game.shells().front().drawOrder,
        "Collection did not enter the common list before yolk/shell effects");
    const auto random = game.randomPreview(); game.setPaused(true);
    for (int tick = 0; tick < 100; ++tick) { game.update(); }
    expect(game.bonuses().collections()[0].ticks == 19 && game.randomPreview() == random && !game.bonusMask(),"Pause advanced collection or activated Lightbulb");
    game.setPaused(false);
    for (int tick = 0; tick < 18; ++tick) {
        game.update(); expect(game.bonuses().collections().size() == 1 && !game.bonusMask() && game.bonuses().effects().empty(),"Collection activated early");
        expect(game.bonuses().collections()[0].vx == vx && game.bonuses().collections()[0].vy == vy,"In-transit item retargeted the moving clock");
    }
    game.update();
    expect(game.bonuses().collections().empty() && game.bonuses().effects().size() == 1 &&
        game.bonuses().effects()[0].remaining == 6000 && game.bonuses().effects()[0].radius == 0 && !game.bonusMask(),
        "Arrival did not preserve the separate active-list update");
    game.update();
    expect(game.bonusMask() == 1 && game.bonuses().effects()[0].remaining == 5999 && game.bonuses().effects()[0].radius == 1,
        "Lightbulb mask did not activate on the update after arrival");
    for (int tick = 0; tick < 80; ++tick) { game.update(); }
    expect(game.bonuses().effects()[0].radius == 65,"Endless orbit was incorrectly capped at Stomped's 45");
    const auto point = game.bonusTarget();
    expect(point.first == 250+game.field().width/2-12 && point.second == int(double(game.kroney().bodyY())-4),"Orbit target detached from the current clock geometry");
}
void widthEffects()
{
    EndlessRuntime wide(1,42,true); queueBonus(wide,6);
    for (int tick = 1; tick <= 33; ++tick) {
        wide.update(); expect(wide.bonusMask() == 32 && wide.field().width == 306+(tick+1)/2,"Widen duration or alternating geometry clock changed");
    }
    wide.update(); expect(!wide.bonusMask() && wide.field().width == 323,"Widen survived its zero-remaining active tick");
    EndlessRuntime narrow(1,42,true); queueBonus(narrow,7);
    for (int tick = 1; tick <= 33; ++tick) { narrow.update(); expect(narrow.field().width == 306-(tick+1)/2,"Narrow did not use the same alternating clock"); }
    EndlessRuntime upper(1,42,true); upper.editField().width = 437; queueBonus(upper,6); upper.update();
    expect(upper.field().width == 437,"Widen exceeded the native upper bound");
    EndlessRuntime lower(1,42,true); lower.editField().width = 202; queueBonus(lower,7); lower.update();
    expect(lower.field().width == 202,"Narrow exceeded the native lower bound");
    EndlessRuntime ordered(1,42,true); ordered.editField().width = 437; queueBonus(ordered,6); queueBonus(ordered,7); ordered.update();
    expect(ordered.field().width == 436 && ordered.bonusMask() == 96,"Simultaneous Widen/Narrow lost their independent ordered clamps");
    EndlessRuntime phase(1,42,true); phase.update(); queueBonus(phase,6); phase.update();
    expect(phase.field().width == 306,"Pickup reset the existing alternating geometry phase");
    phase.update(); expect(phase.field().width == 307,"Existing phase did not resume after its skipped width tick");
}
void pointStarBirth()
{
    EndlessRuntime game(1,42,true); queueBonus(game,9); const auto target = game.bonusTarget(); game.update();
    expect(game.pointAwards().size() == 1 && game.pointAwards()[0].type == 9 && game.pointAwards()[0].multiplierMask == 0 &&
        game.bonuses().effects().empty() && game.debris().stars.size() == 40,"Instant bonus did not emit its single raw award and forty stars");
    unsigned moving = 0;
    for (const auto& star : game.debris().stars) {
        expect(std::abs(double(star.x)-(target.first+3.0*star.vx)) < 0.0001,"Active-list star advanced more than once on its birth tick");
        if (star.vx != 0) { ++moving; }
    }
    expect(moving > 10,"Star fixture did not distinguish first and second movement");
    game.update(); expect(game.pointAwards().empty() && game.debris().stars.size() == 40,"Instant bonus emitted its award twice");
}
void defaultStompedPolicy()
{
    StompedGrid grid; TimedBonuses bonuses; bonuses.collect({{4,0},0x202},grid,306);
    for (int tick = 0; tick < 20; ++tick) { bonuses.updateScene(); }
    for (int tick = 0; tick < 100; ++tick) { bonuses.updateActive(); }
    expect(bonuses.effects()[0].radius == 45 && bonuses.active(),"Endless configuration changed the default Stomped orbit");
    const auto effect = bonuses.effects()[0];
    const auto normal = bonuses.orbitPosition(effect,403), moved = bonuses.orbitPosition(effect,391,96);
    expect(moved.first == normal.first-12 && moved.second == normal.second-94,"Configurable orbit center changed the angular path");
}
}
int main()
{
    try { actualLightbulb(); widthEffects(); pointStarBirth(); defaultStompedPolicy();
        std::cout << "Endless real Lightbulb, collection/activation clocks, orbit, Widen/Narrow, star birth and Stomped defaults passed\n"; return 0; }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
