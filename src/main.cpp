#include <SDL.h>
#include "image_loader.h"

#include <algorithm>
#include <iostream>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {

int reportSdlError(const char* operation)
{
    std::cerr << operation << " failed: " << SDL_GetError() << '\n';
    return 1;
}

struct Options {
    bool smokeTest = false;
    bool verifyImages = false;
    std::filesystem::path dataDirectory = "data-original";
    std::string imageName;
};

Options parseOptions(int argc, char** argv)
{
    Options options;
    for (int index = 1; index < argc; ++index) {
        const std::string_view argument(argv[index]);
        if (argument == "--smoke-test") {
            options.smokeTest = true;
        } else if (argument == "--verify-images") {
            options.verifyImages = true;
        } else if ((argument == "--data-dir" || argument == "--image") && index + 1 < argc) {
            const std::string value(argv[++index]);
            if (argument == "--data-dir") {
                options.dataDirectory = std::filesystem::u8path(value);
            } else {
                options.imageName = value;
            }
        } else {
            throw std::invalid_argument("Usage: dynomite-sdl [--smoke-test] [--data-dir PATH] "
                                        "[--image RESOURCE | --verify-images]");
        }
    }
    if (options.verifyImages && (!options.imageName.empty() || options.smokeTest)) {
        throw std::invalid_argument("--verify-images runs separately from image preview and smoke test");
    }
    return options;
}

int verifyImages(const ImageLoader& loader)
{
    const auto names = loader.imageNames();
    if (names.empty()) {
        throw std::runtime_error("No JPEG, PNG or GIF files in the data directory");
    }
    int failures = 0;
    for (const auto& name : names) {
        try {
            // Explicit names test every file. Stems also exercise mixed-format masks.
            loader.load(name, false);
            auto stem = std::filesystem::u8path(name);
            stem.replace_extension();
            loader.load(stem.generic_u8string());
        } catch (const std::exception& error) {
            std::cerr << name << ": " << error.what() << '\n';
            ++failures;
        }
    }
    std::cout << "Verified " << names.size() << " image files and extension-free resources, "
              << failures << " failures\n";
    return failures == 0 ? 0 : 1;
}

int runPlatform(const Options& options)
{
    const bool smokeTest = options.smokeTest;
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

    std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)> texture(nullptr, SDL_DestroyTexture);
    SDL_Rect destination{};
    if (!options.imageName.empty()) {
        ImageLoader loader(options.dataDirectory);
        const auto image = loader.load(options.imageName);
        if (image.width > std::numeric_limits<int>::max() / 4) {
            throw std::runtime_error("Image pitch exceeds the SDL limit");
        }
        texture.reset(SDL_CreateTexture(renderer.get(), SDL_PIXELFORMAT_ARGB8888,
            SDL_TEXTUREACCESS_STATIC, image.width, image.height));
        if (!texture || SDL_UpdateTexture(texture.get(), nullptr, image.pixels.data(), image.width * 4) != 0 ||
            SDL_SetTextureBlendMode(texture.get(), SDL_BLENDMODE_BLEND) != 0) {
            return reportSdlError("Image texture upload");
        }
        const double scale = std::min({1.0, double(logicalWidth) / image.width,
                                     double(logicalHeight) / image.height});
        destination.w = std::max(1, static_cast<int>(image.width * scale));
        destination.h = std::max(1, static_cast<int>(image.height * scale));
        destination.x = (logicalWidth - destination.w) / 2;
        destination.y = (logicalHeight - destination.h) / 2;
        std::cout << "Loaded " << options.imageName << " (" << image.width << 'x' << image.height << ")\n";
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
        if (texture && SDL_RenderCopy(renderer.get(), texture.get(), nullptr, &destination) != 0) {
            return reportSdlError("SDL_RenderCopy");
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
    Options options;
    try {
        options = parseOptions(argc, argv);
    } catch (const std::invalid_argument& error) {
        std::cerr << error.what() << '\n';
        return 2;
    }

    SDL_SetMainReady();
    const Uint32 initializationFlags = options.verifyImages ? 0 :
        SDL_INIT_VIDEO | SDL_INIT_TIMER | SDL_INIT_EVENTS;
    if (SDL_Init(initializationFlags) != 0) {
        const int result = reportSdlError("SDL_Init");
        SDL_Quit();
        return result;
    }
    int result = 1;
    try {
        if (options.verifyImages) {
            result = verifyImages(ImageLoader(options.dataDirectory));
        } else {
            result = runPlatform(options);
        }
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
    }
    SDL_Quit();
    return result;
}
