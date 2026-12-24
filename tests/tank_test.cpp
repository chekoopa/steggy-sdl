#include "tank.h"

#include <iostream>
#include <stdexcept>

namespace {
void expect(bool v, const char* message) { if (!v) { throw std::runtime_error(message); } }
void testIdleAndBlink()
{
    Tank tank;
    unsigned calls = 0;
    const unsigned draws[] = {7,3,99,2};
    const auto next = [&] { return draws[calls++%4]; };
    tank.update(next);
    expect(calls == 2 && tank.idleTicks() == 107 && tank.eyes() == 3,"Initial eye timer did not consume duration then frame");
    for (unsigned i = 0; i < 107; ++i) { tank.update(next); }
    expect(calls == 2 && tank.idleTicks() == 0,"Idle timer drew before the following update");
    tank.update(next);
    expect(calls == 4 && tank.idleTicks() == 199 && tank.eyes() == 2,"Idle eye redraw differs");
    tank.react(3,false,next);
    expect(calls == 4 && tank.pose() == Tank::Pose::Blink,"A triple consumed speech RNG or did not blink");
    for (unsigned i = 0; i < 39; ++i) { tank.update(next); }
    expect(calls == 6 && tank.pose() == Tank::Pose::Blink,"Reaction did not reset the idle clock or expired early");
    tank.update(next);
    expect(tank.pose() == Tank::Pose::Idle,"Blink did not last exactly forty updates");
}
void testSpeech()
{
    constexpr unsigned frames[][7] = {{0,1,0,3,0},{1,0},{1,2,0},{1,3,0,3,1,2,0}};
    constexpr unsigned durations[][7] = {{10,35,10,40,15},{35,15},{15,35,35},{18,6,5,10,20,30,15}};
    constexpr unsigned lengths[] = {5,2,3,7}, words[] = {4,2,3,1};
    for (unsigned phrase = 0; phrase < 4; ++phrase) {
        Tank tank; unsigned calls = 0;
        const auto next = [&] { ++calls; return calls == 1 ? phrase : 99u; };
        tank.react(5,false,next);
        expect(calls == 1 && tank.pose() == Tank::Pose::Speaking && tank.wordFrame() == words[phrase],"Speech selection or word frame differs");
        for (unsigned segment = 0; segment < lengths[phrase]; ++segment) {
            for (unsigned i = 0; i < durations[phrase][segment]; ++i) {
                expect(tank.pose() == Tank::Pose::Speaking && tank.mouth() == frames[phrase][segment],"Mouth frame or syllable duration differs");
                tank.update(next);
            }
        }
        expect(calls == 3 && tank.pose() == Tank::Pose::Idle,"Speech did not finish, or consumed extra RNG");
    }
    Tank bomb; unsigned calls = 0;
    const auto next = [&] { ++calls; return 3u; };
    bomb.react(100,false,next);
    expect(calls == 1 && bomb.wordFrame() == 3 && bomb.mouth() == 1,"Bomb did not consume then override the selected phrase");
    bomb.react(100,true,next);
    expect(calls == 1 && bomb.pose() == Tank::Pose::Blink,"Danger did not suppress the speech draw");
    expect(Tank::centerY(25) == 433 && Tank::centerY(372.9f) == 433 && Tank::centerY(373) == 434 &&
        Tank::centerY(496) == 557,"Tank did not follow the descending grid after its lower edge reached the actor");
}
}
int main()
{
    try { testIdleAndBlink(); testSpeech(); }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
    std::cout << "Tank idle RNG, blink, mouth sequences, forced bomb phrase and danger passed\n";
}
