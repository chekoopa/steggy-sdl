#pragma once
#include "audio_sink.h"
#include "inchy_announcer_state.h"
#include <array>
#include <algorithm>
#include <vector>

// Music output clocks do not consume RNG or enter a game snapshot.
class MusicFades {
public:
    struct Track { double gain = 0, step = 0; bool active = false; };
    static unsigned index(MusicCue cue) {
        switch(cue) {
        case MusicCue::Intro: case MusicCue::GameStart: return 0;
        case MusicCue::Stomped: return 1;
        case MusicCue::GameOver: return 2;
        case MusicCue::TimeTrial: case MusicCue::TimeTrialWin: case MusicCue::Endless: return 3;
        default: return 4;
        }
    }
    const Track& track(unsigned index) const { return tracks_.at(index); }
    void transition(MusicCue cue) {
        if (cue == MusicCue::Silent) { tracks_ = {}; gameStart_ = false; return; }
        if (cue != MusicCue::Intro && cue != MusicCue::Stomped && cue != MusicCue::GameOver &&
            cue != MusicCue::StompedReady && cue != MusicCue::GameStart && cue != MusicCue::TimeTrialWin && cue != MusicCue::TimeTrial && cue != MusicCue::Endless) { return; }
        // 0x4124F0 changes only song id 0. Existing fades on other song IDs
        // keep their rates; Intro/GameStart use a separate id for the same IT.
        if (cue == MusicCue::TimeTrialWin) { tracks_[index(cue)]={1,0,true};return; }
        const bool gameplay=cue==MusicCue::Stomped || cue==MusicCue::TimeTrial || cue==MusicCue::Endless;
        if(gameplay) { gameplayIndex_=index(cue); }
        for (unsigned i = 0; i < tracks_.size(); ++i) {
            // First-shot FadeIn affects the gameplay song, not the menu's
            // order-41 jingle. Its remaining progression belongs to the IT.
            if (i == index(MusicCue::Intro) && gameStart_ && gameplay) { continue; }
            if (tracks_[i].active) { tracks_[i].step = -.004; }
        }
        if (!gameplay) { gameStart_ = cue == MusicCue::GameStart; }
        if (cue == MusicCue::StompedReady) { return; }
        if (cue == MusicCue::GameStart) { tracks_[index(cue)] = {1,0,true}; return; }
        if (cue == MusicCue::GameOver) { tracks_[gameplayIndex_] = {}; }
        const double start = gameplay ? tracks_[index(cue)].gain : 0;
        tracks_[index(cue)] = cue == MusicCue::GameOver ? Track{1,0,true} : Track{start,.002,true};
    }
    void update() {
        for (auto& t : tracks_) {
            if (!t.active || !t.step) { continue; }
            t.gain = std::clamp(t.gain+t.step,0.,1.);
            if (t.gain == 0) { t = {}; }
            else if (t.gain == 1) { t.step = 0; }
        }
    }
private:
    std::array<Track,4> tracks_{};
    bool gameStart_ = false;
    unsigned gameplayIndex_ = 1;
};
