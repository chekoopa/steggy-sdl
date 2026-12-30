#include "tutorial_session.h"
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
void expect(bool v, const char* message) { if (!v) { throw std::runtime_error(message); } }
std::vector<double> gameClocks(const EndlessRuntime& r)
{
    const auto& clock = r.kroney(); const auto& tank = r.tank(); const auto& feeder = r.shots().feeder();
    std::vector<double> result{double(r.ticks()),double(r.gameTime()),double(r.dangerTicks()),double(r.recoilY()),
        double(r.cachedBottom()),r.field().grid.originY,r.field().grid.lastRow,r.field().descent.rate(),double(r.field().descent.cooldown()),
        double(r.motion().phase()),double(r.motion().gameOverAlpha()),r.motion().impulse(),double(r.motion().entryTarget()),double(r.motion().ready()),
        double(clock.phase()),clock.frame(),clock.bodyY(),clock.sandFraction(),clock.remaining(),clock.duration(),
        double(clock.alertVisible()),double(clock.soundLoopDesired()),double(r.kroneyElapsedEvents()),
        double(tank.pose()),double(tank.eyes()),double(tank.mouth()),double(tank.wordFrame()),double(tank.idleTicks()),
        feeder.bodyOffset(),feeder.hidden(),double(feeder.alertVisible()),double(feeder.alertSound()),
        double(r.shots().acceptedClicks()),r.shots().loadedSpark(),double(r.activeChargeSwap()),double(r.bonusMask()),
        double(r.pendingBonus()),double(r.rewardsIssued()),double(r.babiesHatched())};
    for (const auto* egg : {&feeder.held(),&feeder.thrown()}) { result.push_back(double(bool(*egg))); if (*egg) {
        result.insert(result.end(),{(*egg)->x,(*egg)->y,(*egg)->spark,double((*egg)->egg.type),double((*egg)->egg.bonus)});
    } }
    for (const auto& egg : r.shots().flights()) { result.insert(result.end(),{egg.egg.x(),egg.egg.y(),egg.spark,double(egg.egg.state())}); }
    if (r.shots().loaded()) { result.insert(result.end(),{r.shots().loaded()->x(),r.shots().loaded()->y()}); }
    const auto recoil = r.shots().launcher().recoil();
    result.insert(result.end(),{recoil.first,recoil.second,double(r.shots().launcher().following()),double(r.shots().launcher().handFrame())});
    for (const auto& egg : r.fallingEggs()) { result.insert(result.end(),{egg.x(),egg.y(),egg.velocityY()}); }
    for (const auto& mark : r.field().hatchMarks.objects()) { result.push_back(double(mark.remaining)); }
    for (int col = 0; col < 15; ++col) { for (int row = 0; row < 100; ++row) {
        if (const auto* d = r.field().dynamites.at({col,row})) { result.insert(result.end(),{d->x,d->y,d->vx,d->vy,d->age,d->spark}); }
    } }
    for (const auto& icon : r.bonuses().collections()) { result.insert(result.end(),{icon.x,icon.y,icon.vx,icon.vy,double(icon.ticks)}); }
    for (const auto& effect : r.bonuses().effects()) {
        const auto xy = r.bonuses().orbitPosition(effect,r.bonusTarget().first,r.bonusTarget().second);
        result.insert(result.end(),{double(effect.remaining),double(effect.blinkTicks),double(effect.radius),double(xy.first),double(xy.second)});
    }
    for (const auto& baby : r.debris().hatchlings) { result.insert(result.end(),{baby.x,baby.y,baby.vy,double(baby.hold)}); }
    for (const auto& white : r.debris().whites) { result.insert(result.end(),{white.x,white.y,white.vx,white.vy}); }
    for (const auto& yolk : r.debris().yolks) { result.insert(result.end(),{yolk.x,yolk.y,yolk.vy}); }
    for (const auto& star : r.debris().stars) { result.insert(result.end(),{star.x,star.y,star.vx,star.vy}); }
    for (const auto& shell : r.shells()) { result.insert(result.end(),{shell.x,shell.y,shell.vx,shell.vy}); }
    for (const auto& boom : r.explosions()) { result.push_back(boom.phase); }
    for (const auto& dynamite : r.fallingDynamites()) { result.insert(result.end(),{dynamite.x,dynamite.y,dynamite.vy}); }
    for (const auto& bird : r.whirleys()) { result.insert(result.end(),{bird.x(),bird.y(),bird.vx(),bird.vy(),bird.maximumX(),bird.maximumY(),bird.frame(),double(bird.phase())}); }
    return result;
}
void waitStep(TutorialSession& s, int state, unsigned limit = 1000)
{
    if (state == 50) { state = 51; } // Replacement has no visible scene and advances in its entry tick.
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
    auto reference = s.runtime(); reference.update(); reference.resetForTutorialSection();
    s.update();
    expect(s.flow().enteredState() == 50 && s.flow().state() == 51 && !s.step() && s.runtime().sectionResetCount() == 1,
        "Endless link did not enter one real replacement and immediately queue scene51");
    expect(s.runtime().field().grid.cells == reference.field().grid.cells && s.runtime().randomPreview() == reference.randomPreview(),
        "Endless link restarted application RNG instead of continuing both streams through a new game");
    const EndlessRuntime reseeded(1,12345,true);
    expect(s.runtime().field().grid.cells != reseeded.field().grid.cells && s.runtime().randomPreview() != reseeded.randomPreview() &&
        s.runtime().aimAngle() == 0 && s.runtime().ticks() == 0 && s.runtime().gameTime() == 0 && s.runtime().shots().acceptedClicks() == 0 &&
        s.runtime().shots().loaded() && !s.runtime().shots().loaded()->bonus() && s.runtime().shots().feeder().held() &&
        !s.runtime().shots().feeder().held()->egg.bonus,"Endless replacement reseeded app RNG or retained old aim, charges or game counters");
    waitStep(s,51);
    expect(s.runtime().sectionResetCount() == 1 && s.runtime().pendingBonus() == 0 && s.runtime().kroney().duration() == 100000.f &&
        s.runtime().field().hatchPeriodTicks == 5000000 && s.runtime().shots().acceptedClicks() == 0,
        "Endless replacement repeated or retained an old game-owned reward/clock/click count");
    for (int link = 1001; link <= 1003; ++link) {
        TutorialSession unsupported; waitStep(unsupported,1); continueTo(unsupported,3);
        expect(unsupported.button(link),"Original mode link callback was rejected");
        unsupported.update();
        const int boundary = link == 1001 ? 66 : link == 1002 ? 79 : 99;
        expect(unsupported.unsupportedEntry() == boundary && unsupported.runtime().sectionResetCount() == 0,
            "Unsupported mode link fabricated a backend or reset the Endless game");
        const auto stopped = unsupported.runtime().ticks();
        for (int tick = 0; tick < 100; ++tick) { unsupported.update(); }
        expect(unsupported.runtime().ticks() == stopped && !unsupported.button(100),"Unsupported mode continued advancing simulation");
    }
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
    continueTo(s,25);
    expect(s.step()->x == 330 && s.step()->y == 130 && s.step()->width == 380 && s.step()->height == 135 &&
        s.step()->insetY == 35 && s.step()->target && s.step()->target->x == 415 && s.step()->target->y == 85,
        "Shaking-egg explanation geometry changed");
    expect((s.runtime().field().grid.cell(4,3)&0x1ff) == 0x103 && s.runtime().activeChargeSwap(),
        "Green lesson did not retain the actual baby flag or issue its charge swap");
    const auto& marks = s.runtime().field().hatchMarks.objects();
    expect(!marks.empty() && marks.back().cell.column == 4 && marks.back().cell.row == 3 && marks.back().remaining == 100000000,
        "Scripted baby marker did not retain its native lifetime");
    continueTo(s,26);
    expect(s.step()->insetY == 0 && !s.step()->target && !s.step()->waitForGame,"New scene retained the previous arrow/inset/wait flag");
    continueTo(s,27);
    expect(s.step()->waitForGame && !s.button(100) && s.runtime().field().grid.eggTypeLimit() == 2,
        "Green practical lesson did not apply native wait or future palette");
    for (int tick = 0; tick < 300 && (s.runtime().activeChargeSwap() || s.runtime().field().grid.originY < -11); ++tick) { s.update(); }
    expect(s.runtime().shots().loaded() && s.runtime().shots().loaded()->type() == 3 && !s.runtime().shots().loaded()->bonus(),
        "Green charge did not finish loading with its original bonus");
    s.runtime().aim(250,40); expect(bool(s.runtime().click().flightId),"Green baby demonstration could not launch");
    waitStep(s,28);
    expect(s.step()->waitForGame && !s.button(100) && s.step()->target && s.step()->target->x == 275 &&
        !s.runtime().debris().hatchlings.empty() && s.runtime().rewardsIssued() == 0,
        "Baby match did not enter the real reward lesson before its off-screen reward");
    for (int row = 0; row <= 2; ++row) { for (int column = 0; column < 15; ++column) {
        const auto color = s.runtime().field().grid.cell(column,row)&255;
        const bool present = (row%2 ? 16 : 0)+(column+1)*33 <= s.runtime().field().width;
        expect(present ? color == 1 || color == 2 : color == 0,"Reward lesson did not generate three native two-color rows");
    } }
    for (int tick = 0; tick < 1000 && !s.runtime().rewardsIssued(); ++tick) { s.update(); }
    expect(s.runtime().rewardsIssued() == 1 && s.runtime().debris().hatchlings.empty() &&
        s.flow().state() == 28 && s.runtime().pendingBonus() == 20,
        "Baby did not award a pending random bonus at its natural off-screen boundary");
    unsigned fired = 0;
    for (int tick = 0; tick < 1500 && s.flow().state() == 28; ++tick) {
        if (s.runtime().shots().loaded()) {
            s.runtime().aim(250,40);
            if (s.runtime().click().flightId) { ++fired; }
        }
        s.update();
    }
    expect(fired >= 1 && s.flow().state() == 29 && s.runtime().shots().loaded() && s.runtime().shots().loaded()->bonus() != 0,
        "Reward lesson did not wait for an actual bonus egg in the slingshot");
    const auto bonus = s.runtime().shots().loaded()->bonus();
    waitStep(s,29);
    expect(s.runtime().shots().loaded()->bonus() == bonus && s.runtime().gates().inputBlocked580 == 1 &&
        s.runtime().gates().aimOnly128 == 1 && !s.runtime().activeChargeSwap() && s.step()->x == 255 && s.step()->y == 305,
        "Bonus explanation changed the naturally loaded egg or left input enabled");
    continueTo(s,30);
    expect(s.runtime().shots().loaded()->bonus() == bonus && !s.runtime().click().accepted && !s.step()->waitForGame,
        "Bonus instructions replaced the loaded bonus or allowed firing");
    continueTo(s,31);
    expect(s.step()->x == 200 && s.step()->y == 150 && s.runtime().field().grid.eggTypeLimit() == 3 &&
        s.runtime().field().grid.lastRow == 9 && s.runtime().field().dynamites.count() == 0,
        "Bonus catalogue did not generate ten native rows and then clear their attachments");
    unsigned illustrated = 0;
    for (int row = 0; row < 100; ++row) { for (int column = 0; column < 15; ++column) {
        const auto word = s.runtime().field().grid.cell(column,row); const auto color = word&255;
        const bool present = row <= 9 && (row%2 ? 16 : 0)+(column+1)*33 <= s.runtime().field().width;
        expect(present ? color >= 1 && color <= 3 : color == 0,"Bonus catalogue generated cells outside native row geometry");
        unsigned expected = 0;
        if (column == 3 && row == 7) { expected = 1; }
        if (column == 1 && row == 5) { expected = 2; }
        if (column == 7 && row == 6) { expected = 5; }
        if (column == 5 && row == 4) { expected = 6; }
        if (column == 3 && row == 4) { expected = 7; }
        if (column == 6 && row == 2) { expected = 9; }
        expect(((word>>9)&15) == expected,"Bonus catalogue assigned an item to the wrong original cell");
        if (expected) { ++illustrated; }
    } }
    expect(illustrated == 6 && !s.runtime().click().accepted,"Bonus catalogue did not show all six items with blocked input");
    continueTo(s,32);
    expect(s.runtime().field().grid.eggTypeLimit() == 2 && s.step()->target && s.step()->target->x == 379 && s.step()->target->y == 227,
        "Lightbulb explanation did not restore the future palette or native arrow");
    continueTo(s,34);
    expect(s.step()->width == 320 && s.step()->height == 135 && s.step()->insetY == 35,"Raise explanation geometry changed");
    continueTo(s,36);
    expect(s.runtime().motion().ready() && s.runtime().motion().entryTarget() == -35,"Narrow explanation skipped native readiness commands");
    continueTo(s,38);
    expect(s.step()->width == 520 && s.step()->height == 110 && !s.step()->target && s.runtime().activeChargeSwap() &&
        s.runtime().motion().ready() && s.runtime().motion().entryTarget() == -35,
        "Duration explanation did not start its new forced Lightbulb charge through NextEgg");
    for (int tick = 0; tick < 150 && s.runtime().activeChargeSwap(); ++tick) { s.update(); }
    expect(s.runtime().shots().loaded() && s.runtime().shots().loaded()->type() == 2 && s.runtime().shots().loaded()->bonus() == 1 &&
        !s.runtime().click().accepted && s.runtime().bonusMask() == 0,
        "Duration explanation failed to load blue with Lightbulb or activated it before a real match");
    continueTo(s,39);
    expect(s.step()->waitForGame && !s.button(100) && s.runtime().shots().loaded()->type() == 2 &&
        s.runtime().shots().loaded()->bonus() == 1 && !s.runtime().activeChargeSwap(),
        "Lightbulb practical lesson changed its already prepared charge");
    for (int tick = 0; tick < 300 && s.runtime().field().grid.originY < -11; ++tick) { s.update(); }
    s.runtime().aim(250,40); expect(bool(s.runtime().click().flightId),"Lightbulb practical lesson could not fire its actual bonus egg");
    for (int tick = 0; tick < 200 && s.runtime().bonuses().collections().empty(); ++tick) { s.update(); }
    expect(s.runtime().bonuses().collections().size() == 1 && s.runtime().bonuses().collections().front().type == 1 &&
        s.runtime().bonuses().effects().empty() && s.runtime().bonusMask() == 0 && s.flow().state() == 39,
        "Real Lightbulb match did not create an in-transit collection before activation");
    const unsigned remaining = s.runtime().bonuses().collections().front().ticks;
    expect(remaining == 19,"Newly collected Lightbulb skipped its native immediate first update");
    const auto pausedTick = s.runtime().ticks(); s.setPaused(true);
    for (int tick = 0; tick < 30; ++tick) { s.update(); }
    expect(s.runtime().ticks() == pausedTick && s.runtime().bonuses().collections().front().ticks == remaining,
        "Modal pause advanced the collection clock");
    s.setPaused(false);
    for (unsigned tick = 0; tick < remaining; ++tick) {
        expect(s.flow().state() == 39 && s.runtime().bonusMask() == 0,"Lesson advanced while Lightbulb was still in transit"); s.update();
    }
    expect(s.runtime().bonuses().collections().empty() && s.runtime().bonuses().effects().size() == 1 &&
        s.runtime().bonusMask() == 0 && s.flow().state() == 39,"Collection arrival skipped the next active-update flag delay");
    s.update();
    expect(s.flow().state() == 40 && (s.runtime().bonusMask()&1) && s.runtime().bonuses().active(1),
        "Practical lesson did not advance on the actual active Lightbulb flag");
    waitStep(s,40);
    expect(s.step()->x == 400 && s.step()->y == 155 && s.step()->width == 320 && s.step()->height == 140 &&
        s.step()->insetY == 30 && s.step()->target && s.step()->target->x == 563 && !s.runtime().click().accepted,
        "Kroney orbit explanation geometry or input block changed");
    continueTo(s,41);
    expect(s.step()->insetY == 30 && s.step()->height == 140 && s.runtime().field().grid.eggTypeLimit() == 4 &&
        s.runtime().field().grid.lastRow == 9 && s.runtime().field().dynamites.count() > 0,
        "Losing-game explanation did not generate nine-color rows before restoring the four-color queue");
    for (int row = 0; row <= 9; ++row) { for (int column = 0; column < 15; ++column) {
        const auto color = s.runtime().field().grid.cell(column,row)&255;
        const bool present = (row%2 ? 16 : 0)+(column+1)*33 <= s.runtime().field().width;
        expect(present ? color >= 1 && color <= 9 : color == 0,"Losing-game grid differs from native row geometry/palette");
    } }
    continueTo(s,42);
    expect(s.step()->target && s.step()->target->x == 405 && s.step()->target->y == 388 && s.step()->height == 180,
        "Warning-line explanation geometry changed");
    continueTo(s,43);
    expect(s.step()->waitForGame && !s.button(100) && s.step()->y == 180,"Warning-line practical lesson exposed Continue");
    unsigned dangerShots = 0;
    for (int tick = 0; tick < 20000 && s.flow().state() == 43; ++tick) {
        if (s.runtime().shots().loaded() && s.runtime().shots().flights().empty()) {
            s.runtime().aim(250,40); if (s.runtime().click().flightId) { ++dangerShots; }
        }
        s.update();
    }
    expect(dangerShots > 0 && s.flow().state() == 44 && s.runtime().dangerTicks() > 30 &&
        s.runtime().motion().phase() == EndlessMotion::Phase::Playing,"Actual shots did not reach the warning-line lesson naturally");
    waitStep(s,44);
    expect(s.runtime().scriptGates().countdown336 == 1 && s.runtime().scriptGates().inputBlocked580 == 0 &&
        s.runtime().scriptGates().aimOnly128 == 0 && !s.paused(),"Warning explanation did not apply native game-only freeze");
    const auto frozen = gameClocks(s.runtime()); const auto frozenRandom = s.runtime().randomPreview();
    const auto frozenCells = s.runtime().field().grid.cells; const auto frozenTail = s.runtime().field().grid.serializedTail;
    for (int tick = 0; tick < 400; ++tick) { s.update(); }
    expect(gameClocks(s.runtime()) == frozen && s.runtime().randomPreview() == frozenRandom &&
        s.runtime().field().grid.cells == frozenCells && s.runtime().field().grid.serializedTail == frozenTail &&
        s.step() && s.step()->state == 44,"Game-only freeze advanced danger, MT, actor/effect clocks or grid");
    const std::string warning = s.step()->messageKey;
    expect(s.button(100) && s.runtime().scriptGates().countdown336 == 0 && s.flow().entryDelay() == 25,
        "Continue44 did not clear game336 immediately during the callback");
    const auto resumedTick = s.runtime().ticks(); s.update();
    expect(s.runtime().ticks() == resumedTick+1 && s.flow().entryDelay() == 24,"Game or Tutor stayed frozen after Continue44");
    waitStep(s,45);
    expect(s.step()->x == -5000 && s.step()->y == 200 && s.step()->width == 420 && s.step()->height == 150 &&
        s.step()->waitForGame && warning == s.step()->messageKey && !s.button(100),
        "Off-screen loss sequence replaced the retained warning text or exposed Continue");
    bool crushing = false, fading = false;
    for (int tick = 0; tick < 1000 && (!s.step() || s.step()->state != 46); ++tick) {
        crushing = crushing || s.runtime().motion().phase() == EndlessMotion::Phase::Crushing;
        fading = fading || (s.runtime().motion().phase() == EndlessMotion::Phase::GameOver && s.runtime().motion().gameOverAlpha() <= 50);
        if (s.runtime().motion().phase() != EndlessMotion::Phase::GameOver || s.runtime().motion().gameOverAlpha() <= 50) {
            expect(s.flow().state() == 45,"Loss sequence advanced before natural Game Over alpha exceeded 50");
        }
        s.update();
    }
    expect(crushing && fading && s.step() && s.step()->state == 46 && s.runtime().motion().phase() == EndlessMotion::Phase::GameOver &&
        s.runtime().motion().gameOverAlpha() > 50 && s.runtime().scriptGates().countdown336 == 1,
        "Loss sequence did not naturally crush, fade and freeze on OUCH");
    const auto ended = gameClocks(s.runtime()); const auto endedRandom = s.runtime().randomPreview();
    const auto endedCells = s.runtime().field().grid.cells;
    for (int tick = 0; tick < 80; ++tick) { s.update(); }
    continueTo(s,47);
    expect(s.step()->x == 30 && s.step()->insetX == 50 && s.step()->width == 470 && s.step()->target && s.step()->target->x == 45,
        "Save-game explanation geometry changed");
    continueTo(s,48); continueTo(s,49);
    for (int tick = 0; tick < 80; ++tick) { s.update(); }
    expect(gameClocks(s.runtime()) == ended && s.runtime().randomPreview() == endedRandom && s.runtime().field().grid.cells == endedCells &&
        s.runtime().scriptGates().countdown336 == 1,"Tutor46..49 failed to advance independently of the frozen game");
    auto replacement = s.runtime(); replacement.resetForTutorialSection();
    expect(s.button(100),"Could not continue to the real Endless section");
    for (int tick = 0; tick < 3 && s.runtime().sectionResetCount() == 0; ++tick) { s.update(); }
    expect(s.flow().enteredState() == 50 && s.flow().state() == 51 && s.runtime().sectionResetCount() == 1 && !s.step(),
        "Completed basics did not replace the game exactly once in native scene50");
    expect(s.runtime().field().grid.cells == replacement.field().grid.cells && s.runtime().randomPreview() == replacement.randomPreview() &&
        s.runtime().motion().phase() == EndlessMotion::Phase::Playing && s.runtime().dangerTicks() == 0 && s.runtime().gameTime() == 0,
        "Endless section did not preserve app RNG while clearing the previous lost game");
    waitStep(s,51);
    expect(s.step()->y == 200 && s.step()->height == 150 && s.runtime().scriptGates().inputBlocked580 == 1 &&
        s.runtime().scriptGates().aimOnly128 == 1 && s.runtime().scriptGates().countdown336 == 0,"Section introduction gates or geometry changed");
    continueTo(s,52); expect(s.step()->y == 180 && s.step()->height == 150,"Endless heading followed the wrong shared Resize label");
    continueTo(s,53);
    expect(s.step()->y == 200 && s.step()->height == 175 && s.step()->insetY == 25 && s.step()->target && s.step()->target->x == 395,
        "Descending-wall explanation followed the wrong shared Resize label");
    continueTo(s,54);
    expect(s.step()->waitForGame && !s.button(100) && s.step()->y == 40 && s.runtime().scriptGates().inputBlocked580 == 0,
        "Endless practical lesson did not expose actual firing");
    for (int tick = 0; tick < 500 && s.flow().state() == 54; ++tick) {
        if (s.runtime().shots().loaded()) { s.runtime().aim(250,40); s.runtime().click(); }
        s.update();
    }
    expect(s.flow().state() == 55 && s.runtime().shots().acceptedClicks() > 3,"Endless practical lesson did not advance after four real clicks");
    waitStep(s,55); continueTo(s,56);
    expect(s.step()->x == 400 && s.step()->y == 170 && s.step()->insetY == 25 && s.step()->target && s.step()->target->x == 569,
        "Hourglass explanation geometry changed");
    continueTo(s,57);
    expect(s.step()->waitForGame && !s.button(100) && s.runtime().kroney().duration() == 10.f &&
        s.runtime().scriptGates().inputBlocked580 == 1 && s.runtime().scriptGates().countdown336 == 0,
        "Whirley observation lesson did not accelerate Kroney while blocking shots");
    for (int tick = 0; tick < 2000 && s.flow().state() == 57; ++tick) {
        if (s.runtime().whirleys().empty() || s.runtime().whirleys().front().y() >= 380) {
            expect(s.flow().state() == 57,"Whirley lesson advanced before a real carrier reached Y<380");
        }
        s.update();
    }
    expect(s.flow().state() == 58 && !s.runtime().whirleys().empty() && s.runtime().whirleys().front().y() < 380 &&
        s.runtime().kroney().duration() == 100000.f,"Real Kroney elapsed event did not produce the observed Whirley");
    waitStep(s,58);
    const auto& carrier = s.runtime().whirleys().front();
    expect(s.step()->x == int(carrier.x()) && s.step()->y == int(double(carrier.y())-110) && s.step()->width == 330 && s.step()->height == 130 &&
        s.step()->target && s.step()->target->x == int(double(carrier.x())+150) && s.step()->target->y == int(carrier.y()),
        "Whirley introduction confused its local panel X with its global arrow target");
    const auto carrierClocks = gameClocks(s.runtime()); const auto carrierRandom = s.runtime().randomPreview();
    expect(s.runtime().scriptGates().countdown336 == 1,"Whirley introduction did not freeze the actual game");
    expect(s.button(100) && s.runtime().scriptGates().countdown336 == 1,"Continue58 incorrectly copied Continue44's immediate unfreeze");
    waitStep(s,59); continueTo(s,60); continueTo(s,61);
    expect(gameClocks(s.runtime()) == carrierClocks && s.runtime().randomPreview() == carrierRandom,"Whirley explanation scenes advanced their frozen carrier or game clocks");
    continueTo(s,62);
    expect(s.step()->waitForGame && !s.button(100) && s.runtime().scriptGates().countdown336 == 0 &&
        s.runtime().scriptGates().inputBlocked580 == 0 && s.runtime().whirleys().front().vx() == 0 && s.runtime().whirleys().front().vy() == 0 &&
        s.runtime().whirleys().front().maximumX() == 0 && s.runtime().whirleys().front().maximumY() == 0,
        "Stopped-carrier lesson did not zero all four native motion fields and resume the game");
    const auto stoppedX = s.runtime().whirleys().front().x(), stoppedY = s.runtime().whirleys().front().y();
    for (int tick = 0; tick < 12; ++tick) { s.update(); }
    expect(s.runtime().whirleys().front().x() == stoppedX && s.runtime().whirleys().front().y() == stoppedY,
        "Stopped carrier moved before a real shot");
    unsigned carrierShots = 0;
    for (int tick = 0; tick < 1500 && !s.runtime().whirleysShot(); ++tick) {
        if (s.runtime().shots().loaded() && s.runtime().shots().flights().empty()) {
            const auto carry = s.runtime().whirleys().front().carryCenter();
            s.runtime().aim(carry.x,carry.y); if (s.runtime().click().flightId) { ++carrierShots; }
        }
        s.update();
    }
    expect(carrierShots > 0 && s.runtime().whirleysShot() == 1 && !s.runtime().whirleys().empty() &&
        s.runtime().whirleys().front().phase() == Whirley::Phase::Shot && s.flow().state() == 62,
        "Ordinary projectile did not hit the real carried-egg rectangle or lesson skipped departure");
    for (int tick = 0; tick < 200 && !s.runtime().whirleys().empty(); ++tick) {
        expect(s.flow().state() == 62,"Whirley lesson advanced while the shot carrier was still in its native list"); s.update();
    }
    expect(s.runtime().whirleys().empty() && s.flow().state() == 63,"Whirley lesson did not wait for complete off-screen departure");
    waitStep(s,63); const auto afterCarrier = gameClocks(s.runtime()); const auto afterCarrierRandom = s.runtime().randomPreview();
    continueTo(s,64); continueTo(s,65);
    expect(s.runtime().sectionResetCount() == 1 && s.step()->y == 180 && s.step()->height == 130 &&
        gameClocks(s.runtime()) == afterCarrier && s.runtime().randomPreview() == afterCarrierRandom && s.runtime().scriptGates().countdown336 == 1,
        "Endless conclusion repeated reset or advanced the frozen game");
    expect(s.button(100),"Could not reach supported-prefix boundary");
    for (int tick = 0; tick < 30 && !s.unsupportedEntry(); ++tick) { s.update(); }
    expect(s.unsupportedEntry() == 66 && s.flow().enteredState() == 65,"Unsupported Stomped-mode replacement was faked");
    const auto ticks = s.runtime().ticks(); const auto cells = s.runtime().field().grid.cells;
    for (int tick = 0; tick < 50; ++tick) { s.update(); }
    expect(s.runtime().ticks() == ticks && s.runtime().field().grid.cells == cells,"Boundary did not freeze the verified prefix");
}
}
int main()
{
    try { introAndPause(); practicalLessons(); std::cout << "Tutorial session native practical lessons, natural Game Over, game-only freeze, live Tutor, pause and support boundary passed\n"; return 0; }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
