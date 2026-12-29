#include "endless_motion.h"
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
void expect(bool v, const char* message) { if (!v) { throw std::runtime_error(message); } }
auto noRandom = []() -> std::uint32_t { throw std::runtime_error("Movement consumed unexpected MT"); };
void entrance()
{
    auto field = makeEndlessField(1,[] { return 0u; },true); EndlessMotion m;
    m.updateEntrance(field.grid);
    expect(field.grid.originY == float(-214.0+214.0*double(0.05f)) && !m.ready(),"Entrance easing differs");
    for (unsigned tick = 0; tick < 200; ++tick) {
        m.updateEntrance(field.grid);
        const float y = field.grid.originY;
        expect(!m.finishTick(field,false,0,noRandom).insertedRows && field.grid.originY == y,"Unstarted game moved after entrance");
    }
    expect(m.ready() && field.grid.originY < 0 && field.grid.originY > -1,"Entrance waited for exact target rather than truncated Y");
    const auto stopped = field.grid.originY; m.updateEntrance(field.grid);
    expect(field.grid.originY == stopped,"Ready entrance kept easing");
    m.setEntryTarget(-35); m.setReady(false); field.grid.originY = -36.1f;
    m.updateEntrance(field.grid); expect(!m.ready(),"Negative target readiness rounded instead of truncating");
    field.grid.originY = -35.9f; m.updateEntrance(field.grid); expect(m.ready(),"Negative target did not truncate toward zero");
}
void naturalAndImpulse()
{
    auto field = makeEndlessField(1,[] { return 0u; }); EndlessMotion m;
    field.grid.originY = -40;
    m.finishTick(field,true,0,noRandom); expect(field.grid.originY == -40,"Unready grid descended");
    m.setReady(true); m.finishTick(field,true,1,noRandom); expect(field.grid.originY == -40,"Danger did not hold descent");
    m.finishTick(field,true,0,noRandom); expect(field.grid.originY == float(-40.0+double(0.04f)),"Natural descent changed precision");
    m.setImpulse(2); const float y = field.grid.originY;
    m.finishTick(field,true,0,noRandom);
    expect(field.grid.originY == y-2 && m.impulse() == float(2.0*double(0.95f)),"Impulse subtraction/decay differs");
    m.setImpulse(1); m.finishTick(field,true,0,noRandom); expect(m.impulse() == 0,"Small impulse did not expire");
    m.setImpulse(3); m.finishTick(field,true,2,noRandom); expect(m.impulse() == 3,"Danger decayed impulse");
    m.setImpulse(-2); m.finishTick(field,true,0,noRandom); expect(m.impulse() == 0,"Signed impulse did not follow native threshold");
    m.setImpulse(0); field.descent.setRate(0); field.grid.originY = -10;
    expect(!m.finishTick(field,true,0,noRandom).insertedRows,"Rows inserted at equality -10");
    field.grid.originY = std::nextafter(-10.f,0.f); const auto before = field.grid.cells; unsigned draws = 0;
    expect(m.finishTick(field,true,0,[&] { ++draws; return 1u; }).insertedRows && draws > 0 && field.grid.originY < -75.9f,
        "Crossing -10 did not generate rows and subtract66");
    expect(field.grid.cell(0,2) == before[0],"Insertion changed existing cells");
}
void raiseAndLoss()
{
    auto field = makeEndlessField(1,[] { return 0u; }); EndlessMotion m;
    field.grid.originY = -30;
    m.applyRaise(field,-43,16); expect(field.grid.originY == -30 && field.descent.rate() == 0.04f,"Raise threshold changed");
    m.applyRaise(field,-42,16);
    expect(field.descent.rate() == 0.02f && field.grid.originY == float(double(float(-30.0-double(0.02f)))-0.5),"Endless Raise substituted Stomped movement");
    m.lose(); field.grid.originY = 464;
    m.finishTick(field,false,0,noRandom); expect(field.grid.originY == 464,"Loss moved without first-shot gate");
    expect(!m.finishTick(field,true,1,noRandom).beganGameOver && field.grid.originY == 496,"Crushing equality changed");
    expect(m.finishTick(field,true,1,noRandom).beganGameOver && m.phase() == EndlessMotion::Phase::GameOver && m.gameOverAlpha() == 0,
        "GameOver transition/recoil request differs");
    for (int tick = 0; tick < 128; ++tick) { m.finishTick(field,true,0,noRandom); }
    expect(m.gameOverAlpha() == 255,"GameOver fade did not saturate");
}
}
int main()
{
    try { entrance(); naturalAndImpulse(); raiseAndLoss(); std::cout << "Endless entrance, gated descent, impulse, rows, Raise and loss passed\n"; return 0; }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
