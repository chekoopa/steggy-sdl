#include "fossil_motion.h"
#include "grid_entrance.h"
#include "kroney.h"
#include <iostream>
#include <stdexcept>

namespace {
void expect(bool v, const char* message) { if (!v) { throw std::runtime_error(message); } }
FossilField field(FossilMode mode)
{
    auto f = generateFossilPipe(initialFossilRound(mode),[] { return 0u; });
    f.grid.originY = -100; return f;
}
void entranceAndClock()
{
    auto f = field(FossilMode::Strategic); f.grid.originY = -181;
    bool ready = false; unsigned ticks = 0;
    while (!ready && ticks++ < 200) { ready = updateGridEntrance(f.grid,0,ready); }
    expect(ticks > 90 && ticks < 200 && f.grid.originY < 0 && f.grid.originY > -1,"Fossil entrance clamped Y or missed truncation readiness");
    const auto y = f.grid.originY; ready = updateGridEntrance(f.grid,0,ready);
    expect(ready && f.grid.originY == y,"Ready entrance kept moving");
    FossilMotion motion(f.config); Kroney clock(0.01f);
    for (unsigned tick = 0; tick < 200; ++tick) { expect(!clock.update(false).elapsed,"Idle initial clock emitted a shift event"); }
    expect(motion.remainingShift() == 0 && clock.remaining() == 0.01f,"Fossil clock advanced before first accepted shot");
    bool elapsed = false;
    for (unsigned tick = 0; tick < 100 && !elapsed; ++tick) { elapsed = clock.update(true).elapsed; }
    expect(elapsed,"Fossil clock did not complete its elapsed flip"); motion.timerElapsed();
    GridHatchMarks marks; f.grid.originY = -100;
    motion.updatePlaying(f,marks,{1,1,0,0},[] { return 0u; });
    expect(motion.remainingShift() == 32 && f.grid.originY == -99,"Kroney elapsed did not allow the same-tick first Strategic shift");
}
void strategic()
{
    auto f = field(FossilMode::Strategic); GridHatchMarks marks; FossilMotion motion(f.config);
    unsigned draws = 0; const auto next = [&] { ++draws; return 0u; };
    motion.updatePlaying(f,marks,{1,1,0,0},next);
    expect(f.grid.originY == -100 && draws == 0,"Strategic acquired continuous Endless/Panic descent");
    motion.timerElapsed();
    for (unsigned tick = 0; tick < 10; ++tick) { motion.updatePlaying(f,marks,{1,1,1,0},next); }
    expect(motion.remainingShift() == 23 && f.grid.originY == -100,"Danger did not consume blocked Strategic shift ticks");
    motion.timerElapsed(); expect(motion.remainingShift() == 33,"Strategic clock added to an earlier shift instead of replacing it");
    for (unsigned tick = 0; tick < 33; ++tick) { motion.updatePlaying(f,marks,{0,0,0,16},next); }
    expect(motion.remainingShift() == 0 && f.grid.originY == -67 && draws == 0,"Strategic shift incorrectly tested Raise/ready/started gates");
    f.grid.originY = -11; f.grid.cells[304] = 50; motion.timerElapsed();
    expect(motion.updatePlaying(f,marks,{1,1,0,0},next) == 0 && f.grid.originY == -10,"Strategic inserted rows at Y==-10");
    expect(motion.updatePlaying(f,marks,{1,1,0,0},next) == 1 && f.grid.originY == -75 && f.grid.cell(3,6) == 50 && draws > 0,
        "Strategic strict crossing did not scroll its real marker/rows and subtract66");
}
void panicAndImpulse()
{
    auto f = field(FossilMode::Panic); GridHatchMarks marks; FossilMotion motion(f.config);
    const auto next = [] { return 0u; };
    for (const auto gates : {FossilMotion::Gates{0,1,0,0},{1,0,0,0},{2,1,0,0},{1,2,0,0},{1,1,1,0},{1,1,0,16}}) {
        motion.updatePlaying(f,marks,gates,next); expect(f.grid.originY == -100,"Panic drift ignored a raw flag, danger or Raise gate");
    }
    motion.updatePlaying(f,marks,{1,1,0,0},next);
    expect(f.grid.originY == float(-100.0+double(0.02f)),"Panic did not use its stored float speed");
    motion.timerElapsed(); expect(motion.fallSpeed() == float(double(0.02f)+double(0.04f)) && motion.remainingShift() == 0,
        "Panic timer used Strategic shift or the wrong permanent increment");
    for (unsigned tick = 0; tick < 50; ++tick) { motion.timerElapsed(); }
    expect(motion.fallSpeed() > 2,"Panic speed acquired an unverified maximum cap");
    f.grid.originY = -100; motion.setImpulse(3);
    motion.updatePlaying(f,marks,{0,0,1,16},next);
    expect(f.grid.originY == -103 && motion.impulse() == float(double(3.f)*double(0.95f)),"Fossil impulse was blocked by danger or Raise");
    motion.setImpulse(-2); motion.updatePlaying(f,marks,{0,0,1,16},next);
    expect(f.grid.originY == -101 && motion.impulse() == 0,"Signed impulse did not expire after its native less-than-one test");
    auto cfg = f.config; cfg.fallSpeed = 0.5f; FossilMotion boundary(cfg); f.config = cfg; f.grid.originY = -10.5f;
    expect(boundary.updatePlaying(f,marks,{1,1,0,0},next) == 0 && f.grid.originY == -10,"Panic inserted rows at equality");
    expect(boundary.updatePlaying(f,marks,{1,1,0,0},next) == 1 && f.grid.originY == -75.5f,"Panic crossing lost its fractional Y or row insertion");
}
}
int main()
{
    try { entranceAndClock(); strategic(); panicAndImpulse(); std::cout << "Fossil entrance, Kroney callbacks, Strategic/Panic movement, gates, scroll and impulse passed\n"; return 0; }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
