#pragma once
#include "audio_sink.h"
#include <array>
#include <algorithm>
#include <vector>

// Output clocks only; these do not consume RNG or enter a game snapshot.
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

class ComboAnnouncements {
public:
    bool request(unsigned rank) {
        if (rank < 1 || rank > 7 || terminalTicks_) { return false; }
        pending_.push_back({50,rank}); return true;
    }
    template<class Emit> void update(const Emit& emit) {
        if (terminalTicks_) { --terminalTicks_; }
        for (auto i = pending_.begin(); i != pending_.end();) {
            if (--i->ticks == 0) {
                const auto rank = i->rank;
                terminalTicks_ = rank == 7 ? 130 : 0; // 0x423250: sum of Dynamite mouth-frame durations.
                emit(rank); i = pending_.erase(i);
            } else { ++i; }
        }
    }
    static const char* sound(unsigned rank) {
        constexpr const char* names[] = {"xcombo","xsupercombo","xcambriancombo","xtriassiccombo",
            "xjurassiccombo","xcretaceouscombo","xdynamitecombo"};
        return names[rank-1];
    }
private:
    struct Pending { unsigned ticks, rank; };
    std::vector<Pending> pending_;
    unsigned terminalTicks_ = 0;
};
