#include "endless_shots.h"
#include <iostream>
#include <stdexcept>

namespace {
void expect(bool v, const char* message) { if (!v) { throw std::runtime_error(message); } }
EndlessShots charged()
{
    EndlessShots shots; shots.reset(QueuedEgg{2,3},QueuedEgg{4,5}); return shots;
}
void inputGates()
{
    for (unsigned gate = 0; gate < 6; ++gate) {
        auto shots = charged(); EndlessShotGates g;
        if (gate == 0) { g.inputBlocked580 = 1; }
        if (gate == 1) { g.countdown336 = 1; }
        if (gate == 2) { g.aimOnly128 = 1; }
        if (gate == 3) { g.dialog340 = true; }
        if (gate == 4) { g.lost304 = 2; }
        if (gate == 5) { g.gameOver305 = 2; }
        unsigned fired = 0;
        const auto request = shots.click(g,[&](unsigned) { ++fired; });
        expect(!request.accepted && !request.flightId && shots.loaded() && shots.feeder().held() &&
            shots.flights().empty() && !shots.started() && shots.acceptedClicks() == 0 && fired == 0,"Blocked click changed shot state");
    }
    auto shots = charged(); EndlessShotGates g;
    g.inputBlocked580 = 2; g.aimOnly128 = 2; g.chargeFlash2724 = 2; g.countdown336 = -1;
    expect(shots.click(g).flightId.has_value(),"Raw byte gates were treated as arbitrary nonzero booleans");
    expect(shots.acceptedClicks() == 1 && shots.started() && shots.lastFired() == 2,"Accepted shot flags differ");
    g = {}; unsigned fired = 0;
    auto request = shots.click(g,[&](unsigned) { ++fired; });
    expect(request.accepted && !request.flightId && shots.acceptedClicks() == 2 && fired == 0 && shots.flights().size() == 1,
        "Empty sling did not count the native accepted click");
    shots = charged(); g.chargeFlash2724 = 1;
    request = shots.click(g,[&](unsigned) { ++fired; });
    expect(request.accepted && !request.flightId && shots.loaded() && shots.feeder().held() && !shots.feeder().thrown() &&
        shots.started() && shots.acceptedClicks() == 1 && fired == 0,"Flashing charge did not retain accepted-click semantics");
}
void feederAndFlightIdentity()
{
    auto shots = charged(); unsigned calls = 0, fired = 0;
    const auto request = shots.click({},[&](unsigned type) { expect(type == 2,"Wrong excluded type"); ++fired; });
    expect(request.flightId && fired == 1 && shots.feeder().thrown() && !shots.loaded() && shots.launcher().following(),"Launch did not transfer sling and feeder ownership");
    const auto next = [&]() -> std::optional<QueuedEgg> { ++calls; return QueuedEgg{6,7}; };
    for (unsigned tick = 0; tick < 29; ++tick) {
        shots.beginTick(); shots.updateFeeder(next,false,false);
        if (tick < 28) { expect(!shots.loaded(),"Feeder delivered before crossing center+16"); }
    }
    expect(shots.loaded() && shots.loaded()->type() == 4 && shots.loaded()->bonus() == 5 && shots.loaded()->x() == 269 &&
        shots.loaded()->y() == 491.5f && calls == 1,"Feeder handoff snapped to the aimed position or lost metadata");
    const auto second = shots.click({});
    expect(second.flightId && second.flightId != request.flightId && shots.flights().size() == 2 &&
        shots.flights()[1].egg.x() == 269 && shots.flights()[1].egg.y() == 491.5f,"Simultaneous catch-position shot changed");
    expect(shots.bandFlight() == second.flightId,"Bands did not follow the latest shot");
    auto reposition = charged(); reposition.click({});
    for (unsigned tick = 0; tick < 29; ++tick) { reposition.beginTick(); reposition.updateFeeder(next,false,false); }
    reposition.beginTick();
    expect(reposition.loaded()->x() == 250 && reposition.loaded()->y() == 457,"Catch position persisted past next sling update");
    reposition.aim(30);
    expect(reposition.loaded()->x() < 250 && reposition.loaded()->velocityX() > 0,"Aim did not update a retained charge");
    const auto before = reposition.feeder().held();
    reposition.updateFeeder(next,true,false);
    expect(reposition.feeder().held()->x == before->x && reposition.feeder().held()->y == before->y,"GameOver advanced feeder pose");
}
void impacts()
{
    StompedGrid grid; grid.originY = 25; grid.lastRow = 0; grid.setEggTypeLimit(3);
    grid.cells[300] = grid.cells[400] = 2;
    EndlessShots shots; shots.reset(QueuedEgg{2,3},{}); shots.click({});
    unsigned placementCalls = 0; std::vector<EndlessImpact> results;
    for (unsigned tick = 0; tick < 100 && results.empty(); ++tick) {
        results = shots.updateFlights(grid,306,[&](StompedGrid& current, const EggFlight& egg) {
            ++placementCalls;
            expect(current.cell(egg.landing().column,egg.landing().row) == (2|(3<<9)),"Attachment callback ran before cell placement");
            expect(current.cell(3,0) == 2 && current.cell(4,0) == 2,"Attachment callback ran after match destruction");
        });
    }
    expect(results.size() == 1 && results[0].state == EggFlight::State::Attached && results[0].resolution.matched.size() == 3 &&
        placementCalls == 1 && !results[0].recoilY && shots.flights().empty() && !shots.bandFlight() && !shots.launcher().following(),
        "Common flight/match result or flight cleanup differs");
    unsigned bonus = 0; for (const auto& egg : results[0].resolution.matched) { if ((egg.cell>>9)&15) { ++bonus; } }
    expect(bonus == 1,"Matched result lost charge bonus metadata");
    grid = {}; grid.originY = 25; grid.lastRow = 0; grid.setEggTypeLimit(3);
    grid.cells[400] = 1;
    shots.reset(QueuedEgg{0,0},{}); shots.click({}); results.clear();
    for (unsigned tick = 0; tick < 100 && results.empty(); ++tick) { results = shots.updateFlights(grid,306); }
    expect(results.size() == 1 && results[0].state == EggFlight::State::Detonated && results[0].recoilY == -50 &&
        results[0].resolution.bombHits > 0,"Bomb did not use shared blast/recoil semantics");
}
void perFlightCallbacks()
{
    StompedGrid grid; grid.originY = 400; grid.lastRow = 0;
    EndlessShots shots; shots.reset(QueuedEgg{1,0},{}); shots.click({}); shots.load({1,0}); shots.click({});
    unsigned placed = 0, resolved = 0;
    for (int tick = 0; tick < 100 && resolved < 2; ++tick) {
        shots.updateFlights(grid,306,[&](StompedGrid&, const EggFlight&) {
            expect(placed == resolved,"Next SetCell ran before the previous flight's destruction callback"); ++placed;
        },[&](const EndlessImpact& impact) {
            expect(impact.id == resolved && placed == resolved+1,"Resolved callback ran before placement or lost flight order"); ++resolved;
        });
    }
    expect(placed == 2 && resolved == 2 && shots.flights().empty(),"Simultaneous projectiles did not complete their callbacks");
}
}
int main()
{
    try { inputGates(); feederAndFlightIdentity(); impacts(); perFlightCallbacks(); std::cout << "Endless common shots: raw gates, accepted clicks, feeder handoff, flights, matches, bombs and callback order passed\n"; return 0; }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
