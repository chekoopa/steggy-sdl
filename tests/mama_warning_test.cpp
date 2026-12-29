#include "mama_warning.h"
#include "field_shake.h"

#include <iostream>
#include <stdexcept>

namespace {
void expect(bool v, const char* message) { if (!v) { throw std::runtime_error(message); } }
void testPulse()
{
    MamaWarning warning;
    expect(warning.ticks() == 0 && warning.alpha(3) == 0,"Initial warning phase is not deterministic");
    warning.update(4);
    expect(warning.ticks() == 2 && warning.alpha(4) == 0,"Four remaining shots should prime a hidden warning");
    warning.update(3);
    expect(warning.ticks() == 1 && warning.alpha(3) == 2,"Warning entry did not retain the prior two-tick phase");
    warning.update(3);
    expect(warning.ticks() == 125 && warning.alpha(3) == 255,"Pulse did not reset to full intensity");
    for (unsigned i = 0; i < 25; ++i) { warning.update(3); }
    expect(warning.alpha(3) == 204,"Pulse opacity at tick 100 differs");
    for (unsigned i = 0; i < 25; ++i) { warning.update(3); }
    expect(warning.alpha(3) == 153,"Pulse opacity at tick 75 differs");
    for (unsigned i = 0; i < 25; ++i) { warning.update(3); }
    expect(warning.alpha(3) == 102,"Pulse opacity at tick 50 differs");
    for (unsigned i = 0; i < 25; ++i) { warning.update(3); }
    expect(warning.alpha(3) == 51,"Pulse opacity at tick 25 differs");
    for (unsigned i = 0; i < 24; ++i) { warning.update(3); }
    expect(warning.ticks() == 1 && warning.alpha(3) == 2,"Pulse expired before its 125th update");
    warning.update(3);
    expect(warning.ticks() == 125 && warning.alpha(3) == 255,"Second pulse period differs");
    warning.update(2); warning.update(1);
    expect(warning.ticks() == 123 && warning.alpha(1) == 250,"Changing remaining shots inside the warning band reset its clock");
}
void testTransitions()
{
    MamaWarning warning;
    warning.update(1);
    expect(warning.alpha(1) == 255,"Unprimed three-shot interval did not start its pulse");
    warning.update(5);
    expect(warning.ticks() == 2 && warning.alpha(5) == 0,"Refilled interval did not hide and prime the warning");
    warning.update(100); // Winning branch, then the clock freezes through entry.
    for (unsigned i = 0; i < 200; ++i) { expect(warning.alpha(3) == 4 && warning.ticks() == 2,"Drawing advanced the retained entry phase"); }
    warning.update(3);
    expect(warning.alpha(3) == 2,"Next round did not retain the prior warning phase");
    warning.reset();
    expect(warning.ticks() == 0 && warning.alpha(1) == 0,"GameOver did not extinguish the warning");
    expect(warning.alpha(0) == 0 && warning.alpha(-1) == 0 && warning.alpha(4) == 0,"Warning rendered outside remaining=1..3");
}
void testFieldShake()
{
    unsigned calls = 0;
    const auto next = [&] { return calls++; };
    expect(fieldShakeOffset(false,false,2,next) == std::pair<int,int>{0,0} && calls == 0,"Normal field consumed shake RNG");
    expect(fieldShakeOffset(false,false,1,next) == std::pair<int,int>{-1,0} && calls == 2,"Last shot did not sample X then Y from the low MT bits");
    expect(fieldShakeOffset(false,true,100,next) == std::pair<int,int>{-1,0} && calls == 4,"Grind did not enable the same field shake");
    expect(fieldShakeOffset(false,true,1,next) == std::pair<int,int>{-1,0} && calls == 6,"Overlapping shake triggers changed the MT budget");
    expect(fieldShakeOffset(true,true,1,next) == std::pair<int,int>{0,0} && calls == 6,"Game Over continued random field shake");
    expect(fieldShakeOffset(false,false,2,next,true) == std::pair<int,int>{-1,0} && calls == 8,"Optional danger shake did not use two MT draws");
    expect(fieldShakeOffset(false,true,1,next,true) == std::pair<int,int>{-1,0} && calls == 10,"Optional overlapping triggers changed the MT budget");
    expect(fieldShakeOffset(true,false,2,next,true) == std::pair<int,int>{0,0} && calls == 10,"Optional danger shake continued in Game Over");
    for (unsigned x = 0; x < 2; ++x) { for (unsigned y = 0; y < 2; ++y) {
        unsigned index = 0;
        const auto bits = [&] { return index++ ? y+100 : x+100; };
        expect(fieldShakeOffset(false,false,1,bits) == std::pair<int,int>{int(x)-1,int(y)-1} && index == 2,
            "Field shake used more than one low-bit draw per axis");
    } }
}
}
int main()
{
    try { testPulse(); testTransitions(); testFieldShake(); }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
    std::cout << "Mama warning opacity, 125-tick pulse, shot thresholds and retained phase passed\n";
}
