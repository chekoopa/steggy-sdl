#include "game_audio.h"
#include <SDL.h>
#include <SDL_mixer.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <chrono>
#include <atomic>
#include <algorithm>
#include <cmath>

namespace {
void expect(bool v, const char* message) { if (!v) { throw std::runtime_error(message); } }
struct Directory {
    std::filesystem::path path;
    explicit Directory(const std::filesystem::path& parent) : path(parent/("audio-test-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()))) { std::filesystem::create_directories(path/"sounds"); }
    ~Directory() { std::error_code e; std::filesystem::remove_all(path,e); }
};
void silentWave(const std::filesystem::path& path) {
    std::ofstream out(path,std::ios::binary);
    const auto word = [&](unsigned value, unsigned bytes) { for (unsigned i = 0; i < bytes; ++i) { out.put(char(value>>(8*i))); } };
    out.write("RIFF",4); word(16036,4); out.write("WAVEfmt ",8); word(16,4); word(1,2); word(1,2);
    word(8000,4); word(16000,4); word(2,2); word(16,2); out.write("data",4); word(16000,4);
    for (unsigned i = 0; i < 16000; ++i) { out.put(0); }
    expect(bool(out),"Could not write silent audio fixture");
}
struct OutputProbe {
    std::atomic<bool> nonzero{false};
    OutputProbe() { Mix_SetPostMix([](void* data, Uint8* bytes, int size) {
        for (int i = 0; i < size; ++i) { if (bytes[i]) { static_cast<OutputProbe*>(data)->nonzero = true; break; } }
    },this); }
    ~OutputProbe() { Mix_SetPostMix(nullptr,nullptr); }
};
}
int main(int argc, char** argv)
{
    try {
        expect(argc == 2 || argc == 3,"Expected build directory and optional original data");
        SDL_SetMainReady(); SDL_setenv("SDL_AUDIODRIVER","dummy",1);
        Directory directory(std::filesystem::u8path(argv[1]));
        for (const char* name : {"click.wav","cached_grind.wav","footfallrumble.wav","ticktock.wav"}) { silentWave(directory.path/"sounds"/name); }
        const ImageLoader resources(directory.path);
        {
            GameAudio audio(resources); expect(audio.available(),"Dummy audio device did not open");
            GameSettings settings; settings.musicVolume = .25; settings.soundVolume = .5; audio.volume(settings);
            expect(Mix_VolumeMusic(-1) == 32 && Mix_Volume(0,-1) == 64,"Independent music/effect volume differs");
            audio.sound("click"); expect(Mix_Playing(-1) == 1,"WAV effect did not play");
            audio.loop(SoundLoop::Grind,true); audio.loop(SoundLoop::Rumble,true);
            expect(Mix_Playing(0) && Mix_Playing(1),"Reserved loops or cached WAV fallback failed");
            audio.loop(SoundLoop::Grind,true); audio.pause(true);
            expect(Mix_Paused(0) && Mix_Paused(1),"Pause failed to stop active loop clocks");
            const int count = Mix_Playing(-1); audio.sound("ignored-during-pause");
            expect(Mix_Playing(-1) == count,"Paused gameplay accepted a new effect");
            audio.pause(false); expect(!Mix_Paused(0),"Loop did not resume");
            settings.musicVolume = settings.soundVolume = 0; audio.volume(settings);
            expect(Mix_VolumeMusic(-1) == 0 && Mix_Volume(1,-1) == 0,"Mute did not apply to current voices");
            audio.loop(SoundLoop::Grind,false); expect(!Mix_Playing(0) && Mix_Playing(1),"Stopping one loop stopped its neighbor");
            audio.loop(SoundLoop::TickTock,true);
            expect(Mix_Playing(2) && Mix_Playing(1),"TickTock did not use an independent reserved channel");
            audio.loop(SoundLoop::TickTock,false);
            expect(!Mix_Playing(2) && Mix_Playing(1),"Stopping TickTock stopped another loop");
            audio.music(MusicCue::Silent); expect(!Mix_Playing(-1),"Scene change leaked effect channels");
        }
        SDL_setenv("SDL_AUDIODRIVER","dynomite-test-unavailable",1);
        {
            GameAudio audio(resources); expect(!audio.available(),"Invalid driver unexpectedly opened audio");
            audio.sound("click"); audio.loop(SoundLoop::Grind,true); audio.music(MusicCue::Intro); audio.pause(true);
        }
        SDL_setenv("SDL_AUDIODRIVER","dummy",1);
        if (argc == 3) {
            const ImageLoader original(std::filesystem::u8path(argv[2])); GameAudio audio(original);
            expect(audio.available(),"Original-data audio device did not open");
            OutputProbe output;
            for (const auto cue : {MusicCue::Intro,MusicCue::Stomped,MusicCue::GameOver}) {
                output.nonzero = false;
                audio.music(cue);
                for (unsigned tick = 0; tick < 100; ++tick) { audio.update(); }
                SDL_Delay(100);
                expect(audio.musicPlaying(),"User IT file failed to decode");
                expect(audio.musicOrder() == (cue == MusicCue::Intro ? 22 : cue == MusicCue::GameOver ? 35 : 0),"IT player started at the wrong order");
                expect(output.nonzero,"IT callback produced no PCM output");
                audio.pause(true,false);
                audio.loop(SoundLoop::Grind,true);
                expect(Mix_Paused(0) && !Mix_PausedMusic(),"Gameplay pause did not separate effects from music");
                const double runningGain = audio.musicGain(cue);
                for (unsigned tick = 0; tick < 25; ++tick) { audio.update(); }
                expect(std::abs(audio.musicGain(cue)-std::min(1.,runningGain+.05)) < 1e-10,
                    "Gameplay pause stopped the music fade");
                output.nonzero = false; SDL_Delay(100);
                expect(output.nonzero,"Gameplay/modal pause silenced the IT stream");
                audio.loop(SoundLoop::Grind,false);
                audio.pause(true); expect(Mix_PausedMusic(),"IT music pause failed");
                const double gain = audio.musicGain(cue);
                for (unsigned tick = 0; tick < 50; ++tick) { audio.update(); }
                expect(audio.musicGain(cue) == gain,"Paused fade advanced");
                const int order = audio.musicOrder(); SDL_Delay(50); output.nonzero = false; SDL_Delay(100);
                expect(!output.nonzero,"Paused music continued producing PCM output");
                expect(audio.musicOrder() == order,"Paused IT module advanced"); audio.pause(false);
            }
            audio.music(MusicCue::Intro);
            expect(audio.musicStreams() == 2 && audio.musicGain(MusicCue::Intro) == 0 && audio.musicGain(MusicCue::GameOver) == 1,
                "Return to menu did not retain the outgoing IT stream");
            for (unsigned tick = 0; tick < 125; ++tick) { audio.update(); }
            expect(std::abs(audio.musicGain(MusicCue::Intro)-.25) < 1e-10 && std::abs(audio.musicGain(MusicCue::GameOver)-.5) < 1e-10,
                "Independent IT fade slopes differ");
            for (unsigned tick = 0; tick < 125; ++tick) { audio.update(); }
            expect(audio.musicStreams() == 1,"Faded-out IT stream remained active");
            audio.music(MusicCue::StompedReady);
            for (unsigned tick = 0; tick < 125; ++tick) { audio.update(); }
            expect(!audio.musicPlaying(),"Fresh game did not let menu music fade to silence");
            audio.sound("xgameover"); audio.loop(SoundLoop::Grind,true);
            audio.music(MusicCue::Stomped);
            expect(Mix_Playing(0) && Mix_Playing(-1) >= 2,"Starting music on the first shot stopped existing effects");
            audio.loop(SoundLoop::Grind,false); Mix_HaltChannel(-1);
            for (unsigned tick = 0; tick < 100; ++tick) { audio.update(); }
            GameSettings settings; settings.musicVolume = 0; audio.volume(settings);
            SDL_Delay(50); output.nonzero = false; SDL_Delay(100);
            expect(!output.nonzero && audio.musicPlaying(),"Music mute stopped playback or leaked PCM output");
            for (const auto* name : {"click","rubbershot","egglands","breakegg","explosion","warning","footfall","footlands","inchypop","xgameover",
                "popbonus","scoremultiplier","mama1","reward","xwelcometodynomite",
                "blastit","charge","kaboom","fireinthehole"}) { audio.sound(name); }
            expect(audio.loadedEffects() == 20,"User Ogg/WAV effects, including all four Tank voices, did not decode"); // Includes grind loaded before the first shot.
            audio.loop(SoundLoop::Grind,true); audio.loop(SoundLoop::Rumble,true);
            expect(Mix_Playing(0) && Mix_Playing(1),"User loop files did not decode");
            audio.music(MusicCue::Silent);
            settings.musicVolume = .85; audio.volume(settings);
            audio.music(MusicCue::GameStart);
            output.nonzero = false; SDL_Delay(100);
            expect(audio.musicOrder() == 41 && audio.musicGain(MusicCue::GameStart) == 1 && output.nonzero,
                "New-game jingle did not decode original Amazonas order 41 at full relative volume");
            audio.sound("kaboom"); audio.loop(SoundLoop::Grind,true);
            audio.music(MusicCue::Stomped);
            expect(Mix_Playing(0) && Mix_Playing(-1) >= 2 && audio.musicStreams() == 2,
                "First shot stopped the jingle or active effects");
            for (unsigned tick = 0; tick < 25; ++tick) { audio.update(); }
            expect(audio.musicGain(MusicCue::GameStart) == 1 && std::abs(audio.musicGain(MusicCue::Stomped)-.05) < 1e-10,
                "First-shot fade changed the jingle's relative volume");
            audio.music(MusicCue::TimeTrial);
            output.nonzero=false;SDL_Delay(100);
            expect(audio.musicOrder()==43 && audio.musicGain(MusicCue::TimeTrial)==0 &&
                std::abs(audio.musicGain(MusicCue::Stomped)-.05)<1e-10,
                "Time Trial did not use Amazonas order 43 as a separate song ID");
            for(unsigned tick=0;tick<25;++tick) { audio.update(); }
            expect(std::abs(audio.musicGain(MusicCue::TimeTrial)-.05)<1e-10,
                "Time Trial gameplay lost the native fade-in rate");
            audio.loop(SoundLoop::Grind,true);
            audio.sound("xgameover");
            audio.music(MusicCue::TimeTrialWin);
            expect(audio.musicGain(MusicCue::TimeTrialWin)==1 && Mix_Playing(0) && Mix_Playing(-1)>=2,
                "Time Trial win faded its own song or interrupted active effects");
            output.nonzero=false;SDL_Delay(100);
            expect(audio.musicOrder()==39 && output.nonzero,"Time Trial win did not decode Amazonas order 39");
            audio.music(MusicCue::StompedReady);
            for(unsigned tick=0;tick<250;++tick) { audio.update(); }
            expect(!audio.musicPlaying(),"Time Trial replay did not fade out the win song");
            audio.music(MusicCue::GameStart);audio.music(MusicCue::Endless);
            expect(audio.musicStreams()==2 && audio.musicGain(MusicCue::GameStart)==1,
                "Endless first shot stopped the separate jingle");
            for(unsigned tick=0;tick<25;++tick) { audio.update(); }
            output.nonzero=false;SDL_Delay(100);
            expect(audio.musicOrder()==71 && output.nonzero && std::abs(audio.musicGain(MusicCue::Endless)-.05)<1e-10,
                "Endless did not decode original Amazonas order71 with its native fade-in");
            audio.loop(SoundLoop::Grind,true);audio.loop(SoundLoop::TickTock,true);audio.sound("footlands");
            audio.music(MusicCue::GameOver);
            expect(audio.musicGain(MusicCue::Endless)==0 && audio.musicGain(MusicCue::GameOver)==1,
                "Endless loss retained the gameplay song");
            expect(Mix_Playing(0) && Mix_Playing(2) && Mix_Playing(-1)>=3,
                "GameOver music stopped the native field loops or footlands effect");
            audio.loop(SoundLoop::Grind,false);audio.loop(SoundLoop::TickTock,false);
            audio.loop(SoundLoop::TickTock,true);
            expect(Mix_Playing(2),"User TickTock did not decode on its own channel");
            audio.loop(SoundLoop::TickTock,false);
            for(const auto* name:{"aooga","whirleysiren","xwhirleyscoming1","xwhirleyscoming2","whirleyhit","xtimesrunningout"}) { audio.sound(name); }
            expect(audio.loadedEffects()==28,"Endless loop/alarm/hit user assets did not decode");
            audio.music(MusicCue::Silent);audio.music(MusicCue::GameStart);audio.music(MusicCue::Fossil);
            for(unsigned tick=0;tick<500;++tick) { audio.update(); }
            SDL_Delay(100);
            expect(audio.musicOrder()>=0 && audio.musicGain(MusicCue::Fossil)==1,
                "Fossil did not start native gameplay song0 at full faded gain");
            audio.music(MusicCue::FossilTail);SDL_Delay(100);
            expect(audio.musicOrder()==84 && audio.musicGain(MusicCue::FossilTail)==0 && audio.musicStreams()>=2,
                "Fossil did not prime a muted song4 at order84");
            audio.loop(SoundLoop::Grind,true);audio.pause(true);
            const int tailOrder=audio.musicOrder();
            audio.music(MusicCue::FossilMuseumOpen);
            expect(audio.musicOrder()==tailOrder && Mix_Playing(0),
                "Museum open replaced its retained IT cursor or stopped an effect");
            audio.pause(false);
            for(unsigned tick=0;tick<250;++tick) { audio.update(); }
            SDL_Delay(100);
            expect(audio.musicGain(MusicCue::Fossil)==0 && std::abs(audio.musicGain(MusicCue::FossilMuseumOpen)-.5)<1e-10,
                "Museum did not crossfade with native .004/.002 rates");
            audio.pause(true);audio.music(MusicCue::FossilMuseumClose);
            expect(audio.musicOrder()>=0 && audio.musicGain(MusicCue::FossilMuseumClose)==0 && Mix_Playing(0),
                "Museum close recreated the gameplay player instead of retaining its cursor");
            audio.pause(false);
            for(unsigned tick=0;tick<250;++tick) { audio.update(); }
            expect(std::abs(audio.musicGain(MusicCue::FossilMuseumClose)-.5)<1e-10 &&
                audio.musicGain(MusicCue::FossilTail)==0 && audio.musicStreams()>=2,
                "Museum close stopped the muted tail cursor");
            audio.pause(true);audio.music(MusicCue::FossilMuseumOpen);
            expect(audio.musicOrder()>=0,"Second Museum visit recreated its primed player");
            audio.pause(false);
            for(unsigned tick=0;tick<100;++tick) { audio.update(); }
            const auto runningFossil=audio.musicGain(MusicCue::Fossil);
            audio.music(MusicCue::FossilRex);
            expect(audio.musicGain(MusicCue::Fossil)==runningFossil && Mix_Playing(0),
                "Rex music fade changed gameplay gain or stopped an effect");
            for(unsigned tick=0;tick<51;++tick) { audio.update(); }
            expect(audio.musicGain(MusicCue::FossilRex)==0,"Rex did not fade song4 out");
            audio.music(MusicCue::FossilWin);SDL_Delay(100);
            expect(audio.musicOrder()==64 && audio.musicGain(MusicCue::FossilWin)==1 &&
                audio.musicGain(MusicCue::Fossil)==0 && Mix_Playing(0),
                "Fossil win did not restart song4 at order64 while retaining effects");
            audio.music(MusicCue::GameStart);audio.music(MusicCue::Fossil);audio.music(MusicCue::Stomped);
            audio.loop(SoundLoop::Grind,true);audio.loop(SoundLoop::Rumble,true);audio.sound("xgameover");audio.pause(true);
            const int effectChannels=Mix_Playing(-1);
            expect(effectChannels>=3,"Museum load fixture lacks independent effects and loops");
            audio.music(MusicCue::FossilMuseumLoad);
            expect(audio.musicStreams()==1 && audio.musicGain(MusicCue::FossilMuseumLoad)==0 &&
                audio.musicGain(MusicCue::Intro)==0 && audio.musicGain(MusicCue::Stomped)==0 &&
                audio.musicGain(MusicCue::Fossil)==0 && Mix_Playing(-1)==effectChannels &&
                Mix_Playing(0) && Mix_Playing(1) && Mix_Paused(0) && Mix_Paused(1),
                "Native Museum load retained another music player or interrupted paused effects/loops");
            audio.pause(false);SDL_Delay(100);
            expect(audio.musicOrder()==84,"Loaded Museum did not restart song4 at order84");
            for(unsigned tick=0;tick<250;++tick) { audio.update(); }
            expect(std::abs(audio.musicGain(MusicCue::FossilMuseumLoad)-.5)<1e-10 && audio.musicStreams()==1,
                "Loaded Museum started the absent gameplay song or used the wrong fade");
            audio.pause(true);audio.music(MusicCue::FossilMuseumClose);
            expect(audio.musicStreams()==2 && audio.musicGain(MusicCue::FossilMuseumClose)==0 && Mix_Playing(0) && Mix_Playing(1),
                "Loaded Museum close failed to create its absent gameplay player");
            audio.pause(false);SDL_Delay(100);
            expect(audio.musicOrder()==0,"Loaded Museum close resumed an old cursor instead of fallback order0");
            audio.music(MusicCue::FossilMuseumLoad);audio.music(MusicCue::FossilRex);audio.update();
            expect(audio.musicStreams()==0 && Mix_Playing(0) && Mix_Playing(1),
                "Loaded Rex failed to stop its zero-gain Museum song or stopped field loops");
            audio.loop(SoundLoop::Grind,false);
            audio.loop(SoundLoop::Rumble,false);
        }
        SDL_Quit(); std::cout << "Audio device, WAV/cache decode, loops, independent volume and pause passed\n";
        return 0;
    } catch (const std::exception& e) { std::cerr << e.what() << '\n'; SDL_Quit(); return 1; }
}
