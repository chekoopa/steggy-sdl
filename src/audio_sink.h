#pragma once

enum class MusicCue { Intro, Stomped, GameOver, StompedReady, Silent, GameStart, TimeTrialWin, TimeTrial, Endless };
enum class SoundLoop { Grind, Rumble, TickTock };

// Transient output only: never part of a game snapshot or a gameplay RNG stream.
struct AudioSink {
    virtual ~AudioSink() = default;
    virtual void sound(const char*) {}
    virtual void loop(SoundLoop, bool) {}
    virtual void music(MusicCue) {}
};
