#include "audio_state.h"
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
    for (unsigned i = 0; i < 3; ++i) { expect(!fades.track(i).active,"Silent retained a music stream"); }
    fades.transition(MusicCue::Stomped);
    for (unsigned i = 0; i < 100; ++i) { fades.update(); }
    fades.transition(MusicCue::StompedReady);
    for (unsigned i = 0; i < 10; ++i) { fades.update(); }
    fades.transition(MusicCue::Stomped);
    expect(near(fades.track(1).gain,.16),"Restarting Stomped discarded the current relative volume");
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
}
int main() {
    try { testFades(); testCombos(); std::cout << "Music fade rates, crossfades and native combo queue rules passed\n"; }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
