#include "endless_runtime.h"
#include <iostream>
#include <stdexcept>

namespace {
void expect(bool v, const char* message) { if (!v) { throw std::runtime_error(message); } }
EndlessRuntime arriving(int difficulty = 1)
{
    EndlessRuntime game(difficulty,12345,true);
    game.clearScriptedGrid(); game.editField().grid.originY = -100;
    game.editField().descent.setRate(0); game.editMotion().setReady(true);
    game.setGates({}); game.shots().reset({},{}); game.click();
    game.editKroney().setDuration(0.05f);
    for (unsigned tick = 0; tick < 250 && game.whirleys().empty(); ++tick) { game.update(); }
    expect(game.whirleys().size() == 1 && game.whirleys().front().y() == 570 && game.whirleySpeedRank() == 1,
        "Kroney spawn was missing or updated on its birth tick");
    game.editKroney().setDuration(100000);
    for (unsigned tick = 0; tick < 100 && game.whirleys().front().y() > 380; ++tick) { game.update(); }
    expect(game.whirleys().front().y() < 380,"Whirley failed to enter field");
    return game;
}
void fireAtBird(EndlessRuntime& game, unsigned type)
{
    game.stopFirstTutorialWhirley(); game.update();
    const auto center = game.whirleys().front().carryCenter();
    game.shots().reset(QueuedEgg{type,7},{});
    expect(game.click().flightId.has_value(),"Could not launch test projectile");
    game.shots().flightsForDraw().front().egg.placeLoaded(float(center.x),float(center.y+30));
    game.update();
}
void hitsAndRemoval()
{
    auto game = arriving(); fireAtBird(game,2);
    expect(game.impacts().size() == 1 && game.impacts().front().state == EggFlight::State::Intercepted &&
        game.impacts().front().resolution.matched.empty() && game.shots().flights().empty(),"Whirley shot placed/matched a grid egg or retained projectile");
    expect(game.whirleys().size() == 1 && game.whirleys().front().phase() == Whirley::Phase::Shot &&
        game.whirleysShot() == 1 && game.whirleySpeedRank() == 1,"Shot removed bird before full departure or changed rank early");
    expect(game.whirleyAwards().size() == 1 && game.whirleyAwards().front().raw == 25 && game.whirleyAwards().front().allowCombo &&
        game.field().descent.upperThreshold() == 205,"Whirley hit lost score event/controller callback");
    expect(game.shells().size() == 8 && game.debris().yolks.size() == 2 && game.bonuses().collections().empty() &&
        game.babiesHatched() == 0,"Projectile/carried egg destruction retained bonus/baby bits or lost shells");
    unsigned ticks = 0;
    while (!game.whirleys().empty() && ticks++ < 100) { game.update(); }
    expect(ticks > 40 && ticks < 100 && game.whirleySpeedRank() == 2 && game.field().grid.eggTypeLimit() == 3,
        "Shot body did not fully depart before removal/rank increment or added color");
    auto bomb = arriving(); fireAtBird(bomb,0);
    expect(bomb.shots().flights().size() == 1 && bomb.shots().flights().front().egg.state() == EggFlight::State::Flying &&
        bomb.whirleysShot() == 1 && bomb.shells().size() == 4,"Bomb did not mark bird while retaining its own flight");
}
void escape()
{
    auto game = arriving();
    unsigned ticks = 0;
    while (!game.whirleys().empty() && ticks++ < 1000) { game.update(); }
    expect(ticks < 1000 && game.whirleysShot() == 0 && game.whirleySpeedRank() == 0 && game.field().grid.eggTypeLimit() == 4 &&
        game.field().hatchPeriodTicks == 1000 && game.field().descent.minimum() == 0.06f && game.field().descent.upperThreshold() == 200,
        "Unshot escape failed palette/hatch/controller/rank callbacks");
    auto hard = arriving(3);
    for (unsigned tick = 0; tick < 1000 && !hard.whirleys().empty(); ++tick) { hard.update(); }
    expect(hard.whirleys().empty() && hard.field().grid.eggTypeLimit() == 7 && hard.field().hatchPeriodTicks == 100,
        "Hard escape reused the initial hatch table instead of the native escape table");
    auto paused = arriving(); const auto y = paused.whirleys().front().y(); const auto rng = paused.randomPreview();
    paused.setPaused(true); paused.update();
    expect(paused.whirleys().front().y() == y && paused.randomPreview() == rng,"Pause updated Whirley or consumed RNG");
    paused.resetForTutorialSection();
    expect(paused.isTutorial() && !paused.paused() && paused.sectionResetCount() == 1 && paused.whirleys().empty() &&
        paused.whirleysShot() == 0 && paused.field().grid.eggTypeLimit() == 3 && paused.ticks() == 0,"Tutorial reset retained old game-owned state");
}
}
int main()
{
    try { hitsAndRemoval(); escape(); std::cout << "Whirley real spawn, projectile/bomb hit, effects, departure, escape and reset passed\n"; return 0; }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
