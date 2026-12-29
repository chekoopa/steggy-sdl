#include "game_audio.h"
#include <SDL.h>
#include "image_loader.h"
#include "bitmap_font.h"
#include "properties.h"
#include "text_renderer.h"
#include "platform_loop.h"
#include "title_preview.h"

#include <algorithm>
#include <array>
#include <charconv>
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
    bool verifyFonts = false;
    bool titlePreview = false;
    std::filesystem::path dataDirectory = "data-original";
    std::string imageName;
    std::string fontName;
    std::optional<std::string> text;
    std::string stringId;
    std::string propertiesFile = "properties/default.xml";
    std::string nativeSave;
    int wrapWidth = 600;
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
        } else if (argument == "--verify-fonts") {
            options.verifyFonts = true;
        } else if (argument == "--title-preview") {
            options.titlePreview = true;
        } else if ((argument == "--data-dir" || argument == "--image" || argument == "--font" ||
                    argument == "--text" || argument == "--string-id" || argument == "--properties" ||
                    argument == "--wrap-width" || argument == "--native-save") && index + 1 < argc) {
            const std::string value(argv[++index]);
            if (argument == "--data-dir") {
                options.dataDirectory = std::filesystem::u8path(value);
            } else if (argument == "--native-save") {
                options.nativeSave = value;
                options.titlePreview = true;
            } else if (argument == "--image") {
                options.imageName = value;
            } else if (argument == "--font") {
                options.fontName = value;
            } else if (argument == "--text") {
                options.text = value;
            } else if (argument == "--string-id") {
                options.stringId = value;
            } else if (argument == "--properties") {
                options.propertiesFile = value;
            } else {
                const auto parsed = std::from_chars(value.data(), value.data() + value.size(), options.wrapWidth);
                if (parsed.ec != std::errc{} || parsed.ptr != value.data() + value.size() || options.wrapWidth < 0) {
                    throw std::invalid_argument("--wrap-width requires a nonnegative integer");
                }
            }
        } else {
            throw std::invalid_argument("Usage: dynomite-sdl [--smoke-test] [--data-dir PATH] "
                "[--image RESOURCE] [--font DESCRIPTOR] [--text TEXT | --string-id ID] "
                "[--properties XML] [--wrap-width PIXELS] [--verify-images] [--verify-fonts] [--title-preview] [--native-save RESOURCE]");
        }
    }
    if (options.text && !options.stringId.empty()) {
        throw std::invalid_argument("Choose --text or --string-id");
    }
    if ((options.verifyImages || options.verifyFonts) && (!options.imageName.empty() ||
        !options.fontName.empty() || options.text || !options.stringId.empty() || options.smokeTest ||
        options.titlePreview)) {
        throw std::invalid_argument("Resource verification runs separately from preview and smoke test");
    }
    if (options.titlePreview && (!options.imageName.empty() || !options.fontName.empty() ||
        options.text || !options.stringId.empty())) {
        throw std::invalid_argument("Title preview runs separately from image/text preview");
    }
    if (options.fontName.empty() && (options.text || !options.stringId.empty())) {
        options.fontName = "data/TinyFont.txt";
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

int verifyFonts(const ImageLoader& resources, const std::string& propertiesFile)
{
    constexpr std::array<const char*, 6> descriptors = {
        "data/AnnounceFont.txt", "data/TinyFont.txt", "data/Whitefont.txt",
        "data/whitefont2.txt", "data/Whitefontsmall.txt", "data/WizardFont.txt"
    };
    int failures = 0;
    for (const auto* descriptor : descriptors) {
        try {
            const auto font = BitmapFont::load(resources, descriptor);
            const auto layout = font.layout("ABC abc 0123!?\nAB CD", 60);
            std::cout << descriptor << ", ascent " << font.ascent() << ", height " << font.height()
                      << ", line spacing " << font.lineSpacing() << ", sample lines " << layout.lines << '\n';
        } catch (const std::exception& error) {
            std::cerr << error.what() << '\n';
            ++failures;
        }
    }
    const auto properties = Properties::parse(resources.readText(propertiesFile));
    std::cout << "Loaded " << properties.stringCount() << " string properties and "
              << properties.arrayCount() << " string arrays\n";
    std::cout << "Verified " << descriptors.size() << " font descriptors, " << failures << " failures\n";
    return failures == 0 ? 0 : 1;
}

int runPlatform(const Options& options)
{
    const bool smokeTest = options.smokeTest;
    // These are the common framework's defaults. Game-specific setup is pending.
    constexpr int logicalWidth = 640;
    constexpr int logicalHeight = 480;
    GameSettings settings;
    std::filesystem::path settingsPath;
    if (options.titlePreview) {
        char* base = SDL_GetBasePath();
        if (!base) { return reportSdlError("SDL_GetBasePath"); }
        settingsPath = std::filesystem::u8path(base)/"dynomite-sdl.settings";
        SDL_free(base);
        try { settings = loadGameSettings(settingsPath); }
        catch (const std::exception& e) { std::cerr << "Could not load settings: " << e.what() << '\n'; }
        if (smokeTest) { settings.fullscreen = false; settings.customCursors = false; }
    }
    const Uint32 windowFlags = smokeTest ? Uint32(SDL_WINDOW_HIDDEN) : Uint32(SDL_WINDOW_RESIZABLE) |
        (settings.fullscreen ? Uint32(SDL_WINDOW_FULLSCREEN_DESKTOP) : 0u);
    struct CursorRestore {
        int original = SDL_ShowCursor(SDL_QUERY);
        ~CursorRestore() { SDL_ShowCursor(original); }
    } cursorRestore;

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
    std::optional<ImageLoader> resources;
    if (!options.imageName.empty() || !options.fontName.empty() || options.titlePreview) {
        resources.emplace(options.dataDirectory);
    }

    std::unique_ptr<GameAudio> audio;
    std::unique_ptr<TitlePreview> titlePreview;
    if (options.titlePreview) {
        audio = std::make_unique<GameAudio>(*resources,settings);
        titlePreview = std::make_unique<TitlePreview>(renderer.get(), SDL_GetWindowID(window.get()),
            *resources, options.propertiesFile,settings,[&](const GameSettings& proposed) {
                const Uint32 previous = SDL_GetWindowFlags(window.get())&SDL_WINDOW_FULLSCREEN_DESKTOP;
                const Uint32 requested = proposed.fullscreen ? Uint32(SDL_WINDOW_FULLSCREEN_DESKTOP) : 0u;
                if (requested != previous && SDL_SetWindowFullscreen(window.get(),requested) != 0) {
                    std::cerr << "Could not change fullscreen: " << SDL_GetError() << '\n'; return false;
                }
                try { saveGameSettings(settingsPath,proposed); }
                catch (const std::exception& e) {
                    SDL_SetWindowFullscreen(window.get(),previous);
                    std::cerr << "Could not save settings: " << e.what() << '\n'; return false;
                }
                SDL_ShowCursor(proposed.customCursors ? SDL_DISABLE : SDL_ENABLE);
                return true;
            },[](const std::string& url) { return SDL_OpenURL(url.c_str()) == 0; },settingsPath.parent_path()/"dynomite-sdl-scores",settingsPath.parent_path()/"dynomite-sdl-save"/"stomped.dsv");
        titlePreview->setAudio(audio.get());
        SDL_ShowCursor(settings.customCursors ? SDL_DISABLE : SDL_ENABLE);
        if (!options.nativeSave.empty()) { titlePreview->loadNativeSave(options.nativeSave); }
        std::cout << "Title -> IntroScreen preview (loading, modes, difficulty, Fossil rules)\n";
    }
    SDL_Rect destination{};
    if (!options.imageName.empty()) {
        const auto image = resources->load(options.imageName);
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

    std::unique_ptr<TextRenderer> textRenderer;
    TextLayout textLayout;
    if (!options.fontName.empty()) {
        const auto font = BitmapFont::load(*resources, options.fontName);
        std::string text = options.text.value_or("ABC abc 0123!?");
        if (!options.stringId.empty()) {
            const auto properties = Properties::parse(resources->readText(options.propertiesFile));
            text = properties.string(options.stringId);
        }
        textLayout = font.layout(text, options.wrapWidth);
        textRenderer = std::make_unique<TextRenderer>(renderer.get(), font);
        std::cout << "Loaded font " << options.fontName << ", ascent " << font.ascent()
                  << ", height " << font.height() << ", text " << textLayout.width << 'x'
                  << textLayout.height << ", " << textLayout.lines << " lines\n";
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

    PlatformState platform(SDL_GetWindowID(window.get()),
        (SDL_GetWindowFlags(window.get()) & SDL_WINDOW_INPUT_FOCUS) != 0);
    UpdateClock updateClock(SDL_GetTicks64());
    const auto syncAudio = [&] {
        if (!audio || !titlePreview) { return; }
        audio->volume(titlePreview->options() ? titlePreview->options()->settings() : titlePreview->settings());
        audio->pause(!platform.focused() || titlePreview->paused(),!platform.focused());
    };
    syncAudio();
    const auto handleEvent = [&](const SDL_Event& event) {
        platform.handleEvent(event);
        syncAudio();
        if (titlePreview) {
            const bool wasPaused = titlePreview->paused();
            titlePreview->handleEvent(event, platform.focused());
            syncAudio();
            if (wasPaused != titlePreview->paused()) {
                // Discard any queued/partial game time at either pause boundary.
                updateClock.beginFrame(SDL_GetTicks64(), true);
            }
        } else if (event.type == SDL_KEYDOWN && event.key.windowID == SDL_GetWindowID(window.get()) &&
            platform.focused() && event.key.keysym.sym == SDLK_ESCAPE) {
            platform.requestQuit(); // Escape still closes standalone resource diagnostics.
        }
        if (event.type == SDL_APP_WILLENTERBACKGROUND ||
            event.type == SDL_APP_DIDENTERBACKGROUND ||
            event.type == SDL_APP_DIDENTERFOREGROUND) {
            // Preserve a suspension even when both transitions arrive in one poll batch.
            updateClock.beginFrame(SDL_GetTicks64(), true);
        }
    };
    std::uint64_t updateCount = 0;
    int smokeFrames = 0;
    int smokeMenuFrames = 0;
    bool smokePlaySent = false;
    int smokeRouteStep = 0;
    const auto queueClick = [&](int x, int y) {
        SDL_Event focus{};
        focus.type = SDL_WINDOWEVENT;
        focus.window.windowID = SDL_GetWindowID(window.get());
        focus.window.event = SDL_WINDOWEVENT_FOCUS_GAINED;
        SDL_Event click{};
        click.type = SDL_MOUSEBUTTONDOWN;
        click.button.windowID = SDL_GetWindowID(window.get());
        click.button.button = SDL_BUTTON_LEFT;
        click.button.clicks = 1;
        click.button.x = x;
        click.button.y = y;
        if (SDL_PushEvent(&focus) != 1 || SDL_PushEvent(&click) != 1) { return false; }
        click.type = SDL_MOUSEBUTTONUP;
        return SDL_PushEvent(&click) == 1;
    };
    const Uint64 startCounter = SDL_GetPerformanceCounter();
    while (platform.running()) {
        SDL_Event event{};
        while (SDL_PollEvent(&event)) {
            handleEvent(event);
        }
        if (!platform.running()) {
            break;
        }
        updateClock.beginFrame(SDL_GetTicks64(), platform.suspended());
        if (platform.suspended()) {
            if (SDL_WaitEventTimeout(&event, 50)) {
                handleEvent(event);
            }
            continue;
        }
        while (updateClock.takeUpdate()) {
            if (titlePreview) {
                const bool wasPaused = titlePreview->paused();
                titlePreview->update();
                syncAudio();
                if (audio) { audio->update(); }
                if (wasPaused != titlePreview->paused()) { updateClock.beginFrame(SDL_GetTicks64(),true); }
                if (titlePreview->quitRequested()) { platform.requestQuit(); }
            }
            ++updateCount;
            if (!platform.running()) { break; }
        }
        if (!platform.running()) { break; }

        if (SDL_SetRenderDrawColor(renderer.get(), 24, 28, 32, 255) != 0) {
            return reportSdlError("SDL_SetRenderDrawColor");
        }
        if (SDL_RenderClear(renderer.get()) != 0) {
            return reportSdlError("SDL_RenderClear");
        }
        if (texture && SDL_RenderCopy(renderer.get(), texture.get(), nullptr, &destination) != 0) {
            return reportSdlError("SDL_RenderCopy");
        }
        if (textRenderer) {
            textRenderer->draw(textLayout, 20, 20);
        }
        if (titlePreview) {
            titlePreview->draw();
        }
        SDL_RenderPresent(renderer.get());

        // Exercise the same event-driven exit used by a visible window.
        if (smokeTest) {
            ++smokeFrames;
            if (titlePreview && titlePreview->showingMenu()) { ++smokeMenuFrames; }
            if (titlePreview && options.nativeSave.empty() && titlePreview->ready() && !smokePlaySent && smokeFrames >= 3) {
                if (!queueClick(320, 450)) { return reportSdlError("SDL_PushEvent"); }
                smokePlaySent = true;
            }
            if (titlePreview && options.nativeSave.empty() && titlePreview->showingMenu()) {
                const auto page = titlePreview->menuPage();
                if (smokeRouteStep == 0 && smokeMenuFrames >= 3) {
                    if (!queueClick(480, 430)) { return reportSdlError("SDL_PushEvent"); }
                    smokeRouteStep = 1;
                } else if (smokeRouteStep == 1 && page == IntroPage::Modes) {
                    if (!queueClick(480, 430)) { return reportSdlError("SDL_PushEvent"); }
                    smokeRouteStep = 2;
                } else if (smokeRouteStep == 2 && page == IntroPage::Difficulty) {
                    if (!queueClick(370, 430)) { return reportSdlError("SDL_PushEvent"); }
                    smokeRouteStep = 3;
                } else if (smokeRouteStep == 3 && page == IntroPage::Modes) {
                    if (!queueClick(370, 430)) { return reportSdlError("SDL_PushEvent"); }
                    smokeRouteStep = 4;
                } else if (smokeRouteStep == 4 && page == IntroPage::Main) {
                    if (!queueClick(75,430)) { return reportSdlError("SDL_PushEvent"); }
                    smokeRouteStep = 5;
                } else if (smokeRouteStep == 5 && titlePreview->exitConfirmation()) {
                    const auto button = titlePreview->exitConfirmation()->noBounds();
                    if (!queueClick(button.x+button.w/2,button.y+button.h/2)) { return reportSdlError("SDL_PushEvent"); }
                    smokeRouteStep = 6;
                } else if (smokeRouteStep == 6 && !titlePreview->showingExitConfirmation()) {
                    if (!queueClick(75,430)) { return reportSdlError("SDL_PushEvent"); }
                    smokeRouteStep = 7;
                } else if (smokeRouteStep == 7 && titlePreview->exitConfirmation()) {
                    const auto button = titlePreview->exitConfirmation()->yesBounds();
                    if (!queueClick(button.x+button.w/2,button.y+button.h/2)) { return reportSdlError("SDL_PushEvent"); }
                    smokeRouteStep = 8;
                }
            }
            if ((!titlePreview && smokeFrames == 3) || (!options.nativeSave.empty() && smokeFrames == 30)) {
                SDL_Event quitEvent{};
                quitEvent.type = SDL_QUIT;
                if (SDL_PushEvent(&quitEvent) != 1) {
                    return reportSdlError("SDL_PushEvent");
                }
            }
        }
        SDL_Delay(smokeTest ? UpdateClock::stepMilliseconds : 1);
    }

    if (smokeTest) {
        if ((!titlePreview && smokeFrames != 3) || updateCount == 0 ||
            (titlePreview && options.nativeSave.empty() && (!smokePlaySent || !titlePreview->showingMenu() || smokeRouteStep != 8 || !titlePreview->quitRequested())) ||
            (!options.nativeSave.empty() && (smokeFrames != 30 || !titlePreview->showingBoard())) ||
            SDL_GetPerformanceFrequency() == 0 ||
            SDL_GetPerformanceCounter() <= startCounter) {
            std::cerr << "Platform smoke test failed\n";
            return 1;
        }
        std::cout << "Platform smoke test passed (" << smokeFrames << " frames, " << updateCount
                  << " fixed updates, timer, " << (!options.nativeSave.empty() ? "native save -> board -> quit event" :
                      titlePreview ? "Play -> modes -> difficulty -> Back -> Exit No -> Exit Yes" : "quit event") << ")\n";
    }
    return 0;
}

} // namespace

int main(int argc, char** argv)
{
    Options options;
    try {
        options = parseOptions(argc, argv);
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 2;
    }

    SDL_SetMainReady();
    const Uint32 initializationFlags = (options.verifyImages || options.verifyFonts) ? 0 :
        SDL_INIT_VIDEO | SDL_INIT_TIMER | SDL_INIT_EVENTS;
    if (SDL_Init(initializationFlags) != 0) {
        const int result = reportSdlError("SDL_Init");
        SDL_Quit();
        return result;
    }
    int result = 1;
    try {
        if (options.verifyImages || options.verifyFonts) {
            const ImageLoader resources(options.dataDirectory);
            result = 0;
            if (options.verifyImages) {
                result |= verifyImages(resources);
            }
            if (options.verifyFonts) {
                result |= verifyFonts(resources, options.propertiesFile);
            }
        } else {
            result = runPlatform(options);
        }
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
    }
    SDL_Quit();
    return result;
}
