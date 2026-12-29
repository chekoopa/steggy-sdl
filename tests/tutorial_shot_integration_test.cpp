#include "tutorial_flow.h"
#include "tutorial_scenes.h"
#include "endless_motion.h"
#include "endless_egg_queue.h"
#include "endless_shots.h"
#include <iostream>
#include <stdexcept>

namespace {
void expect(bool v, const char* message) { if (!v) { throw std::runtime_error(message); } }
void lesson(unsigned setup, int state)
{
    // Test a demonstration after its field has descended to the native -11
    // limit. This wires verified pieces, not the complete Tutor entry backend.
    EggRandom random(12345,67890);
    const auto next = [&] { return random.fallback(); };
    const auto scene = *tutorialStaticScene(setup);
    EndlessField field;
    field.grid.originY = -11; field.grid.setEggTypeLimit(3);
    for (const auto& cell : scene.cells) {
        placeGeneratedEgg(field.grid,field.dynamites,cell.position,cell.type,0,next);
    }
    EndlessEggQueue queue;
    EndlessShots shots;
    shots.reset(QueuedEgg{*scene.loadedType,0},QueuedEgg{2,0}); shots.aim(0);
    TutorialFlow tutor(state); expect(tutor.commitEntry(state,{true}),"Could not acknowledge demonstration");
    EndlessShotGates gates; gates.aimOnly128 = 1;
    expect(!shots.click(gates).accepted && !shots.started(),"Aim-only demonstration accepted a shot");
    gates.aimOnly128 = 0;
    const auto request = shots.click(gates,[&](unsigned type) { queue.fired(type); });
    expect(request.flightId && shots.started() && shots.acceptedClicks() == 1 && queue.excludedType() == int(*scene.loadedType),
        "Accepted shot did not connect queue and common state");
    unsigned matched = 0, detached = 0, impacts = 0, frames = 0;
    for (; frames < 200 && !shots.flights().empty(); ++frames) {
        shots.beginTick();
        const int bottom = int(int(double(field.grid.lastRow)*33.0-16.0)+double(field.grid.originY));
        shots.updateFeeder([&]() -> std::optional<QueuedEgg> { return queue.next(field.grid,random,bottom); },false,false);
        const auto outcomes = shots.updateFlights(field.grid,field.width,[&](StompedGrid& grid, const EggFlight& egg) {
            placeGeneratedEgg(grid,field.dynamites,egg.landing(),egg.type(),egg.bonus(),next);
        });
        for (const auto& impact : outcomes) {
            expect(impact.id == *request.flightId && impact.state == EggFlight::State::Attached,"Demonstration impact identity changed");
            ++impacts; matched += unsigned(impact.resolution.matched.size()); detached += unsigned(impact.resolution.detached.size());
            for (const auto& egg : impact.resolution.matched) { field.dynamites.take(egg.position); }
            for (const auto& egg : impact.resolution.detached) { field.dynamites.take(egg.position); }
        }
        TutorialObservations observations;
        observations.gridY = field.grid.originY; observations.gridLastRow = field.grid.lastRow;
        observations.grid1632 = (field.grid.cell(4,3)&255) != 0;
        observations.grid2028 = (field.grid.cell(5,2)&255) != 0;
        const auto action = tutor.update(observations);
        if (action.gridY) { field.grid.originY = *action.gridY; }
        if (outcomes.empty()) { expect(tutor.state() == state,"Tutorial advanced before the real hit"); }
    }
    expect(frames > 10 && frames < 200 && impacts == 1 && tutor.state() == state+1,"Real shot did not advance Tutorial");
    expect(setup == 14 ? matched == 3 && detached == 0 : matched == 5 && detached == 2,"Demonstration match/drop result changed");
}
}
int main()
{
    try { lesson(14,16); lesson(20,21); std::cout << "Tutorial red-match/blue-support lessons advanced from real Endless shots and grid outcomes\n"; return 0; }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
