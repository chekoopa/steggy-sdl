#include "game_audio.h"
#include "audio_state.h"
#include <SDL.h>
#include <SDL_mixer.h>
#include <xmp.h>
#include <atomic>
#include <algorithm>
#include <array>
#include <map>
#include <iostream>
#include <cmath>

struct GameAudio::Impl {
    const ImageLoader& resources;
    bool initialized = false, device = false, mixerInitialized = false;
    std::atomic<bool> effectsPaused{false};
    std::atomic<bool> musicPaused{false};
    std::atomic<int> musicVolume{MIX_MAX_VOLUME};
    std::map<std::string,Mix_Chunk*> chunks;
    struct Player {
        xmp_context context = nullptr;
        bool loaded = false, started = false;
        std::atomic<bool> enabled{false}, finished{false};
        std::atomic<double> gain{0};
        std::atomic<int> order{-1};
        ~Player() {
            if (started) { xmp_end_player(context); }
            if (loaded) { xmp_release_module(context); }
            if (context) { xmp_free_context(context); }
        }
    };
    std::array<std::unique_ptr<Player>,4> players;
    MusicFades fades;
    MusicCue cue = MusicCue::Silent;
    std::array<bool,3> loops{};
    explicit Impl(const ImageLoader& r) : resources(r) {}
    ~Impl() {
        if (device) { stopMusic(); Mix_HaltChannel(-1); }
        for (auto& [name,chunk] : chunks) { Mix_FreeChunk(chunk); }
        if (device) { Mix_CloseAudio(); }
        if (mixerInitialized) { Mix_Quit(); }
        if (initialized) { SDL_QuitSubSystem(SDL_INIT_AUDIO); }
    }
    void stopMusic() {
        // Hook replacement takes the mixer's device lock. After detaching, the
        // audio thread can no longer access the old libxmp context.
        Mix_HookMusic(nullptr,nullptr);
        for (auto& player : players) { player.reset(); }
        fades.transition(MusicCue::Silent); cue = MusicCue::Silent;
    }
    void publishFades() {
        for (unsigned i = 0; i < players.size(); ++i) {
            if (auto* p = players[i].get()) {
                p->gain = fades.track(i).gain;
                p->enabled = fades.track(i).active && !p->finished;
            }
        }
    }
    static void SDLCALL renderMusic(void* userdata, Uint8* stream, int length) {
        auto& self = *static_cast<Impl*>(userdata);
        SDL_memset(stream,0,length);
        if (self.musicPaused) { return; }
        std::array<Sint16,4096> pcm{};
        for (const auto& owned : self.players) {
            if (!owned || !owned->enabled) { continue; }
            auto& player = *owned;
            auto* destination = stream;
            int remaining = length;
            const int volume = int(std::lround(player.gain.load()*self.musicVolume.load()));
            while (remaining > 0) {
                const int size = std::min(remaining,int(sizeof(pcm)));
                const int result = xmp_play_buffer(player.context,pcm.data(),size,0);
                SDL_MixAudioFormat(destination,reinterpret_cast<const Uint8*>(pcm.data()),AUDIO_S16SYS,size,volume);
                xmp_frame_info frame{}; xmp_get_frame_info(player.context,&frame); player.order = frame.pos;
                if (result != 0) { player.finished = true; player.enabled = false; break; }
                destination += size; remaining -= size;
            }
        }
    }
    Mix_Chunk* chunk(const std::string& name) {
        const auto found = chunks.find(name); if (found != chunks.end()) { return found->second; }
        Mix_Chunk* result = nullptr;
        for (const auto& file : {"sounds/"+name+".ogg","sounds/"+name+".wav","sounds/cached_"+name+".wav"}) {
            try {
                const auto bytes = resources.readBinary(file,32*1024*1024);
                result = Mix_LoadWAV_RW(SDL_RWFromConstMem(bytes.data(),int(bytes.size())),1);
                if (result) { break; }
            } catch (const std::exception&) {}
        }
        if (!result) { std::cerr << "Audio effect unavailable: " << name << '\n'; }
        chunks.emplace(name,result); return result;
    }
};
GameAudio::GameAudio(const ImageLoader& resources, const GameSettings& settings) : impl_(std::make_unique<Impl>(resources))
{
    if (!(SDL_WasInit(SDL_INIT_AUDIO)&SDL_INIT_AUDIO)) {
        if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) { std::cerr << "Audio unavailable: " << SDL_GetError() << '\n'; return; }
        impl_->initialized = true;
    }
    Mix_Init(MIX_INIT_OGG); impl_->mixerInitialized = true;
    if (Mix_OpenAudioDevice(48000,AUDIO_S16SYS,2,1024,nullptr,0) != 0) { std::cerr << "Audio unavailable: " << Mix_GetError() << '\n'; return; }
    impl_->device = true; Mix_AllocateChannels(32); Mix_ReserveChannels(3); volume(settings);
}
GameAudio::~GameAudio() = default;
bool GameAudio::available() const { return impl_->device; }
bool GameAudio::musicPlaying() const { return musicStreams() != 0; }
unsigned GameAudio::musicStreams() const {
    unsigned count = 0; for (const auto& p : impl_->players) { if (p && p->enabled) { ++count; } } return count;
}
int GameAudio::musicOrder() const {
    const auto i = MusicFades::index(impl_->cue);
    return i < impl_->players.size() && impl_->players[i] ? impl_->players[i]->order.load() : -1;
}
double GameAudio::musicGain(MusicCue cue) const {
    const auto i = MusicFades::index(cue); return i < impl_->players.size() ? impl_->fades.track(i).gain : 0;
}
void GameAudio::update() {
    if (!available() || impl_->musicPaused) { return; }
    impl_->fades.update(); impl_->publishFades();
}
std::size_t GameAudio::loadedEffects() const
{
    std::size_t count = 0; for (const auto& entry : impl_->chunks) { if (entry.second) { ++count; } } return count;
}
void GameAudio::volume(const GameSettings& settings)
{
    validateGameSettings(settings); if (!available()) { return; }
    Mix_VolumeMusic(int(std::lround(settings.musicVolume*MIX_MAX_VOLUME)));
    impl_->musicVolume = int(std::lround(settings.musicVolume*MIX_MAX_VOLUME));
    Mix_Volume(-1,int(std::lround(settings.soundVolume*MIX_MAX_VOLUME)));
}
void GameAudio::pause(bool value)
{
    pause(value,value);
}
void GameAudio::pause(bool effectsPaused, bool musicPaused)
{
    if (!available()) { return; }
    if (impl_->musicPaused.exchange(musicPaused) != musicPaused) {
        if (musicPaused) { Mix_PauseMusic(); } else { Mix_ResumeMusic(); }
    }
    if (impl_->effectsPaused.exchange(effectsPaused) != effectsPaused) {
        if (effectsPaused) { Mix_Pause(-1); } else { Mix_Resume(-1); }
    }
}
void GameAudio::sound(const char* name)
{
    if (!available() || (impl_->effectsPaused && std::string(name) != "click")) { return; }
    if (auto* chunk = impl_->chunk(name)) { Mix_PlayChannel(-1,chunk,0); }
}
void GameAudio::loop(SoundLoop which, bool enabled)
{
    if (!available()) { return; }
    const auto index = unsigned(which); if (index >= impl_->loops.size() || impl_->loops[index] == enabled) { return; }
    impl_->loops[index] = enabled;
    if (!enabled) { Mix_HaltChannel(int(index)); return; }
    constexpr const char* names[]={"grind","footfallrumble","ticktock"};
    if (auto* chunk = impl_->chunk(names[index])) {
        Mix_PlayChannel(int(index),chunk,-1); if (impl_->effectsPaused) { Mix_Pause(int(index)); }
    }
}
void GameAudio::music(MusicCue cue)
{
    if (!available()) { return; }
    if (cue == MusicCue::Silent) { impl_->stopMusic(); Mix_HaltChannel(-1); impl_->loops.fill(false); return; }
    const bool fossil=cue==MusicCue::Fossil || cue==MusicCue::FossilTail || cue==MusicCue::FossilMuseumOpen ||
        cue==MusicCue::FossilMuseumClose || cue==MusicCue::FossilRex || cue==MusicCue::FossilWin || cue==MusicCue::FossilMuseumLoad;
    if (cue != MusicCue::Intro && cue != MusicCue::Stomped && cue != MusicCue::GameOver &&
        cue != MusicCue::StompedReady && cue != MusicCue::GameStart && cue != MusicCue::TimeTrialWin &&
        cue != MusicCue::TimeTrial && cue != MusicCue::Endless && !fossil) { return; }
    const auto index=MusicFades::index(cue);
    const bool resume=cue==MusicCue::FossilMuseumOpen || cue==MusicCue::FossilMuseumClose;
    // Native order -1 resumes the same song cursor. Keep both muted players
    // alive across Museum visits rather than decoding them again at order0.
    const bool retain=cue==MusicCue::StompedReady || cue==MusicCue::FossilRex ||
        (resume && impl_->players[index] && !impl_->players[index]->finished);
    // Keep outgoing audio running while the incoming module is read and decoded.
    std::unique_ptr<Impl::Player> incoming;
    try {
        if (!retain) {
            const auto bytes = impl_->resources.readBinary(cue == MusicCue::Stomped ? "music/omniphilia.it" : "music/amazonas.it",32*1024*1024);
            auto player = std::make_unique<Impl::Player>();
            player->context = xmp_create_context();
            if (!player->context) { throw std::runtime_error("Cannot create libxmp context"); }
            if (xmp_load_module_from_memory(player->context,bytes.data(),long(bytes.size())) != 0) { throw std::runtime_error("Cannot decode IT module"); }
            player->loaded = true;
            if (xmp_start_player(player->context,48000,0) != 0) { throw std::runtime_error("Cannot start IT player"); }
            player->started = true;
            const int order = cue == MusicCue::Intro ? 22 : cue == MusicCue::GameOver ? 35 : cue == MusicCue::GameStart ? 41 :
                cue == MusicCue::TimeTrialWin ? 39 : cue == MusicCue::TimeTrial ? 43 : cue == MusicCue::Endless ? 71 :
                cue == MusicCue::FossilTail || cue == MusicCue::FossilMuseumOpen || cue == MusicCue::FossilMuseumLoad ? 84 : cue == MusicCue::FossilWin ? 64 : 0;
            const int position = xmp_set_position(player->context,order);
            if (position < 0 && !(order == 0 && position == -1)) { throw std::runtime_error("Cannot select IT order"); }
            incoming = std::move(player);
        }
    } catch (const std::exception& e) { std::cerr << "Music unavailable: " << e.what() << '\n'; }
    // Detaching synchronizes with the mixer thread before changing player ownership.
    Mix_HookMusic(nullptr,nullptr);
    if(cue == MusicCue::FossilMuseumLoad) {
        // Native StopAllMusic leaves effect channels and desired loops alone.
        for(auto& player:impl_->players) { player.reset(); }
    }
    if (!fossil && cue != MusicCue::TimeTrialWin && cue != MusicCue::GameOver && !((cue == MusicCue::Stomped || cue == MusicCue::TimeTrial || cue == MusicCue::Endless) &&
        (impl_->cue == MusicCue::StompedReady || impl_->cue == MusicCue::GameStart))) {
        Mix_HaltChannel(-1); impl_->loops.fill(false);
    }
    impl_->cue = cue; impl_->fades.transition(cue);
    if (!retain) { impl_->players[index] = std::move(incoming); }
    impl_->publishFades(); Mix_HookMusic(Impl::renderMusic,impl_.get());
    if (!impl_->musicPaused) { Mix_ResumeMusic(); }
}
