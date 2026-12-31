#include "app_options.h"
#include "endless_view.h"
#include "platform_loop.h"
#include "tutorial_overlay.h"
#include "stomped_board_preview.h"
#include "fossil_session.h"
#include "fossil_view.h"
#include "fossil_museum.h"
#include "time_trial_view.h"
#include <iostream>
#include <memory>
#include <string>

namespace {
int run(int argc, char** argv)
{
    AppOptions options;
    bool smoke = false, tutorial = false;
    for (int i = 1; i < argc; ++i) {
        const std::string argument = argv[i];
        if (argument == "--smoke-test") { smoke = true; }
        else if (argument == "--tutorial") { tutorial = true; }
        else if (argument == "--data-dir" && i+1 < argc) {
            const std::string value = argv[++i];
            if (value.empty()) { throw std::invalid_argument("Empty --data-dir"); }
            options.dataDirectory = std::filesystem::u8path(value);
        }
        else if (argument == "--help") {
            std::cout << "dynomite-endless-preview [--data-dir PATH] [--tutorial] [--smoke-test]\n"
                "Diagnostic Endless scene; --tutorial previews the complete teaching sequence.\n"
                "Mouse aims/fires; Space/P pauses, R restarts, Escape exits.\n";
            return 0;
        } else { throw std::invalid_argument("Expected --data-dir PATH, --tutorial, --smoke-test or --help"); }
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
    FossilView fossilView(renderer.get(),resources);
    TimeTrialView timeTrialView(renderer.get(),resources);
    const auto fossilConfig = initialFossilRound(FossilMode::Strategic);
    const auto fossilImages = loadFossilFragmentImages(resources,fossilConfig);
    const auto id = SDL_GetWindowID(window.get());
    const auto makeTutorial = [&] {
        return std::make_unique<TutorialSession>(12345,[&](EggRandom random) {
            return std::make_unique<StompedBoardPreview>(renderer.get(),id,resources,StompedLevels::load(resources,"default.egg"),2,
                12345,StompedBoardPreview::Start::Arrival,std::shared_ptr<ComboAnnouncements>{},
                std::shared_ptr<Sexy::LegacyMTRand>{},std::optional<EggRandom>{std::move(random)},true);
        },[&](EggRandom random) {
            return std::make_unique<FossilSession>(
                std::make_unique<FossilRuntime>(fossilConfig,fossilImages.footprint,std::move(random),true),
                [&](const FossilMuseumCollection& collection) {
                    return std::make_unique<FossilMuseum>(renderer.get(),id,resources,collection);
                });
        },[&](EggRandom random) {
            return std::make_unique<TimeTrialRuntime>(2,std::move(random),true);
        });
    };
    std::unique_ptr<EndlessRuntime> standalone;
    std::unique_ptr<TutorialSession> session;
    if (tutorial) { session = makeTutorial(); }
    else { standalone = std::make_unique<EndlessRuntime>(); view.configureScore(*standalone); }
    std::unique_ptr<TutorialOverlay> overlay;
    if (tutorial) {
        overlay = std::make_unique<TutorialOverlay>(renderer.get(),id,resources);
        SDL_SetWindowTitle(window.get(),"Dynomite SDL - Tutorial preview");
    }
    const auto game = [&]() -> EndlessRuntime& { return session ? session->runtime() : *standalone; };
    const auto activePaused = [&] { return session ? session->paused() : standalone->paused(); };
    const auto aim = [&](int x, int y) { if (session) { session->aim(x,y); } else { standalone->aim(x,y); } };
    const auto click = [&] { return session ? session->click() : bool(standalone->click().flightId); };
    PlatformState platform(id,SDL_GetWindowFlags(window.get())&SDL_WINDOW_INPUT_FOCUS);
    UpdateClock clock(SDL_GetTicks64());
    int captured = -1, pointerX = 250, pointerY = 0;
    unsigned frames = 0, smokeTicks = 0; bool fired = false, impact = false, boundaryReported = false;
    const SDL_Rect buttons[] = {{24,148,104,54},{26,414,97,31},{98,285,26,25}};
    const auto hit = [&](int x, int y) { const SDL_Point p{x,y}; for (int i = 0; i < 3; ++i) { if (SDL_PointInRect(&p,&buttons[i])) { return i; } } return -1; };
    const auto reset = [&] {
        view.reset(); fossilView.reset(); timeTrialView.reset();
        if (tutorial) { session = makeTutorial(); overlay->takeRequest(); overlay->sync(*session); }
        else { standalone = std::make_unique<EndlessRuntime>(); view.configureScore(*standalone); }
        boundaryReported = false;
        if (tutorial) { SDL_SetWindowTitle(window.get(),"Dynomite SDL - Tutorial preview"); }
        clock.beginFrame(SDL_GetTicks64(),true); captured = -1;
    };
    const auto pause = [&] {
        if (session) { session->setPaused(!session->paused()); } else { standalone->setPaused(!standalone->paused()); }
        clock.beginFrame(SDL_GetTicks64(),true); captured = -1;
    };
    const auto applyRequest = [&] {
        if (!overlay) { return; }
        const int request = overlay->takeRequest();
        if (request >= 0) { session->button(request); overlay->sync(*session); }
    };
    const auto queueContinue = [&] {
        const auto bounds = overlay->continueBounds();
        SDL_Event e{}; e.type = SDL_WINDOWEVENT; e.window.windowID = id; e.window.event = SDL_WINDOWEVENT_FOCUS_GAINED;
        if (SDL_PushEvent(&e) < 0) { throw std::runtime_error(SDL_GetError()); }
        e = {}; e.type = SDL_MOUSEBUTTONDOWN; e.button.windowID = id; e.button.button = SDL_BUTTON_LEFT;
        e.button.x = bounds.x+bounds.w/2; e.button.y = bounds.y+bounds.h/2;
        if (SDL_PushEvent(&e) < 0) { throw std::runtime_error(SDL_GetError()); }
        e.type = SDL_MOUSEBUTTONUP;
        if (SDL_PushEvent(&e) < 0) { throw std::runtime_error(SDL_GetError()); }
    };
    const auto event = [&](const SDL_Event& e) {
        platform.handleEvent(e);
        if (!platform.focused()) { captured = -1; }
        if (e.type == SDL_APP_WILLENTERBACKGROUND || e.type == SDL_APP_DIDENTERBACKGROUND || e.type == SDL_APP_DIDENTERFOREGROUND) {
            clock.beginFrame(SDL_GetTicks64(),true); captured = -1;
        }
        if (overlay && overlay->handleEvent(e,platform.focused() && !activePaused())) { return; }
        if (session && !session->timeTrial() && session->fossil() && session->fossil()->handleMuseumEvent(e,platform.focused())) { return; }
        if (!platform.focused()) { return; }
        if (e.type == SDL_KEYDOWN && e.key.windowID == id && !e.key.repeat) {
            if (e.key.keysym.sym == SDLK_ESCAPE) { platform.requestQuit(); }
            else if (e.key.keysym.sym == SDLK_SPACE || e.key.keysym.sym == SDLK_p) { pause(); }
            else if (e.key.keysym.sym == SDLK_r) { reset(); }
        }
        if (e.type == SDL_MOUSEMOTION && e.motion.windowID == id && e.motion.x >= 150) {
            pointerX = e.motion.x-150; pointerY = e.motion.y; aim(pointerX,pointerY);
        }
        if (e.type == SDL_MOUSEBUTTONDOWN && e.button.windowID == id && e.button.button == SDL_BUTTON_LEFT) {
            captured = hit(e.button.x,e.button.y);
            if (captured < 0 && e.button.x >= 150 && e.button.x < 640 && e.button.y >= 0 && e.button.y < 480) {
                pointerX = e.button.x-150; pointerY = e.button.y; aim(pointerX,pointerY); click();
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
        applyRequest();
        if (!platform.running()) { break; }
        if (platform.suspended()) {
            clock.beginFrame(SDL_GetTicks64(),true);
            if (SDL_WaitEventTimeout(&e,50)) { event(e); }
            applyRequest();
            continue;
        }
        // Native Endless Update is gated by app activity. Discard elapsed
        // inactive time instead of replaying it when focus returns.
        clock.beginFrame(SDL_GetTicks64(),!smoke && !platform.focused());
        while (clock.takeUpdate()) {
            const auto beforeTicks = session ? session->activeTicks() : game().ticks();
            const auto beforeSection = session ? session->gameGeneration() : game().sectionResetCount();
            const bool beforeStomped = session && session->stomped();
            const bool beforeFossil = session && session->fossil();
            const bool beforeTimeTrial = session && session->timeTrial();
            if (session) { session->update(); overlay->sync(*session); }
            else { game().update(); }
            if (session && session->timeTrial()) {
                const auto& trial = *session->timeTrial();
                if (!beforeTimeTrial) { timeTrialView.reset(); }
                else if (trial.ticks() != beforeTicks) { timeTrialView.update((trial.bonusMask()&1) != 0); }
            } else if (session && session->fossil()) {
                const auto& fossil = session->fossil()->runtime();
                if (!beforeFossil) { fossilView.reset(); }
                else if (fossil.ticks() != beforeTicks) { fossilView.update((fossil.bonusMask()&1) != 0); }
            } else if (!session || !session->stomped()) {
                if ((session ? session->gameGeneration() : game().sectionResetCount()) != beforeSection) { view.reset(); }
                else if (!beforeStomped && game().ticks() != beforeTicks) { view.update((game().bonusMask()&1) != 0); }
                if (!game().impacts().empty()) { impact = true; }
            }
            if (session && session->unsupportedEntry() && !boundaryReported) {
                boundaryReported = true;
                SDL_SetWindowTitle(window.get(),"Dynomite SDL - Tutorial preview complete; R restarts, Escape exits");
                std::cout << "Tutorial preview stopped before unsupported entry " << *session->unsupportedEntry() << '\n';
            }
            if (session && session->completed() && !boundaryReported) {
                boundaryReported = true;
                SDL_SetWindowTitle(window.get(),"Dynomite SDL - Tutorial complete; R restarts, Escape exits");
                std::cout << "Tutorial complete\n";
            }
            if (smoke) {
                ++smokeTicks;
                if (tutorial) {
                    // Continue goes through the same SDL event queue as a player's click.
                    if (session->step() && session->step()->state < 13) { queueContinue(); }
                    if (session->step() && session->step()->state == 13 && !fired) {
                        aim(250,0); fired = click();
                    }
                } else if (game().ticks() >= 180 && !fired) { aim(250,0); fired = click(); }
            }
        }
        SDL_SetRenderDrawColor(renderer.get(),24,28,32,255); SDL_RenderClear(renderer.get());
        if (session && session->timeTrial()) { timeTrialView.draw(*session->timeTrial(),pointerX,pointerY); }
        else if (session && session->fossil()) {
            auto& fossil = *session->fossil();
            fossilView.setMuseumButtonPose(fossil.museumButtonHovered(),fossil.museumButtonPressed());
            fossilView.draw(fossil.runtime(),pointerX,pointerY);
            if (fossil.museum()) { fossil.museum()->draw(); }
        } else if (session && session->stomped()) { session->stomped()->draw(); }
        else { view.draw(game(),pointerX,pointerY); }
        if (overlay) { overlay->draw(); } SDL_RenderPresent(renderer.get()); ++frames;
        if (smoke && ((!tutorial && game().ticks() >= 320) || (tutorial && fired && impact) || smokeTicks >= 1000)) { break; }
        SDL_Delay(smoke ? 10 : 1);
    }
    if (smoke) {
        if (!fired || !impact || (!tutorial && game().ticks() < 320) || frames == 0) { throw std::runtime_error("Endless/Tutorial preview smoke failed"); }
        std::cout << (tutorial ? "Tutorial" : "Endless") << " preview smoke passed: entrance, shot, impact and rendering (" << frames << " frames)\n";
    }
    return 0;
}
}
int main(int argc, char** argv)
{
    try { return run(argc,argv); }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
