#pragma once

#include <SDL.h>

#include <array>
#include <cstdint>

// Scheduling recovered from Dynomite's Process at 0x4834B0, normal speed only.
class UpdateClock {
public:
    static constexpr std::uint64_t stepMilliseconds = 10;
    static constexpr unsigned updatesPerFrameLimit = 9;

    explicit UpdateClock(std::uint64_t now) : lastUpdate_(now), now_(now) {}
    void beginFrame(std::uint64_t now, bool suspended = false);
    bool takeUpdate();
    std::uint64_t millisecondsUntilUpdate() const;

private:
    std::uint64_t lastUpdate_;
    std::uint64_t now_;
    unsigned updatesThisFrame_ = 0;
    bool suspended_ = false;
};

// SDL owns coordinate conversion into the renderer's 640x480 logical area.
// Game key translation, text input and widget event dispatch are separate work.
class PlatformState {
public:
    PlatformState(Uint32 windowId, bool focused) : windowId_(windowId), focused_(focused) {}
    void handleEvent(const SDL_Event& event);
    bool running() const { return running_; }
    void requestQuit() { running_ = false; }
    bool focused() const { return focused_ && !minimized_ && !background_; }
    bool suspended() const { return background_; }
    bool keyDown(SDL_Scancode key) const;
    Uint32 mouseButtons() const { return mouseButtons_; }
    SDL_Point mousePosition() const { return mousePosition_; }

private:
    void releaseInput();
    Uint32 windowId_;
    bool running_ = true;
    bool focused_;
    bool minimized_ = false;
    bool background_ = false;
    std::array<bool, SDL_NUM_SCANCODES> keys_{};
    Uint32 mouseButtons_ = 0;
    SDL_Point mousePosition_{};
};
