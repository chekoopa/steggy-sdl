#include "app_options.h"
#include "endless_view.h"
#include "platform_loop.h"
#include <iostream>
#include <memory>
#include <string>

namespace {
int run(int argc, char** argv)
{
    AppOptions options;
    bool smoke = false;
    for (int i = 1; i < argc; ++i) {
        const std::string argument = argv[i];
        if (argument == "--smoke-test") { smoke = true; }
        else if (argument == "--data-dir" && i+1 < argc) {
            const std::string value = argv[++i];
            if (value.empty()) { throw std::invalid_argument("Empty --data-dir"); }
            options.dataDirectory = std::filesystem::u8path(value);
        }
        else if (argument == "--help") {
            std::cout << "dynomite-endless-preview [--data-dir PATH] [--smoke-test]\n"
                "Diagnostic Endless scene. Mouse aims/fires; Space/P pauses, R restarts, Escape exits.\n";
            return 0;
        } else { throw std::invalid_argument("Expected --data-dir PATH, --smoke-test or --help"); }
    }
    SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_VIDEO|SDL_INIT_TIMER|SDL_INIT_EVENTS) != 0) { throw std::runtime_error(SDL_GetError()); }
    struct Quit { ~Quit() { SDL_Quit(); } } quit;
    std::unique_ptr<char,decltype(&SDL_free)> base(SDL_GetBasePath(),SDL_free);
    if (!base) { throw std::runtime_error(SDL_GetError()); }
    const auto directory = resolveDataDirectory(options,std::filesystem::u8path(base.get()),std::filesystem::current_path());
    std::unique_ptr<SDL_Window,decltype(&SDL_DestroyWindow)> window(SDL_CreateWindow("Dynomite SDL - Endless diagnostic preview",
        SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,640,480,smoke ? SDL_WINDOW_HIDDEN : SDL_WINDOW_RESIZABLE),SDL_DestroyWindow);
    if (!window) { throw std::runtime_error(SDL_GetError()); }
    std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)> renderer(SDL_CreateRenderer(window.get(),-1,
        smoke ? SDL_RENDERER_SOFTWARE : SDL_RENDERER_ACCELERATED|SDL_RENDERER_PRESENTVSYNC),SDL_DestroyRenderer);
    if (!renderer) { renderer.reset(SDL_CreateRenderer(window.get(),-1,SDL_RENDERER_SOFTWARE)); }
    if (!renderer || SDL_RenderSetLogicalSize(renderer.get(),640,480) != 0) { throw std::runtime_error(SDL_GetError()); }
    ImageLoader resources(directory); EndlessView view(renderer.get(),resources);
    auto runtime = std::make_unique<EndlessRuntime>();
    const auto id = SDL_GetWindowID(window.get());
    PlatformState platform(id,SDL_GetWindowFlags(window.get())&SDL_WINDOW_INPUT_FOCUS);
    UpdateClock clock(SDL_GetTicks64());
    int captured = -1, pointerX = 250, pointerY = 0;
    unsigned frames = 0; bool fired = false, impact = false;
    const SDL_Rect buttons[] = {{24,148,104,54},{26,414,97,31},{98,285,26,25}};
    const auto hit = [&](int x, int y) { const SDL_Point p{x,y}; for (int i = 0; i < 3; ++i) { if (SDL_PointInRect(&p,&buttons[i])) { return i; } } return -1; };
    const auto reset = [&] { runtime = std::make_unique<EndlessRuntime>(); clock.beginFrame(SDL_GetTicks64(),true); captured = -1; };
    const auto pause = [&] { runtime->setPaused(!runtime->paused()); clock.beginFrame(SDL_GetTicks64(),true); captured = -1; };
    const auto event = [&](const SDL_Event& e) {
        platform.handleEvent(e);
        if (!platform.focused()) { captured = -1; }
        if (e.type == SDL_APP_WILLENTERBACKGROUND || e.type == SDL_APP_DIDENTERBACKGROUND || e.type == SDL_APP_DIDENTERFOREGROUND) {
            clock.beginFrame(SDL_GetTicks64(),true); captured = -1;
        }
        if (!platform.focused()) { return; }
        if (e.type == SDL_KEYDOWN && e.key.windowID == id && !e.key.repeat) {
            if (e.key.keysym.sym == SDLK_ESCAPE) { platform.requestQuit(); }
            else if (e.key.keysym.sym == SDLK_SPACE || e.key.keysym.sym == SDLK_p) { pause(); }
            else if (e.key.keysym.sym == SDLK_r) { reset(); }
        }
        if (e.type == SDL_MOUSEMOTION && e.motion.windowID == id && e.motion.x >= 150) {
            pointerX = e.motion.x-150; pointerY = e.motion.y; runtime->aim(pointerX,pointerY);
        }
        if (e.type == SDL_MOUSEBUTTONDOWN && e.button.windowID == id && e.button.button == SDL_BUTTON_LEFT) {
            captured = hit(e.button.x,e.button.y);
            if (captured < 0 && e.button.x >= 150 && e.button.x < 640 && e.button.y >= 0 && e.button.y < 480) {
                pointerX = e.button.x-150; pointerY = e.button.y; runtime->aim(pointerX,pointerY); runtime->click();
            }
        }
        if (e.type == SDL_MOUSEBUTTONUP && e.button.windowID == id && e.button.button == SDL_BUTTON_LEFT) {
            const int action = captured; captured = -1;
            if (action >= 0 && action == hit(e.button.x,e.button.y)) {
                if (action == 0) { reset(); } else if (action == 1) { platform.requestQuit(); } else { pause(); }
            }
        }
    };
    while (platform.running()) {
        SDL_Event e{}; while (SDL_PollEvent(&e)) { event(e); }
        if (!platform.running()) { break; }
        if (platform.suspended()) {
            clock.beginFrame(SDL_GetTicks64(),true);
            if (SDL_WaitEventTimeout(&e,50)) { event(e); }
            continue;
        }
        // Native Endless Update is gated by app activity. Discard elapsed
        // inactive time instead of replaying it when focus returns.
        clock.beginFrame(SDL_GetTicks64(),!smoke && !platform.focused());
        while (clock.takeUpdate()) {
            runtime->update(); if (!runtime->paused()) { view.update((runtime->bonusMask()&1) != 0); }
            if (!runtime->impacts().empty()) { impact = true; }
            if (smoke && runtime->ticks() >= 180 && !fired) { runtime->aim(250,0); fired = bool(runtime->click().flightId); }
        }
        SDL_SetRenderDrawColor(renderer.get(),24,28,32,255); SDL_RenderClear(renderer.get());
        view.draw(*runtime,pointerX,pointerY); SDL_RenderPresent(renderer.get()); ++frames;
        if (smoke && runtime->ticks() >= 320) { break; }
        SDL_Delay(smoke ? 10 : 1);
    }
    if (smoke) {
        if (!fired || !impact || runtime->ticks() < 320 || frames == 0) { throw std::runtime_error("Endless preview smoke failed"); }
        std::cout << "Endless preview smoke passed: entrance, shot, impact and rendering (" << frames << " frames)\n";
    }
    return 0;
}
}
int main(int argc, char** argv)
{
    try { return run(argc,argv); }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
