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
    static unsigned index(MusicCue cue) { return unsigned(cue); }
    const Track& track(unsigned index) const { return tracks_.at(index); }
    void transition(MusicCue cue) {
        if (cue == MusicCue::Silent) { tracks_ = {}; return; }
        if (cue != MusicCue::Intro && cue != MusicCue::Stomped && cue != MusicCue::GameOver && cue != MusicCue::StompedReady) { return; }
        for (auto& t : tracks_) { if (t.active) { t.step = -.004; } }
        if (cue == MusicCue::StompedReady) { return; }
        if (cue == MusicCue::GameOver) { tracks_[index(MusicCue::Stomped)] = {}; }
        const double start = cue == MusicCue::Stomped ? tracks_[index(cue)].gain : 0;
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
    std::array<Track,3> tracks_{};
};
