#pragma once
#include "audio_sink.h"
#include "image_loader.h"
#include "game_settings.h"
#include <memory>

class GameAudio final : public AudioSink {
public:
    explicit GameAudio(const ImageLoader&, const GameSettings& = {});
    ~GameAudio();
    GameAudio(const GameAudio&) = delete;
    GameAudio& operator=(const GameAudio&) = delete;
    void sound(const char*) override;
    void loop(SoundLoop, bool) override;
    void music(MusicCue) override;
    void volume(const GameSettings&);
    void pause(bool);
    void pause(bool effectsPaused, bool musicPaused);
    void update(); // One 10 ms music tick; gameplay pause leaves music running.
    bool available() const;
    bool musicPlaying() const;
    int musicOrder() const;
    double musicGain(MusicCue) const;
    unsigned musicStreams() const;
    std::size_t loadedEffects() const;
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
