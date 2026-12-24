#include "egg_feeder.h"

#include <iostream>
#include <stdexcept>

namespace {
void expect(bool value, const char* message) { if (!value) { throw std::runtime_error(message); } }
void testThrowAndPrefetch()
{
    EggFeeder feeder;
    feeder.reset(250,QueuedEgg{2,3});
    expect(feeder.held() && feeder.held()->x == 153 && feeder.held()->y == 419,"Initial held egg position differs");
    feeder.shoot();
    expect(!feeder.held() && feeder.thrown() && feeder.thrown()->egg.type == 2,"Shot did not transfer the held egg");
    unsigned calls = 0;
    const auto next = [&]() -> std::optional<QueuedEgg> { ++calls; return QueuedEgg{4,5}; };
    for (unsigned tick = 1; tick <= 28; ++tick) {
        expect(!feeder.update(250,false,next),"Egg was handed off before crossing center+16");
        if (tick == 1) { expect(feeder.thrown()->x == 157 && feeder.thrown()->y == 411,"Throw did not start with vx=4, vy=-8"); }
        if (tick == 20) { expect(calls == 0 && feeder.hidden() == 160,"Next egg selected before hidden>160"); }
        if (tick == 21) { expect(calls == 1 && feeder.hidden() == 168 && feeder.held()->egg.type == 4,
            "Next egg was not selected exactly on the hidden-threshold tick"); }
    }
    const auto delivered = feeder.update(250,false,next);
    expect(delivered && delivered->egg.type == 2 && delivered->egg.bonus == 3 && delivered->x == 269 &&
        delivered->y == 491.5f && !feeder.thrown() && calls == 1,"29th-tick handoff position or metadata differs");
    for (unsigned i = 29; i < 42; ++i) { feeder.update(250,false,next); }
    expect(feeder.hidden() == 0 && feeder.held() && calls == 1,"Carrier did not rise by eight pixels per update");
}
void testFreezeAndFailure()
{
    EggFeeder feeder;
    feeder.reset(350,QueuedEgg{0,8}); feeder.shoot();
    unsigned calls = 0;
    const auto missing = [&]() -> std::optional<QueuedEgg> { ++calls; return std::nullopt; };
    for (unsigned i = 0; i < 100; ++i) { feeder.update(350,true,missing); }
    expect(feeder.thrown()->x == 253 && feeder.thrown()->y == 419 && calls == 0 && feeder.hidden() == 0,
        "GameOver advanced the throwing actor or random queue");
    for (unsigned i = 0; i < 100; ++i) { feeder.update(350,false,missing); }
    expect(calls == 1 && !feeder.held() && !feeder.thrown(),"Unsupported queue result repeatedly consumed entries");
}
void testRoundInvalidation()
{
    EggFeeder feeder; feeder.reset(250,QueuedEgg{2,0}); feeder.invalidateHeld();
    unsigned calls = 0;
    const auto next = [&]() -> std::optional<QueuedEgg> { ++calls; return QueuedEgg{9,3}; };
    for (unsigned i = 0; i < 20; ++i) { feeder.update(250,false,next); }
    expect(calls == 0 && feeder.held()->egg.type == 2,"Round change replaced the held egg before it went below the field");
    feeder.update(250,false,next);
    expect(calls == 1 && feeder.held()->egg.type == 9 && feeder.held()->egg.bonus == 3,
        "Round change did not replace the old held egg at hidden>160");
}
void testAlertClock()
{
    EggFeeder feeder; feeder.reset(250,QueuedEgg{2,0});
    const auto next = []() -> std::optional<QueuedEgg> { return QueuedEgg{3,0}; };
    expect(!feeder.alertVisible(),"Fresh actor alert should have a deterministic hidden phase");
    for (unsigned tick = 1; tick <= 50; ++tick) {
        feeder.update(250,false,next);
        expect(feeder.alertVisible() == ((tick-1)/5%2 == 0),"Alert did not toggle every five actor updates");
        if (tick == 8) { feeder.shoot(); }
        if (tick == 28) { feeder.invalidateHeld(); }
    }
    feeder.update(250,false,next);
    expect(feeder.alertVisible(),"Alert clock did not continue after a handoff and invalidation");
    for (unsigned i = 0; i < 50; ++i) { feeder.update(250,true,next); }
    expect(feeder.alertVisible(),"GameOver advanced the alert clock");
}
}
int main()
{
    try { testThrowAndPrefetch(); testFreezeAndFailure(); testRoundInvalidation(); testAlertClock(); }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
    std::cout << "Carrier throw, handoff, hidden prefetch, rise and GameOver freeze passed\n";
}
