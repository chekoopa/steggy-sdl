#include <SDL.h>

#include <iostream>
#include <memory>
#include <string_view>

namespace {

int reportSdlError(const char* operation)
{
    std::cerr << operation << " failed: " << SDL_GetError() << '\n';
    return 1;
}

int runPlatform(bool smokeTest)
{
    // These are the common framework's defaults. Game-specific setup is pending.
    constexpr int logicalWidth = 640;
    constexpr int logicalHeight = 480;
    const Uint32 windowFlags = smokeTest ? SDL_WINDOW_HIDDEN : SDL_WINDOW_RESIZABLE;

    std::unique_ptr<SDL_Window, decltype(&SDL_DestroyWindow)> window(
        SDL_CreateWindow("Dynomite SDL - platform bootstrap",
            SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
            logicalWidth, logicalHeight, windowFlags),
        SDL_DestroyWindow);
    if (!window) {
        return reportSdlError("SDL_CreateWindow");
    }

    const Uint32 rendererFlags = smokeTest
        ? SDL_RENDERER_SOFTWARE
        : SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC;
    std::unique_ptr<SDL_Renderer, decltype(&SDL_DestroyRenderer)> renderer(
        SDL_CreateRenderer(window.get(), -1, rendererFlags), SDL_DestroyRenderer);
    if (!renderer && !smokeTest) {
        std::cerr << "Accelerated renderer unavailable: " << SDL_GetError()
                  << "; trying software rendering\n";
        renderer.reset(SDL_CreateRenderer(window.get(), -1, SDL_RENDERER_SOFTWARE));
    }
    if (!renderer) {
        return reportSdlError("SDL_CreateRenderer");
    }
    if (SDL_RenderSetLogicalSize(renderer.get(), logicalWidth, logicalHeight) != 0) {
        return reportSdlError("SDL_RenderSetLogicalSize");
    }

    SDL_RendererInfo rendererInfo{};
    if (SDL_GetRendererInfo(renderer.get(), &rendererInfo) != 0) {
        return reportSdlError("SDL_GetRendererInfo");
    }
    SDL_version sdlVersion{};
    SDL_GetVersion(&sdlVersion);
    std::cout << "SDL " << static_cast<int>(sdlVersion.major) << '.'
              << static_cast<int>(sdlVersion.minor) << '.'
              << static_cast<int>(sdlVersion.patch) << '\n';
    std::cout << "Platform bootstrap, " << sizeof(void*) * 8 << "-bit pointers, "
              << "renderer " << rendererInfo.name << '\n';

    bool running = true;
    int smokeFrames = 0;
    const Uint64 startCounter = SDL_GetPerformanceCounter();
    while (running) {
        SDL_Event event{};
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT ||
                (event.type == SDL_KEYDOWN && event.key.keysym.sym == SDLK_ESCAPE)) {
                running = false;
            }
        }
        if (!running) {
            break;
        }

        if (SDL_SetRenderDrawColor(renderer.get(), 24, 28, 32, 255) != 0) {
            return reportSdlError("SDL_SetRenderDrawColor");
        }
        if (SDL_RenderClear(renderer.get()) != 0) {
            return reportSdlError("SDL_RenderClear");
        }
        SDL_RenderPresent(renderer.get());

        // Exercise the same event-driven exit used by a visible window.
        if (smokeTest && ++smokeFrames == 3) {
            SDL_Event quitEvent{};
            quitEvent.type = SDL_QUIT;
            if (SDL_PushEvent(&quitEvent) != 1) {
                return reportSdlError("SDL_PushEvent");
            }
        }
        SDL_Delay(1);
    }

    if (smokeTest) {
        if (smokeFrames != 3 || SDL_GetPerformanceFrequency() == 0 ||
            SDL_GetPerformanceCounter() <= startCounter) {
            std::cerr << "Platform smoke test failed\n";
            return 1;
        }
        std::cout << "Platform smoke test passed (3 frames, timer, quit event)\n";
    }
    return 0;
}

} // namespace

int main(int argc, char** argv)
{
    bool smokeTest = false;
    if (argc == 2 && std::string_view(argv[1]) == "--smoke-test") {
        smokeTest = true;
    } else if (argc != 1) {
        std::cerr << "Usage: dynomite-sdl [--smoke-test]\n";
        return 2;
    }

    SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER | SDL_INIT_EVENTS) != 0) {
        const int result = reportSdlError("SDL_Init");
        SDL_Quit();
        return result;
    }
    const int result = runPlatform(smokeTest);
    SDL_Quit();
    return result;
}
