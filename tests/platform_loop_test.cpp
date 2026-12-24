#include "platform_loop.h"

#include <iostream>
#include <stdexcept>

namespace {
void expect(bool condition, const char* message)
{
    if (!condition) {
        throw std::runtime_error(message);
    }
}

unsigned drain(UpdateClock& clock)
{
    unsigned updates = 0;
    while (clock.takeUpdate()) {
        ++updates;
    }
    return updates;
}

void testClock()
{
    for (const unsigned renderRate : {30u, 60u, 144u}) {
        UpdateClock clock(500);
        unsigned updates = 0;
        for (unsigned frame = 1; frame <= renderRate; ++frame) {
            clock.beginFrame(500 + frame * 1000 / renderRate);
            updates += drain(clock);
        }
        expect(updates == 100, "Simulation rate depends on rendering rate");
    }
    UpdateClock clock(100);
    clock.beginFrame(109);
    expect(drain(clock) == 0 && clock.millisecondsUntilUpdate() == 1, "Early update");
    clock.beginFrame(110);
    expect(drain(clock) == 1 && clock.millisecondsUntilUpdate() == 10, "Tick boundary");
    clock.beginFrame(115);
    expect(drain(clock) == 0, "Partial tick lost");
    clock.beginFrame(120);
    expect(drain(clock) == 1, "Partial tick not accumulated");

    // EXE: consume one tick, cap remaining delay at 1000ms, draw after nine updates.
    clock.beginFrame(5120);
    unsigned updates = drain(clock);
    expect(updates == 9, "Catch-up starves rendering");
    expect(!clock.takeUpdate(), "Per-frame limit can be bypassed");
    expect(clock.millisecondsUntilUpdate() == 0, "Catch-up backlog discarded");
    for (unsigned frame = 0; frame < 12; ++frame) {
        clock.beginFrame(5120);
        updates += drain(clock);
    }
    expect(updates == 101, "Backlog cap differs from post-update EXE clamp");
    expect(clock.millisecondsUntilUpdate() == 10, "Backlog did not drain");

    clock.beginFrame(5125);
    clock.beginFrame(10000, true);
    expect(drain(clock) == 0, "Suspended app updated");
    clock.beginFrame(20000, true);
    clock.beginFrame(30000);
    expect(drain(clock) == 0, "Resume replays suspended time");
    clock.beginFrame(30009);
    expect(drain(clock) == 0, "Resume retained pre-suspension fraction");
    clock.beginFrame(30010);
    expect(drain(clock) == 1, "Resume failed to restart updates");
    clock.beginFrame(20);
    expect(drain(clock) == 0, "Clock reset underflow");
    clock.beginFrame(30);
    expect(drain(clock) == 1, "Clock reset recovery");
}

SDL_Event windowEvent(Uint8 type, Uint32 windowId = 7)
{
    SDL_Event event{};
    event.type = SDL_WINDOWEVENT;
    event.window.windowID = windowId;
    event.window.event = type;
    return event;
}

void pressInputs(PlatformState& state)
{
    SDL_Event event{};
    event.type = SDL_KEYDOWN;
    event.key.windowID = 7;
    event.key.keysym.scancode = SDL_SCANCODE_SPACE;
    state.handleEvent(event);
    event = {};
    event.type = SDL_MOUSEBUTTONDOWN;
    event.button.windowID = 7;
    event.button.button = SDL_BUTTON_LEFT;
    event.button.x = 123;
    event.button.y = 234;
    state.handleEvent(event);
}

void testEvents()
{
    PlatformState state(7, true);
    pressInputs(state);
    expect(state.keyDown(SDL_SCANCODE_SPACE), "Key press not retained");
    expect(state.mouseButtons() == SDL_BUTTON_LMASK, "Mouse press not retained");
    expect(state.mousePosition().x == 123 && state.mousePosition().y == 234,
        "Logical mouse position lost");
    state.handleEvent(windowEvent(SDL_WINDOWEVENT_FOCUS_LOST, 8));
    expect(state.focused() && state.keyDown(SDL_SCANCODE_SPACE), "Other window steals focus");
    state.handleEvent(windowEvent(SDL_WINDOWEVENT_FOCUS_LOST));
    expect(!state.focused() && !state.suspended(), "Focus loss suspends platform updates");
    expect(!state.keyDown(SDL_SCANCODE_SPACE) && state.mouseButtons() == 0,
        "Focus loss leaves held input");
    pressInputs(state);
    expect(!state.keyDown(SDL_SCANCODE_SPACE) && state.mouseButtons() == 0,
        "Inactive window accepts input");
    state.handleEvent(windowEvent(SDL_WINDOWEVENT_FOCUS_GAINED));
    pressInputs(state);
    state.handleEvent(windowEvent(SDL_WINDOWEVENT_MINIMIZED));
    expect(!state.focused() && state.mouseButtons() == 0, "Minimize leaves held input");
    state.handleEvent(windowEvent(SDL_WINDOWEVENT_FOCUS_GAINED));
    expect(!state.focused(), "Focus event overrides minimized state");
    state.handleEvent(windowEvent(SDL_WINDOWEVENT_RESTORED));
    expect(state.focused(), "Restore does not recover focus");
    pressInputs(state);

    SDL_Event event{};
    event.type = SDL_APP_WILLENTERBACKGROUND;
    state.handleEvent(event);
    expect(state.suspended() && !state.focused() && state.mouseButtons() == 0 &&
        !state.keyDown(SDL_SCANCODE_SPACE), "Background transition leaves active input");
    event.type = SDL_APP_DIDENTERFOREGROUND;
    state.handleEvent(event);
    expect(!state.suspended() && state.focused(), "Foreground does not recover state");

    // Key-up/button-up and malformed codes must not corrupt state.
    pressInputs(state);
    event = {};
    event.type = SDL_KEYUP;
    event.key.windowID = 7;
    event.key.keysym.scancode = SDL_SCANCODE_SPACE;
    state.handleEvent(event);
    expect(!state.keyDown(SDL_SCANCODE_SPACE), "Key release ignored");
    event.key.keysym.scancode = SDL_NUM_SCANCODES;
    state.handleEvent(event);
    expect(!state.keyDown(SDL_NUM_SCANCODES), "Invalid key accepted");
    event = {};
    event.type = SDL_MOUSEBUTTONUP;
    event.button.windowID = 7;
    event.button.button = 0;
    state.handleEvent(event);
    expect(state.mouseButtons() == SDL_BUTTON_LMASK, "Invalid button changes input");
    event.button.button = SDL_BUTTON_LEFT;
    state.handleEvent(event);
    expect(state.mouseButtons() == 0, "Mouse release ignored");
    state.handleEvent(windowEvent(SDL_WINDOWEVENT_CLOSE, 8));
    expect(state.running(), "Other window closes app");
    event = {};
    event.type = SDL_KEYDOWN;
    event.key.windowID = 7;
    event.key.keysym.sym = SDLK_ESCAPE;
    state.handleEvent(event);
    expect(state.running(), "Platform input closed the app before the game could handle Escape");
    state.requestQuit();
    expect(!state.running(), "Explicit application quit request was ignored");
    PlatformState close(7, false);
    close.handleEvent(windowEvent(SDL_WINDOWEVENT_CLOSE));
    expect(!close.running(), "Window close ignored");
    PlatformState quit(7, false);
    event = {};
    event.type = SDL_QUIT;
    quit.handleEvent(event);
    expect(!quit.running(), "Quit ignored without focus");
}
} // namespace

int main()
{
    try {
        testClock();
        testEvents();
        std::cout << "Platform timing and event checks passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
