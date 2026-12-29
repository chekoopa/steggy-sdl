#include "tutorial_flow.h"
#include <iostream>
#include <stdexcept>

namespace {
void expect(bool v, const char* message) { if (!v) { throw std::runtime_error(message); } }
TutorialFlow ready(int phase, bool wait = false)
{
    TutorialFlow f(phase); expect(f.commitEntry(phase,{wait}),"Could not commit test scene"); return f;
}
void timers()
{
    TutorialObservations o;
    TutorialFlow f;
    auto action = f.update(o);
    expect(action.entryRequested == 0 && f.countdown() == 0 && f.state() == 0,"Unsupported entry consumed tick");
    expect(!f.commitEntry(1,{}),"Wrong scene acknowledged");
    unsigned entries = 0;
    const TutorialFlow::Enter backend = [&](int state, TutorialObservations&) -> std::optional<TutorialFlow::Entry> {
        ++entries; expect(state == 0 || state == 1,"Unexpected scene"); return TutorialFlow::Entry{};
    };
    f.update(o,backend);
    expect(f.countdown() == 49 && entries == 1,"State 0 entry did not count its first tick");
    for (unsigned i = 0; i < 48; ++i) { f.update(o,backend); }
    expect(f.state() == 0 && f.countdown() == 1,"Initial countdown expired early");
    f.update(o,backend); expect(f.state() == 1 && f.entryDelay() == 0 && entries == 1,"Initial transition gained Continue delay");
    f.update(o,backend); expect(entries == 2 && f.enteredState() == 1,"State 1 entry ordering");
    expect(f.button(100) && f.state() == 2 && f.entryDelay() == 25,"Continue did not queue 25 ticks");
    for (unsigned i = 0; i < 25; ++i) { f.update(o); }
    expect(f.entryDelay() == 0 && f.enteredState() == 1,"Delay performed entry on its zero-producing tick");
    expect(f.update(o).entryRequested == 2,"Entry request not exposed after delay");
    expect(f.commitEntry(2,{}),"Explicit scene acknowledgement failed");
    const int pausedState = f.state(), pausedDelay = f.entryDelay();
    // The host implements modal pause by omitting Update entirely.
    expect(f.state() == pausedState && f.entryDelay() == pausedDelay,"Reading flow advanced it");
    auto linking = ready(3); linking.button(100); // Preserve an existing delay when following a link.
    expect(linking.entryDelay() == 25 && linking.button(1000) && linking.entryDelay() == 25,"Link changed existing delay");
    linking.update(o); expect(linking.state() == 50 && linking.entryDelay() == 0,"Unentered setup did not clear link delay");
    auto blocked = linking.update(o);
    expect(blocked.entryRequested == 50 && linking.state() == 50,"Unsupported setup auto-advanced");
    expect(linking.commitEntry(50,{}),"Setup entry commit failed");
    linking.update(o); expect(linking.state() == 51 && linking.entryDelay() == 25,"Setup did not auto-Continue after real entry");
    for (int id : {1001,1002,1003}) {
        auto linked = ready(3); linked.button(id); const int target = id == 1001 ? 66 : id == 1002 ? 79 : 99;
        expect(linked.update(o).entryRequested == target && linked.state() == target,"Link setup skipped scene backend");
        linked.commitEntry(target,{}); linked.update(o);
        expect(linked.state() == target+1 && linked.entryDelay() == 25,"Link setup transition mismatch");
    }
}
void movement()
{
    TutorialObservations o; o.gridY = -10; o.gridBottom = -40;
    auto f = ready(12); expect(!f.update(o).gridY,"State 12 moved at strict bottom boundary");
    o.gridBottom = -39; expect(f.update(o).gridY == -13,"State 12 displacement mismatch");
    f = ready(13); auto result = f.update(o); expect(result.clearGrid && result.gridY == -30,"State 13 reset mismatch");
    for (int phase : {14,15,20,23,25,26,29}) {
        f = ready(phase); result = f.update(o); expect(result.gridY == -11 && result.game616Field28 == 0,"Downward clamp/rate mismatch");
    }
    o.gridY = -354.5f;
    for (int phase : {17,18,19,24,30}) {
        f = ready(phase); expect(f.update(o).gridY == -355.5f,"Upward movement was incorrectly clamped");
        o.gridY = -355; expect(!f.update(o).gridY,"Upward motion ignored strict boundary"); o.gridY = -354.5f;
    }
    f = ready(22); expect(f.update(o).gridY == -355,"State 22 did not set exact floor");
    o.gridY = -499; f = ready(38); expect(f.update(o).gridY == -502,"State 38 incorrectly clamped overshoot");
    o.gridY = -500; expect(!f.update(o).gridY,"State 38 moved at boundary");
    o.gridY = -20;
    f = ready(31); f.button(100); // Native state-body effects continue before delayed scene entry.
    expect(f.state() == 32 && f.update(o).gridY == -18 && f.enteredState() == 31,"Pending scene incorrectly suspended native body");
    f = ready(54); o.gridBottom = 250; expect(f.update(o).game616Field28 == 0.04f,"Endless rate boundary mismatch");
    o.gridBottom = 251; expect(f.update(o).game616Field28 == 0,"Endless descent cutoff mismatch");
}
void predicates()
{
    TutorialObservations o; o.gridY = -40;
    for (int phase : {16,21}) {
        auto f = ready(phase); o.gridLastRow = 8; o.grid1632 = o.grid2028 = true;
        expect(f.update(o).advances == 0,"Last-row boundary auto-advanced");
        o.gridLastRow = 9; o.grid1632 = o.grid2028 = false;
        const auto result = f.update(o); expect(result.advances == 2 && f.state() == phase+2,"Independent native predicates lost double advance");
    }
    o = {}; o.grid1632 = false; auto f = ready(27); expect(f.update(o).advances == 1,"Hatch target did not advance");
    f = ready(28); expect(!f.update(o).advances,"Bonus egg wait advanced without recorded flag");
    o.game92Object12Object8 = true; expect(f.update(o).advances == 1,"Bonus egg flag did not advance");
    f = ready(39); o.bonusMask = 2; expect(!f.update(o).advances,"Wrong bonus advanced lightbulb wait");
    o.bonusMask = 1; expect(f.update(o).advances == 1,"Lightbulb did not advance");
    f = ready(43); o.dangerTicks = 30; expect(!f.update(o).advances,"Danger boundary advanced early");
    o.dangerTicks = 31; expect(f.update(o).advances == 1,"Danger threshold did not advance");
    f = ready(44); f.button(100); expect(f.state() == 45 && f.takeClearGame336(),"Continue did not expose immediate clear-game336 action");
    expect(!f.takeClearGame336(),"Clear-game336 action repeated");
    f = ready(45); o.gameOver305 = 1; o.gameOverAlpha = 50; expect(!f.update(o).advances,"GameOver alpha boundary advanced early");
    o.gameOverAlpha = 51; o.gameOver305 = 2; expect(!f.update(o).advances,"GameOver flag was not exact byte1");
    o.gameOver305 = 1; expect(f.update(o).advances == 1,"GameOver completion did not advance");
    f = ready(57); o.whirleyCount = 1; o.firstWhirleyY = 380; expect(!f.update(o).advances,"Whirley Y boundary advanced early");
    o.firstWhirleyY = 379; auto r = f.update(o); expect(r.advances == 1 && r.kroneyDuration == 100000,"Whirley arrival actions mismatch");
    f = ready(62); o.whirleyCount = 0; o.gridBottom = 351; r = f.update(o); expect(r.advances == 1 && r.gridY == -1,"Whirley hit/field movement mismatch");
    for (int phase : {54,103}) {
        f = ready(phase); o.game180 = 3; expect(!f.update(o).advances,"Game180 threshold advanced early");
        o.game180 = 4; expect(f.update(o).advances == 1,"Game180 threshold did not advance");
    }
    f = ready(72); o.remaining920 = 4; expect(!f.update(o).advances,"Mama wait advanced early");
    o.remaining920 = 3; expect(f.update(o).advances == 1,"Mama wait threshold mismatch");
    f = ready(74); o.remaining920 = 4; expect(!f.update(o).advances,"Mama second wait advanced at4");
    o.remaining920 = 5; expect(f.update(o).advances == 1,"Mama second wait threshold mismatch");
    f = ready(93); o.museumOpen = false; expect(!f.update(o).advances,"Museum open wait advanced early");
    o.museumOpen = true; expect(f.update(o).advances == 1,"Museum open did not advance");
    for (bool wait : {false,true}) {
        f = ready(98,wait); o.museumOpen = false;
        expect(f.update(o).advances == unsigned(wait),"Museum close wait ignored entry gate flag");
    }
}
}
int main()
{
    try { timers(); movement(); predicates(); std::cout << "Tutorial native delay, entry handshake, grid actions and wait predicates passed\n"; return 0; }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
