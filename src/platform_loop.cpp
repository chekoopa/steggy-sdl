#include "platform_loop.h"

void UpdateClock::beginFrame(std::uint64_t now, bool suspended)
{
    // Discard suspended time, including a partial tick. Also tolerate a clock reset.
    if (suspended || suspended_ || now < now_) {
        lastUpdate_ = now;
    }
    now_ = now;
    suspended_ = suspended;
    updatesThisFrame_ = 0;
}

bool UpdateClock::takeUpdate()
{
    if (suspended_ || updatesThisFrame_ == updatesPerFrameLimit ||
        now_ - lastUpdate_ < stepMilliseconds) {
        return false;
    }
    ++updatesThisFrame_;
    lastUpdate_ += stepMilliseconds;
    // The EXE clamps AFTER an update, retaining up to one second of backlog.
    if (now_ - lastUpdate_ > 1000) {
        lastUpdate_ = now_ - 1000;
    }
    return true;
}

std::uint64_t UpdateClock::millisecondsUntilUpdate() const
{
    const auto elapsed = now_ - lastUpdate_;
    return elapsed >= stepMilliseconds ? 0 : stepMilliseconds - elapsed;
}

void PlatformState::releaseInput()
{
    keys_.fill(false);
    mouseButtons_ = 0;
}

bool PlatformState::keyDown(SDL_Scancode key) const
{
    const auto index = static_cast<unsigned>(key);
    return index < keys_.size() && keys_[index];
}

void PlatformState::handleEvent(const SDL_Event& event)
{
    switch (event.type) {
    case SDL_QUIT:
        running_ = false;
        break;
    case SDL_APP_WILLENTERBACKGROUND:
    case SDL_APP_DIDENTERBACKGROUND:
        background_ = true;
        releaseInput();
        break;
    case SDL_APP_DIDENTERFOREGROUND:
        background_ = false;
        break;
    case SDL_WINDOWEVENT:
        if (event.window.windowID != windowId_) {
            break;
        }
        switch (event.window.event) {
        case SDL_WINDOWEVENT_CLOSE: running_ = false; break;
        case SDL_WINDOWEVENT_FOCUS_GAINED: focused_ = true; break;
        case SDL_WINDOWEVENT_FOCUS_LOST:
            focused_ = false;
            releaseInput();
            break;
        case SDL_WINDOWEVENT_MINIMIZED:
            minimized_ = true;
            releaseInput();
            break;
        case SDL_WINDOWEVENT_RESTORED: minimized_ = false; break;
        default: break;
        }
        break;
    case SDL_KEYDOWN:
    case SDL_KEYUP:
        if (event.key.windowID == windowId_ && focused()) {
            const auto key = static_cast<unsigned>(event.key.keysym.scancode);
            if (key < keys_.size()) {
                keys_[key] = event.type == SDL_KEYDOWN;
            }
            if (event.type == SDL_KEYDOWN && event.key.keysym.sym == SDLK_ESCAPE) {
                running_ = false;
            }
        }
        break;
    case SDL_MOUSEMOTION:
        if (event.motion.windowID == windowId_ && focused()) {
            mousePosition_ = {event.motion.x, event.motion.y};
        }
        break;
    case SDL_MOUSEBUTTONDOWN:
    case SDL_MOUSEBUTTONUP:
        if (event.button.windowID == windowId_ && focused() &&
            event.button.button >= 1 && event.button.button <= 32) {
            mousePosition_ = {event.button.x, event.button.y};
            const Uint32 button = Uint32{1} << (event.button.button - 1);
            if (event.type == SDL_MOUSEBUTTONDOWN) {
                mouseButtons_ |= button;
            } else {
                mouseButtons_ &= ~button;
            }
        }
        break;
    default:
        break;
    }
}
