#include "audio_state.h"
#include "inchy_intro_state.h"
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
void expect(bool v, const char* text) { if (!v) { throw std::runtime_error(text); } }
bool near(double a, double b) { return std::abs(a-b) < 1e-10; }
void testFades() {
    MusicFades fades;
    fades.transition(MusicCue::Intro);
    expect(fades.track(0).active && fades.track(0).gain == 0,"Intro did not start silent");
    for (unsigned i = 0; i < 499; ++i) { fades.update(); }
    expect(near(fades.track(0).gain,.998),"Fade-in rate differs from .002 per tick");
    fades.update(); expect(fades.track(0).gain == 1 && fades.track(0).step == 0,"Fade-in did not clamp at one");
    fades.transition(MusicCue::StompedReady);
    expect(!fades.track(1).active,"Entering a fresh game started music before shooting");
    for (unsigned i = 0; i < 125; ++i) { fades.update(); }
    expect(near(fades.track(0).gain,.5),"Menu fade-out rate differs from .004");
    fades.transition(MusicCue::Stomped);
    for (unsigned i = 0; i < 125; ++i) { fades.update(); }
    expect(!fades.track(0).active && near(fades.track(1).gain,.25),"Crossfade stopped its incoming or retained its outgoing track");
    fades.transition(MusicCue::GameOver);
    expect(!fades.track(1).active && fades.track(2).gain == 1,"Game Over did not stop Stomped and start at full relative volume");
    fades.transition(MusicCue::Intro);
    for (unsigned i = 0; i < 250; ++i) { fades.update(); }
    expect(!fades.track(2).active && near(fades.track(0).gain,.5),"Return-to-menu crossfade differs");
    fades.transition(MusicCue::Silent);
    for (unsigned i = 0; i < 4; ++i) { expect(!fades.track(i).active,"Silent retained a music stream"); }
    fades.transition(MusicCue::Stomped);
    for (unsigned i = 0; i < 100; ++i) { fades.update(); }
    fades.transition(MusicCue::StompedReady);
    for (unsigned i = 0; i < 10; ++i) { fades.update(); }
    fades.transition(MusicCue::Stomped);
    expect(near(fades.track(1).gain,.16),"Restarting Stomped discarded the current relative volume");
    fades.transition(MusicCue::Intro);
    for (unsigned i = 0; i < 100; ++i) { fades.update(); }
    fades.transition(MusicCue::GameStart);
    expect(fades.track(0).gain == 1 && fades.track(0).step == 0,"New-game PlayMusic did not reset the jingle to full relative volume");
    for (unsigned i = 0; i < 250; ++i) { fades.update(); }
    expect(fades.track(0).gain == 1 && !fades.track(1).active,"New-game jingle inherited the menu fade-out");
    fades.transition(MusicCue::Stomped);
    for (unsigned i = 0; i < 25; ++i) { fades.update(); }
    expect(fades.track(0).gain == 1 && near(fades.track(1).gain,.05),"First shot faded the jingle or skipped Stomped's fade-in");
    fades.transition(MusicCue::GameOver);
    for (unsigned i = 0; i < 250; ++i) { fades.update(); }
    expect(!fades.track(0).active,"Game Over retained the new-game jingle");
    fades.transition(MusicCue::StompedReady);
    expect(!fades.track(0).active,"Replay restarted the new-game jingle");
    fades.transition(MusicCue::GameStart);
    fades.transition(MusicCue::TimeTrial);
    fades.update();
    expect(fades.track(0).gain==1 && near(fades.track(3).gain,.002),
        "Time Trial first shot faded the separate jingle or skipped its own fade-in");
    const auto outgoing=fades.track(0);
    fades.transition(MusicCue::TimeTrialWin);
    expect(MusicFades::index(MusicCue::TimeTrialWin) == MusicFades::index(MusicCue::TimeTrial) &&
        fades.track(3).gain == 1 && fades.track(3).step == 0 &&
        fades.track(0).gain==outgoing.gain && fades.track(0).step==outgoing.step,
        "Time Trial win did not restart its own song while preserving other song IDs");
    fades.transition(MusicCue::StompedReady);
    for (unsigned i = 0; i < 250; ++i) { fades.update(); }
    expect(!fades.track(3).active,"Time Trial replay retained the finished song");
    fades.transition(MusicCue::Silent);fades.transition(MusicCue::GameStart);
    fades.transition(MusicCue::Endless);fades.update();
    expect(MusicFades::index(MusicCue::Endless)==MusicFades::index(MusicCue::TimeTrial) &&
        fades.track(0).gain==1 && near(fades.track(3).gain,.002),
        "Endless did not fade native song0 independently of the song2 jingle");
    fades.transition(MusicCue::GameOver);
    expect(!fades.track(3).active && fades.track(2).gain==1,
        "Endless loss did not stop its own song before starting GameOver");
}
void testFossilFades() {
    MusicFades fades;
    fades.transition(MusicCue::GameStart);fades.transition(MusicCue::Fossil);fades.transition(MusicCue::FossilTail);
    expect(MusicFades::index(MusicCue::Fossil)==3 && MusicFades::index(MusicCue::FossilTail)==2 &&
        fades.track(2).active && fades.track(2).gain==0 && fades.track(2).step==0,
        "Fossil did not prime a muted independent Museum song");
    for(unsigned tick=0;tick<500;++tick) { fades.update(); }
    expect(fades.track(0).gain==1 && fades.track(3).gain==1 && fades.track(2).active && fades.track(2).gain==0,
        "Fossil first-shot fade changed the jingle or stopped its muted tail");
    fades.transition(MusicCue::FossilMuseumOpen);
    for(unsigned tick=0;tick<250;++tick) { fades.update(); }
    expect(fades.track(3).active && fades.track(3).gain==0 && fades.track(3).step==0 &&
        near(fades.track(2).gain,.5) && fades.track(0).gain==1,
        "Museum fade stopped the gameplay cursor or changed another native song");
    fades.transition(MusicCue::FossilMuseumClose);
    expect(fades.track(3).gain==0 && near(fades.track(2).gain,.5),"Museum close reset the current relative gains");
    for(unsigned tick=0;tick<250;++tick) { fades.update(); }
    expect(near(fades.track(3).gain,.5) && fades.track(2).active && fades.track(2).gain==0 && fades.track(2).step==0,
        "Museum close stopped its muted tail or used the wrong resume rate");
    fades.transition(MusicCue::FossilMuseumOpen);
    for(unsigned tick=0;tick<100;++tick) { fades.update(); }
    const auto gameplay=fades.track(3),jingle=fades.track(0);
    fades.transition(MusicCue::FossilRex);
    expect(fades.track(3).gain==gameplay.gain && fades.track(3).step==gameplay.step &&
        fades.track(0).gain==jingle.gain && fades.track(0).step==jingle.step,
        "Rex fade changed an unrelated native song");
    for(unsigned tick=0;tick<51;++tick) { fades.update(); }
    expect(!fades.track(2).active,"Rex did not stop song4 after its .004 fade");
    fades.transition(MusicCue::FossilWin);
    expect(!fades.track(3).active && fades.track(2).gain==1 && fades.track(2).step==0 && fades.track(0).gain==1,
        "Fossil win did not stop gameplay and start its own song at full gain");
    fades.transition(MusicCue::Intro);
    for(unsigned tick=0;tick<250;++tick) { fades.update(); }
    expect(!fades.track(2).active,"Returning to Intro retained the Fossil win song");
    fades.transition(MusicCue::Silent);fades.transition(MusicCue::FossilMuseumClose);
    fades.update();fades.transition(MusicCue::GameOver);
    expect(!fades.track(3).active && fades.track(2).gain==1,
        "Restored Fossil music did not mark the native gameplay song for loss");
    fades.transition(MusicCue::GameStart);fades.transition(MusicCue::Stomped);
    for(unsigned tick=0;tick<100;++tick) { fades.update(); }
    fades.transition(MusicCue::FossilMuseumLoad);
    expect(MusicFades::index(MusicCue::FossilMuseumLoad)==2 && fades.track(2).active &&
        fades.track(2).gain==0 && fades.track(2).step==.002 && !fades.track(2).stopAtZero &&
        !fades.track(0).active && !fades.track(1).active && !fades.track(3).active,
        "Native Museum load did not reset all music before its muted song4 fade");
    for(unsigned tick=0;tick<250;++tick) { fades.update(); }
    expect(near(fades.track(2).gain,.5) && !fades.track(3).active,
        "Loaded Museum started the absent gameplay song or used the wrong fade");
    fades.transition(MusicCue::FossilMuseumClose);fades.update();
    expect(fades.track(3).active && near(fades.track(3).gain,.002) && near(fades.track(2).gain,.496),
        "Loaded Museum close did not start its missing gameplay song from zero");
    fades.transition(MusicCue::FossilMuseumLoad);fades.transition(MusicCue::FossilRex);fades.update();
    expect(!fades.track(2).active && !fades.track(3).active,
        "Loaded Rex failed to stop the restored zero-gain Museum song");
}
void testCombos() {
    ComboAnnouncements queue; std::vector<unsigned> played;
    const auto emit = [&](unsigned rank) { played.push_back(rank); };
    expect(!queue.request(0) && !queue.request(8),"Invalid combo rank accepted");
    queue.request(7);
    for (unsigned i = 0; i < 49; ++i) { queue.update(emit); }
    expect(played.empty(),"Combo played before its fifty-tick delay");
    queue.update(emit); expect(played == std::vector<unsigned>{7},"Dynamite voice was not dispatched");
    for (unsigned i = 0; i < 129; ++i) { expect(!queue.request(1),"Dynamite did not block a new announcement"); queue.update(emit); }
    expect(!queue.request(7),"Terminal voice stopped blocking before its mouth sequence ended");
    queue.update(emit); expect(queue.request(1) && queue.request(2),"Queue remained blocked after 130 ticks");
    for (unsigned i = 0; i < 50; ++i) { queue.update(emit); }
    expect(played == std::vector<unsigned>({7,1,2}),"Due announcements lost insertion order or invented preemption");
    queue = {}; played.clear(); queue.request(7);
    for (unsigned i = 0; i < 10; ++i) { queue.update(emit); }
    queue.request(1);
    for (unsigned i = 0; i < 50; ++i) { queue.update(emit); }
    expect(played == std::vector<unsigned>({7,1}),"Already queued combo was incorrectly discarded by Dynamite");
    expect(queue.request(3),"An older queued announcement did not replace the terminal mouth state");
}
void testInchyIntro() {
    expect(inchyIntroPose(InchyIntroKind::Welcome,124).body == 1 &&
        inchyIntroPose(InchyIntroKind::Welcome,125).body == 0,"Inchy body did not change on tick 125");
    constexpr int frames[] = {0,1,-1,3,0,2,0,3,1};
    constexpr unsigned durations[] = {5,8,5,10,10,10,10,10,10};
    unsigned tick = 175;
    expect(inchyIntroPose(InchyIntroKind::Welcome,174).mouth == -1,"Welcome mouth started early");
    for (unsigned i = 0; i < 9; ++i) {
        for (unsigned j = 0; j < durations[i]; ++j) {
            expect(inchyIntroPose(InchyIntroKind::Welcome,tick++).mouth == frames[i],"Welcome mouth frame or duration differs");
        }
    }
    expect(tick == 253 && inchyIntroPose(InchyIntroKind::Welcome,tick).mouth == -1,"Welcome mouth did not finish at tick 253");
    expect(inchyIntroPose(InchyIntroKind::GameOver,175).mouth == 2 &&
        inchyIntroPose(InchyIntroKind::GameOver,180).mouth == 1 &&
        inchyIntroPose(InchyIntroKind::GameOver,195).mouth == 3 &&
        inchyIntroPose(InchyIntroKind::GameOver,205).mouth == 0 &&
        inchyIntroPose(InchyIntroKind::GameOver,220).mouth == 2 &&
        inchyIntroPose(InchyIntroKind::GameOver,230).mouth == -1,"Game Over mouth boundaries differ");
    expect(inchyIntroPose(InchyIntroKind::Silent,175).mouth == -1 &&
        inchyIntroPose(InchyIntroKind::Silent,10000).body == 0,"Returning menu repeated its greeting");
}
void testSidebarInchy() {
    ComboAnnouncements actor; unsigned played = 0;
    const auto emit = [&](unsigned rank) { played = rank; };
    actor.show();
    for (unsigned i = 0; i < 99; ++i) { actor.update(emit); }
    expect(actor.body() == -1,"Sidebar Inchy appeared before its delay");
    actor.update(emit); expect(actor.body() == 0,"First Inchy entrance frame differs");
    for (unsigned i = 0; i < 3; ++i) { actor.update(emit); }
    expect(actor.body() == 1,"Second Inchy entrance frame differs");
    for (unsigned i = 0; i < 3; ++i) { actor.update(emit); }
    expect(actor.body() == 2,"Inchy did not finish its six-tick entrance");
    actor.request(1); for (unsigned i = 0; i < 50; ++i) { actor.update(emit); }
    expect(played == 1 && actor.caption() == 1 && actor.mouth() == 2,"Combo caption, voice and first mouth frame did not start together");
    for (unsigned i = 0; i < 15; ++i) { actor.update(emit); }
    expect(actor.mouth() == 0,"Combo mouth changed at the wrong boundary");
    for (unsigned i = 0; i < 20; ++i) { actor.update(emit); }
    expect(actor.mouth() == -1 && actor.caption() == 1,"Combo caption did not retain the native completion tick");
    actor.update(emit); expect(actor.caption() == 0,"Completed combo caption remained visible");
    actor.hide(); actor.update(emit); expect(actor.body() == 1,"Inchy hide did not begin with frame one");
    for (unsigned i = 0; i < 3; ++i) { actor.update(emit); }
    expect(actor.body() == 0,"Inchy hide skipped its second frame");
    for (unsigned i = 0; i < 3; ++i) { actor.update(emit); }
    expect(actor.body() == -1,"Inchy hide did not finish");
    constexpr unsigned durations[] = {35,100,105,120,115,130,130};
    for (unsigned rank = 1; rank <= 7; ++rank) {
        actor = {}; actor.show(0);
        for (unsigned i = 0; i < 7; ++i) { actor.update(emit); }
        actor.request(rank);
        for (unsigned i = 0; i < 50; ++i) { actor.update(emit); }
        for (unsigned i = 0; i < durations[rank-1]; ++i) {
            expect(actor.speaking() && actor.caption() == rank && actor.mouth() >= 0 && actor.mouth() <= 3,
                "Combo mouth ended before its native duration");
            actor.update(emit);
        }
        expect(!actor.speaking() && actor.mouth() == -1 && actor.caption() == rank,
            "Combo caption or mouth duration differs");
        actor.update(emit); expect(actor.caption() == 0,"Finished combo caption did not disappear");
    }
}
void testSidebarBlink() {
    ComboAnnouncements actor; unsigned draws = 0;
    const auto emit = [](unsigned) {};
    const auto next = [&] { ++draws; return 42u; };
    actor.enableBlink();
    for (unsigned i = 0; i < 50; ++i) { actor.update(emit,next); }
    expect(actor.body() == -1 && actor.blinkClock() == -50 && draws == 0,"Hidden blink timer crossed its first boundary early");
    actor.update(emit,next);
    expect(actor.blinkClock() == 292 && draws == 1,"Hidden sidebar did not consume its first MT draw on tick 51");
    actor.show(0);
    for (unsigned i = 0; i < 7; ++i) { actor.update(emit,next); }
    while (actor.blinkClock() > 30) { actor.update(emit,next); }
    for (int tick = 30; tick >= -50; --tick) {
        expect(actor.blinkClock() == tick && actor.blinking() == ((tick > 20 && tick < 30) || (tick > 0 && tick < 10)),
            "Sidebar blink differs at 30/29/21/20/10/9/1/0 boundaries");
        if (tick != -50) { actor.update(emit,next); }
    }
    expect(draws == 1,"Blink windows consumed extra random numbers");
    actor.update(emit,next); expect(draws == 2 && actor.blinkClock() == 292,"Next blink cycle did not consume exactly one MT draw");
}
}
int main() {
    try { testFades(); testFossilFades(); testCombos(); testInchyIntro(); testSidebarInchy(); testSidebarBlink(); std::cout << "Music fades, combo queue and both Inchy presenters passed\n"; }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
