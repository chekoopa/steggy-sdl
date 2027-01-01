#pragma once
#include "audio_sink.h"
#include "inchy_announcer_state.h"
#include <array>
#include <algorithm>
#include <vector>

// Music output clocks do not consume RNG or enter a game snapshot.
class MusicFades {
public:
    struct Track { double gain = 0, step = 0; bool active = false, stopAtZero = true; };
    static unsigned index(MusicCue cue) {
        switch(cue) {
        case MusicCue::Intro: case MusicCue::GameStart: return 0;
        case MusicCue::Stomped: return 1;
        case MusicCue::GameOver: case MusicCue::FossilTail: case MusicCue::FossilMuseumOpen:
        case MusicCue::FossilRex: case MusicCue::FossilWin: case MusicCue::FossilMuseumLoad: return 2;
        case MusicCue::TimeTrial: case MusicCue::TimeTrialWin: case MusicCue::Endless:
        case MusicCue::Fossil: case MusicCue::FossilMuseumClose: return 3;
        default: return 4;
        }
    }
    const Track& track(unsigned index) const { return tracks_.at(index); }
    void transition(MusicCue cue) {
        if (cue == MusicCue::Silent) { tracks_ = {}; gameStart_ = false; return; }
        if(cue == MusicCue::FossilMuseumLoad) {
            // 0x40AC8C stops all music before restoring the Museum song.
            tracks_={};gameStart_=false;gameplayIndex_=3;
            tracks_[2]={0,.002,true,false};return;
        }
        if(cue == MusicCue::FossilTail || cue == MusicCue::FossilMuseumOpen || cue == MusicCue::FossilMuseumClose ||
            cue == MusicCue::FossilRex || cue == MusicCue::FossilWin) { gameplayIndex_=3; }
        // Fossil uses native song0 for gameplay and song4 for its primed
        // Museum tail. FadeOut(stop=false) keeps the silent cursor running.
        if(cue == MusicCue::FossilTail) { tracks_[2]={0,0,true,false};return; }
        if(cue == MusicCue::FossilMuseumOpen || cue == MusicCue::FossilMuseumClose) {
            const unsigned incoming=cue == MusicCue::FossilMuseumOpen ? 2 : 3;
            const unsigned outgoing=incoming == 2 ? 3 : 2;
            if(tracks_[outgoing].active) { tracks_[outgoing].step=-.004;tracks_[outgoing].stopAtZero=false; }
            tracks_[incoming]={tracks_[incoming].gain,.002,true,false};return;
        }
        if(cue == MusicCue::FossilRex) {
            if(tracks_[2].active) { tracks_[2].step=-.004;tracks_[2].stopAtZero=true; }
            return;
        }
        if(cue == MusicCue::FossilWin) { tracks_[3]={};tracks_[2]={1,0,true};return; }
        if (cue != MusicCue::Intro && cue != MusicCue::Stomped && cue != MusicCue::GameOver &&
            cue != MusicCue::StompedReady && cue != MusicCue::GameStart && cue != MusicCue::TimeTrialWin &&
            cue != MusicCue::TimeTrial && cue != MusicCue::Endless && cue != MusicCue::Fossil) { return; }
        // 0x4124F0 changes only song id 0. Existing fades on other song IDs
        // keep their rates; Intro/GameStart use a separate id for the same IT.
        if (cue == MusicCue::TimeTrialWin) { tracks_[index(cue)]={1,0,true};return; }
        const bool gameplay=cue==MusicCue::Stomped || cue==MusicCue::TimeTrial || cue==MusicCue::Endless || cue==MusicCue::Fossil;
        if(gameplay) { gameplayIndex_=index(cue); }
        for (unsigned i = 0; i < tracks_.size(); ++i) {
            // First-shot FadeIn affects the gameplay song, not the menu's
            // order-41 jingle. Its remaining progression belongs to the IT.
            if (i == index(MusicCue::Intro) && gameStart_ && gameplay) { continue; }
            if (tracks_[i].active) { tracks_[i].step = -.004;tracks_[i].stopAtZero=true; }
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
            if (t.gain == 0) { if(t.stopAtZero) { t={}; }else { t.step=0; } }
            else if (t.gain == 1) { t.step = 0; }
        }
    }
private:
    std::array<Track,4> tracks_{};
    bool gameStart_ = false;
    unsigned gameplayIndex_ = 1;
};
