#include "mama_warning.h"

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
}
int main()
{
    try { testPulse(); testTransitions(); }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
    std::cout << "Mama warning opacity, 125-tick pulse, shot thresholds and retained phase passed\n";
}
