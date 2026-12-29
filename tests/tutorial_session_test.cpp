#include "tutorial_session.h"
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
void expect(bool v, const char* message) { if (!v) { throw std::runtime_error(message); } }
void waitStep(TutorialSession& s, int state, unsigned limit = 1000)
{
    for (unsigned tick = 0; tick < limit && (!s.step() || s.step()->state != state); ++tick) {
        expect(!s.unsupportedEntry(),"Unexpected unsupported teaching scene"); s.update();
    }
    expect(s.step() && s.step()->state == state,"Tutorial did not enter expected state");
}
void continueTo(TutorialSession& s, int state)
{
    while (!s.step() || s.step()->state < state) {
        if (!s.step()) { waitStep(s,s.flow().state()); }
        if (s.step()->state == state) { break; }
        expect(s.button(100),"Continue was blocked on explanatory step");
        waitStep(s,s.flow().state());
    }
    expect(s.step()->state == state,"Tutorial skipped requested explanatory state");
}
void introAndPause()
{
    TutorialSession s;
    expect(!s.step() && !s.runtime().click().accepted,"Tutorial startup input was not blocked");
    for (int tick = 0; tick < 50; ++tick) { s.update(); }
    expect(s.flow().state() == 1 && !s.step(),"Initial 50-tick transition ordering changed");
    s.update(); expect(s.step() && s.step()->state == 1 && s.step()->x == 230 && s.step()->width == 420,"Greeting entry or native panel geometry changed");
    expect(std::string(s.step()->messageKey).find("HI_THERE") == 0,"Greeting text property changed");
    expect(s.button(100) && !s.step(),"Continue did not hide the old overlay immediately");
    const auto gameTick = s.runtime().ticks(); const auto delay = s.flow().entryDelay(); const auto rng = s.runtime().randomPreview();
    s.setPaused(true);
    for (int tick = 0; tick < 50; ++tick) { s.update(); }
    expect(s.runtime().ticks() == gameTick && s.flow().entryDelay() == delay && s.runtime().randomPreview() == rng,"Modal pause advanced game or teaching clocks");
    s.setPaused(false);
    for (int tick = 0; tick < 25; ++tick) { s.update(); expect(!s.step(),"Overlay reappeared during native Continue delay"); }
    s.update();
    expect(s.step() && s.step()->state == 2 && s.step()->insetX == 50 && s.step()->target && s.step()->target->x == 75,
        "New Game explanation geometry changed");
    continueTo(s,3);
    expect(s.step()->modeLinks && s.step()->height == 300,"Mode-link explanation did not expose native metadata");
    expect(s.button(1000),"Native Endless link was not accepted by session adapter");
    for (int tick = 0; tick < 3 && !s.unsupportedEntry(); ++tick) { s.update(); }
    expect(s.unsupportedEntry() == 50,"Unsupported mode entry was silently replaced");
    const auto stopped = s.runtime().ticks();
    for (int tick = 0; tick < 100; ++tick) { s.update(); }
    expect(s.runtime().ticks() == stopped && !s.button(100),"Unsupported mode continued advancing simulation");
}
void practicalLessons()
{
    TutorialSession s(12345); waitStep(s,1);
    continueTo(s,12);
    expect(s.runtime().gates().inputBlocked580 == 0 && s.runtime().gates().aimOnly128 == 1,"Aim-only lesson gates differ");
    s.runtime().aim(300,100); expect(!s.runtime().click().accepted,"Aim-only lesson fired an egg");
    for (auto cell : s.runtime().field().grid.cells) { expect((cell&255) == 0,"Aim lesson did not clear the puzzle"); }
    continueTo(s,14);
    expect(s.runtime().field().grid.cell(4,0) == 2 && s.runtime().field().grid.cell(4,3) == 1 && s.runtime().activeChargeSwap(),
        "Red demonstration skipped its fixed layout or charge-swap command");
    continueTo(s,16);
    expect(s.step()->waitForGame && !s.button(100),"Practical lesson exposed Continue before real success");
    for (int tick = 0; tick < 250 && (s.runtime().activeChargeSwap() || s.runtime().field().grid.originY < -11); ++tick) { s.update(); }
    expect(s.step() && s.step()->state == 16 && s.runtime().shots().loaded() && s.runtime().shots().loaded()->type() == 1,
        "Red charge was not installed or lesson advanced without a hit");
    s.runtime().aim(250,40); expect(bool(s.runtime().click().flightId),"Red demonstration could not launch");
    waitStep(s,17);
    expect((s.runtime().field().grid.cell(4,3)&255) == 0 && (s.runtime().field().grid.cell(4,0)&255) == 2,"Real red match did not preserve the blue anchor");
    continueTo(s,20); expect(s.runtime().activeChargeSwap(),"Blue demonstration skipped charge swap");
    continueTo(s,21);
    for (int tick = 0; tick < 300 && (s.runtime().activeChargeSwap() || s.runtime().field().grid.originY < -11); ++tick) { s.update(); }
    expect(s.runtime().shots().loaded() && s.runtime().shots().loaded()->type() == 2,"Blue charge was not installed");
    s.runtime().aim(250,40); expect(bool(s.runtime().click().flightId),"Blue demonstration could not launch");
    waitStep(s,22);
    expect((s.runtime().field().grid.cell(5,2)&255) == 0 && (s.runtime().field().grid.cell(6,5)&255) == 0 &&
        !s.runtime().fallingEggs().empty(),"Blue match did not detach the red pair");
    continueTo(s,23);
    expect(s.runtime().field().grid.cell(4,4) == 18 && s.runtime().field().grid.cell(4,5) == 19 && s.runtime().gates().inputBlocked580 == 1,
        "Rock explanation or its game-input block differs");
    continueTo(s,24); expect(s.button(100),"Could not reach supported-prefix boundary");
    for (int tick = 0; tick < 30 && !s.unsupportedEntry(); ++tick) { s.update(); }
    expect(s.unsupportedEntry() == 25 && s.flow().enteredState() == 24,"Unsupported baby scene was faked");
    const auto ticks = s.runtime().ticks(); const auto cells = s.runtime().field().grid.cells;
    for (int tick = 0; tick < 50; ++tick) { s.update(); }
    expect(s.runtime().ticks() == ticks && s.runtime().field().grid.cells == cells,"Boundary did not freeze the verified prefix");
}
}
int main()
{
    try { introAndPause(); practicalLessons(); std::cout << "Tutorial session original intro/aim, charge swaps, real red/blue lessons, rocks, pause and support boundary passed\n"; return 0; }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
