#include "endless_runtime.h"
#include <iostream>
#include <stdexcept>

namespace {
void expect(bool v, const char* message) { if (!v) { throw std::runtime_error(message); } }
void same(const EndlessRuntime& a, const EndlessRuntime& b)
{
    expect(a.ticks() == b.ticks() && a.gameTime() == b.gameTime() && a.cachedBottom() == b.cachedBottom() &&
        a.dangerTicks() == b.dangerTicks() && a.flash() == b.flash() && a.randomPreview() == b.randomPreview(),"Runtime clocks or RNG diverged");
    expect(a.kroney().frame() == b.kroney().frame() && a.kroney().remaining() == b.kroney().remaining() &&
        a.kroney().bodyY() == b.kroney().bodyY() && a.kroney().phase() == b.kroney().phase() &&
        a.kroneyElapsedEvents() == b.kroneyElapsedEvents(),"Runtime Kroney continuation diverged");
    expect(a.field().grid.cells == b.field().grid.cells && a.field().grid.originY == b.field().grid.originY &&
        a.field().grid.lastRow == b.field().grid.lastRow && a.field().grid.serializedTail == b.field().grid.serializedTail &&
        a.field().descent.rate() == b.field().descent.rate() && a.field().descent.cooldown() == b.field().descent.cooldown(),"Runtime field continuation diverged");
    expect(a.shots().flights().size() == b.shots().flights().size() && a.shots().loaded().has_value() == b.shots().loaded().has_value() &&
        a.shots().acceptedClicks() == b.shots().acceptedClicks() && a.fallingEggs().size() == b.fallingEggs().size(),"Runtime shot continuation diverged");
    if (a.shots().loaded()) { expect(a.shots().loaded()->type() == b.shots().loaded()->type() && a.shots().loaded()->x() == b.shots().loaded()->x() &&
        a.shots().loaded()->y() == b.shots().loaded()->y(),"Runtime loaded egg diverged"); }
    for (std::size_t i = 0; i < a.shots().flights().size(); ++i) {
        const auto& x = a.shots().flights()[i]; const auto& y = b.shots().flights()[i];
        expect(x.id == y.id && x.egg.type() == y.egg.type() && x.egg.x() == y.egg.x() && x.egg.y() == y.egg.y(),"Runtime projectile diverged");
    }
}
void deterministic()
{
    EndlessRuntime a(1,12345), b(1,12345);
    expect(a.field().grid.originY == -214 && !a.motion().ready() && a.shots().loaded() && a.shots().feeder().held(),"Runtime initial field/charges missing");
    for (unsigned tick = 0; tick < 1600; ++tick) {
        if (tick%49 == 0) { const int x = 130+int(tick%190); a.aim(x,70); b.aim(x,70); a.click(); b.click(); }
        a.update(); b.update(); same(a,b);
    }
    expect(a.shots().acceptedClicks() > 5 && a.gameTime() > 0,"Runtime did not advance real shots");
    const auto frozen = a; a.setPaused(true);
    for (int tick = 0; tick < 120; ++tick) { a.aim(400,200); expect(!a.click().accepted,"Paused runtime accepted click"); a.update(); }
    same(a,frozen); a.setPaused(false);
    for (int tick = 0; tick < 150; ++tick) { a.update(); b.update(); same(a,b); }
}
void entryAndGates()
{
    EndlessRuntime runtime(1,777,true);
    expect(!runtime.click().accepted,"Tutorial input block was lost");
    const auto cells = runtime.field().grid.cells;
    for (int tick = 0; tick < 120; ++tick) { runtime.update(); }
    expect(runtime.motion().ready() && runtime.field().grid.originY < 0 && runtime.field().grid.originY > -1 &&
        runtime.field().grid.cells == cells && runtime.gameTime() == 0,"Entrance depended on first shot or moved the cells");
    expect(runtime.kroney().phase() == Kroney::Phase::Normal && runtime.kroney().remaining() == 100000 && runtime.kroneyElapsedEvents() == 0,
        "Kroney's initial flip expired Tutorial's clock or emitted Whirley before first shot");
    runtime.setGates({}); runtime.aim(250,40);
    const auto shot = runtime.click(); expect(shot.flightId.has_value(),"Unblocked runtime did not launch");
    runtime.update();
    expect(runtime.field().grid.lastRow == 7 && runtime.field().grid.originY < -65 && runtime.gameTime() == 1,
        "First accepted shot did not enable the separate native row-insertion stage");
    const auto before = runtime;
    EndlessShotGates g; g.countdown336 = 2; runtime.setGates(g); runtime.update(); same(runtime,before);
}
void dangerBeforeImpact()
{
    EndlessRuntime runtime(1,913,true);
    auto& field = runtime.editField();
    field.grid.cells.fill(0); field.grid.lastRow = 0; field.grid.originY = 412;
    field.grid.cells[400] = 1; field.grid.cells[500] = 1; field.dynamites = {};
    runtime.shots().reset(QueuedEgg{1,0},QueuedEgg{2,0}); runtime.setGates({});
    runtime.editMotion().setReady(true);
    for (int tick = 0; tick < 324; ++tick) { runtime.update(); }
    expect(runtime.dangerTicks() == 324 && runtime.motion().phase() == EndlessMotion::Phase::Playing,"Danger clock boundary changed");
    runtime.aim(250,40); expect(runtime.click().flightId.has_value(),"Could not launch danger rescue shot");
    runtime.update(); expect(runtime.dangerTicks() == 325 && runtime.motion().phase() == EndlessMotion::Phase::Playing && runtime.impacts().empty(),
        "Danger evaluated >=325 or impact occurred too early");
    runtime.update();
    expect(runtime.dangerTicks() == 326 && runtime.motion().phase() == EndlessMotion::Phase::Crushing,"Loss did not precede the rescue projectile");
    expect(runtime.impacts().size() == 1 && runtime.impacts()[0].resolution.matched.size() == 3,"Boundary shot did not really clear its target");
    expect(runtime.crushedEggs().empty(),"Destructive mode started on the flag-setting tick");
    for (int tick = 0; tick < 10; ++tick) { runtime.update(); }
    expect(runtime.motion().phase() == EndlessMotion::Phase::GameOver && runtime.recoilY() == 60,"Runtime loss did not reach GameOver recoil");
    const auto rng = runtime.randomPreview();
    expect(runtime.takeDrawRecoil() == 60 && runtime.takeDrawRecoil() == 30 && runtime.randomPreview() == rng,"Draw recoil decay consumed MT");
}
void scriptedCharge()
{
    constexpr std::uint32_t seed = 12345;
    EggRandom expected(seed>>1,seed);
    auto field = makeEndlessField(1,[&] { return expected.fallback(); },true);
    const int bottom = int(int(double(field.grid.lastRow)*33.0-16.0)+double(field.grid.originY));
    EndlessEggQueue queue(field.pendingBonus);
    queue.next(field.grid,expected,bottom); queue.next(field.grid,expected,bottom);
    const auto replacement = queue.next(field.grid,expected,bottom);
    const auto nextSelection = expected.range(20), nextFallback = expected.fallback();
    EndlessRuntime game(1,seed,true);
    game.shots().reset(QueuedEgg{3,7},QueuedEgg{2,8});
    game.beginScriptedCharge(4);
    expect(game.randomPreview() == std::make_pair(nextSelection,nextFallback),"Scripted charge did not consume exactly one new queue entry");
    expect(game.activeChargeSwap() && game.gates().chargeFlash2724 == 1 && game.scriptGates().chargeFlash2724 == 0 &&
        game.shots().loaded()->type() == 3 && game.shots().loaded()->bonus() == 7,"Scripted swap prematurely recolored the old charge or stored a derived gate");
    const float y = game.shots().loaded()->y();
    for (int tick = 0; tick < 55; ++tick) { game.update(); }
    expect(game.shots().loaded()->type() == 3 && game.shots().loaded()->y() == y+55,"Old charge did not descend for 55 ticks");
    game.setPaused(true); game.update(); expect(game.shots().loaded()->y() == y+55,"Pause advanced charge swap"); game.setPaused(false);
    game.update();
    expect(game.shots().loaded()->type() == 4 && game.shots().loaded()->bonus() == replacement.bonus &&
        game.shots().feeder().held()->egg.bonus == 8 && game.shots().loaded()->y() == y+56,"Tick 56 did not install the new charge and retain its bonus/held egg");
    for (int tick = 0; tick < 55; ++tick) { game.update(); }
    expect(game.activeChargeSwap() && game.shots().loaded()->y() == y+1,"Swap finished before tick 112");
    game.update();
    expect(!game.activeChargeSwap() && game.gates().chargeFlash2724 == 0 && game.shots().loaded()->y() == y,"Swap did not finish at tick 112");
    const auto lastRow = game.field().grid.lastRow;
    const auto random = game.randomPreview(); game.clearScriptedGrid();
    expect(game.field().grid.lastRow == lastRow && game.randomPreview() == random,"Native grid clear changed lastRow or consumed randomness");
    for (auto cell : game.field().grid.cells) { expect(cell == 0,"Native scripted clear left cells behind"); }
}
}
int main()
{
    try { deterministic(); entryAndGates(); dangerBeforeImpact(); scriptedCharge(); std::cout << "Endless runtime deterministic cycle, pause, gates, scripted charge/clear and loss-before-impact passed\n"; return 0; }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
