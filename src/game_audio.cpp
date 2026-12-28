#include "game_audio.h"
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
    std::atomic<bool> paused{false}, musicActive{false};
    std::atomic<int> order{-1}, musicVolume{MIX_MAX_VOLUME};
    std::map<std::string,Mix_Chunk*> chunks;
    xmp_context player = nullptr;
    bool loaded = false, started = false;
    std::array<bool,2> loops{};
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
        musicActive = false; order = -1;
        if (started) { xmp_end_player(player); }
        if (loaded) { xmp_release_module(player); }
        if (player) { xmp_free_context(player); }
        player = nullptr; loaded = started = false;
    }
    static void SDLCALL renderMusic(void* userdata, Uint8* stream, int length) {
        auto& self = *static_cast<Impl*>(userdata);
        SDL_memset(stream,0,length);
        if (self.paused || !self.musicActive) { return; }
        std::array<Sint16,4096> pcm{};
        while (length > 0) {
            const int size = std::min(length,int(sizeof(pcm)));
            const int result = xmp_play_buffer(self.player,pcm.data(),size,0);
            SDL_MixAudioFormat(stream,reinterpret_cast<const Uint8*>(pcm.data()),AUDIO_S16SYS,size,self.musicVolume);
            xmp_frame_info frame{}; xmp_get_frame_info(self.player,&frame); self.order = frame.pos;
            if (result != 0) { self.musicActive = false; break; }
            stream += size; length -= size;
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
    impl_->device = true; Mix_AllocateChannels(32); Mix_ReserveChannels(2); volume(settings);
}
GameAudio::~GameAudio() = default;
bool GameAudio::available() const { return impl_->device; }
bool GameAudio::musicPlaying() const { return impl_->musicActive; }
int GameAudio::musicOrder() const { return impl_->order; }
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
    if (!available() || impl_->paused == value) { return; }
    impl_->paused = value;
    if (value) { Mix_PauseMusic(); Mix_Pause(-1); }
    else { Mix_ResumeMusic(); Mix_Resume(-1); }
}
void GameAudio::sound(const char* name)
{
    if (!available() || (impl_->paused && std::string(name) != "click")) { return; }
    if (auto* chunk = impl_->chunk(name)) { Mix_PlayChannel(-1,chunk,0); }
}
void GameAudio::loop(SoundLoop which, bool enabled)
{
    if (!available()) { return; }
    const auto index = unsigned(which); if (index >= impl_->loops.size() || impl_->loops[index] == enabled) { return; }
    impl_->loops[index] = enabled;
    if (!enabled) { Mix_HaltChannel(int(index)); return; }
    if (auto* chunk = impl_->chunk(index == 0 ? "grind" : "footfallrumble")) {
        Mix_PlayChannel(int(index),chunk,-1); if (impl_->paused) { Mix_Pause(int(index)); }
    }
}
void GameAudio::music(MusicCue cue)
{
    if (!available()) { return; }
    impl_->stopMusic(); Mix_HaltChannel(-1); impl_->loops.fill(false);
    if (cue == MusicCue::Silent) { return; }
    if (unsigned(cue) > unsigned(MusicCue::GameOver)) { return; }
    try {
        const auto bytes = impl_->resources.readBinary(cue == MusicCue::Stomped ? "music/omniphilia.it" : "music/amazonas.it",32*1024*1024);
        impl_->player = xmp_create_context();
        if (!impl_->player) { throw std::runtime_error("Cannot create libxmp context"); }
        if (xmp_load_module_from_memory(impl_->player,bytes.data(),long(bytes.size())) != 0) { throw std::runtime_error("Cannot decode IT module"); }
        impl_->loaded = true;
        if (xmp_start_player(impl_->player,48000,0) != 0) { throw std::runtime_error("Cannot start IT player"); }
        impl_->started = true;
        const int order = cue == MusicCue::Intro ? 22 : cue == MusicCue::GameOver ? 35 : 0;
        const int position = xmp_set_position(impl_->player,order);
        if (position < 0 && !(order == 0 && position == -1)) { throw std::runtime_error("Cannot select IT order"); }
        impl_->musicActive = true;
        Mix_HookMusic(Impl::renderMusic,impl_.get());
        if (!impl_->paused) { Mix_ResumeMusic(); }
    } catch (const std::exception& e) { impl_->stopMusic(); std::cerr << "Music unavailable: " << e.what() << '\n'; }
}
