#include "ui_bridge.h"
#include "title_preview.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace {
void expect(bool condition, const char* message)
{
    if (!condition) {
        throw std::runtime_error(message);
    }
}

struct Listener : Sexy::ButtonListener {
    int presses = 0, releases = 0, ticks = 0, enters = 0, leaves = 0;
    int x = 0, y = 0;
    void ButtonPress(int) override { ++presses; }
    void ButtonDepress(int) override { ++releases; }
    void ButtonDownTick(int) override { ++ticks; }
    void ButtonMouseEnter(int) override { ++enters; }
    void ButtonMouseLeave(int) override { ++leaves; }
    void ButtonMouseMove(int, int localX, int localY) override { x = localX; y = localY; }
};

SDL_Event pointer(Uint32 type, int x, int y, Uint32 windowId = 7, Uint8 button = SDL_BUTTON_LEFT)
{
    SDL_Event event{};
    event.type = type;
    if (type == SDL_MOUSEMOTION) {
        event.motion.windowID = windowId;
        event.motion.x = x;
        event.motion.y = y;
    } else {
        event.button.windowID = windowId;
        event.button.x = x;
        event.button.y = y;
        event.button.button = button;
        event.button.clicks = 1;
    }
    return event;
}

void testInput()
{
    Listener listener;
    Sexy::HyperlinkWidget widget(2, listener);
    widget.Resize(10, 20, 40, 30);
    WidgetHost host(7);
    host.add(widget);
    host.setFocused(true);
    host.handleEvent(pointer(SDL_MOUSEMOTION, 13, 24));
    expect(widget.mIsOver && listener.enters == 1 && listener.x == 3 && listener.y == 4,
        "Hover or local-coordinate translation failed");
    host.handleEvent(pointer(SDL_MOUSEBUTTONDOWN, 13, 24));
    host.update();
    expect(widget.IsButtonDown() && listener.presses == 1 && listener.ticks == 1,
        "Press/update dispatch failed");
    host.handleEvent(pointer(SDL_MOUSEMOTION, 50, 24));
    host.update();
    expect(!widget.IsButtonDown() && widget.mIsDown && listener.leaves == 1 && listener.ticks == 1,
        "Drag outside failed to retain capture or clear hover");
    host.handleEvent(pointer(SDL_MOUSEBUTTONUP, 50, 24));
    expect(listener.releases == 0 && !widget.mIsDown, "Release outside activates button");

    host.handleEvent(pointer(SDL_MOUSEBUTTONDOWN, 13, 24));
    host.handleEvent(pointer(SDL_MOUSEMOTION, 100, 100));
    host.handleEvent(pointer(SDL_MOUSEMOTION, 13, 24));
    host.handleEvent(pointer(SDL_MOUSEBUTTONUP, 13, 24));
    expect(listener.releases == 1, "Drag back inside did not activate button");
    host.handleEvent(pointer(SDL_MOUSEBUTTONUP, 13, 24));
    expect(listener.releases == 1, "Release without press activates button");
    host.handleEvent(pointer(SDL_MOUSEBUTTONDOWN, 13, 24));
    host.setFocused(false);
    expect(!widget.mIsDown && !widget.mIsOver, "Focus loss leaves capture/hover active");
    host.setFocused(true);
    host.handleEvent(pointer(SDL_MOUSEBUTTONUP, 13, 24));
    expect(listener.releases == 1, "Focus recovery replays cancelled click");
    const int presses = listener.presses;
    host.handleEvent(pointer(SDL_MOUSEBUTTONDOWN, 13, 24, 8));
    host.handleEvent(pointer(SDL_MOUSEBUTTONDOWN, 13, 24, 7, SDL_BUTTON_RIGHT));
    expect(listener.presses == presses, "Foreign-window or unsupported mouse button accepted");
    host.handleEvent(pointer(SDL_MOUSEBUTTONDOWN, 13, 24));
    widget.mDisabled = true;
    host.update();
    host.handleEvent(pointer(SDL_MOUSEBUTTONUP, 13, 24));
    expect(listener.releases == 1 && !widget.mIsDown, "Disabled captured widget activates");
    widget.mDisabled = false;
    widget.mVisible = false;
    host.handleEvent(pointer(SDL_MOUSEBUTTONDOWN, 13, 24));
    expect(!widget.mIsDown, "Invisible widget accepts input");
    widget.mVisible = true;
    Listener upperListener;
    Sexy::HyperlinkWidget upper(3, upperListener);
    upper.Resize(10, 20, 40, 30);
    host.add(upper);
    host.setFocused(true);
    host.handleEvent(pointer(SDL_MOUSEBUTTONDOWN, 13, 24));
    host.handleEvent(pointer(SDL_MOUSEBUTTONUP, 13, 24));
    expect(upperListener.releases == 1 && listener.releases == 1, "Top widget does not receive input");
}

class TestDirectory {
public:
    explicit TestDirectory(const std::filesystem::path& parent)
    {
        path = std::filesystem::absolute(parent) / ("ui-test-" +
            std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        expect(std::filesystem::create_directory(path), "Cannot create UI fixture directory");
    }
    ~TestDirectory() { std::error_code error; std::filesystem::remove_all(path, error); }
    std::filesystem::path path;
};

void testDrawing(const std::filesystem::path& fixtures, const std::filesystem::path& parent)
{
    TestDirectory directory(parent);
    std::filesystem::copy_file(fixtures / "base.png", directory.path / "atlas.png");
    {
        std::ofstream output(directory.path / "font.txt");
        output << "CreateLayer Main; LayerSetImage Main 'atlas.png'; LayerSetAscent Main 1;"
            "LayerSetCharWidths Main ('A') (2); LayerSetImageMap Main ('A') ((0,0,1,1));";
        expect(bool(output), "Cannot write UI font fixture");
    }
    const ImageLoader resources(directory.path);
    std::unique_ptr<SDL_Surface, decltype(&SDL_FreeSurface)> surface(
        SDL_CreateRGBSurfaceWithFormat(0, 20, 20, 32, SDL_PIXELFORMAT_ARGB8888), SDL_FreeSurface);
    expect(bool(surface), SDL_GetError());
    std::unique_ptr<SDL_Renderer, decltype(&SDL_DestroyRenderer)> renderer(
        SDL_CreateSoftwareRenderer(surface.get()), SDL_DestroyRenderer);
    expect(bool(renderer), SDL_GetError());
    SdlUiFont font(renderer.get(), BitmapFont::load(resources, "font.txt"));
    Listener listener;
    Sexy::HyperlinkWidget widget(2, listener);
    widget.mFont = &font;
    widget.mLabel = "A";
    widget.mColor = {255, 255, 0, 255};
    widget.Resize(5, 6, 8, 7);
    WidgetHost host(7);
    host.add(widget);
    const auto draw = [&] {
        expect(SDL_SetRenderDrawColor(renderer.get(), 0, 0, 0, 255) == 0, SDL_GetError());
        expect(SDL_RenderClear(renderer.get()) == 0, SDL_GetError());
        host.draw(renderer.get());
        std::array<std::uint32_t, 400> pixels{};
        expect(SDL_RenderReadPixels(renderer.get(), nullptr, SDL_PIXELFORMAT_ARGB8888,
            pixels.data(), 20 * sizeof(std::uint32_t)) == 0, SDL_GetError());
        return pixels;
    };
    auto pixels = draw();
    expect(pixels[12 * 20 + 8] == 0xffffff00u && pixels[12 * 20 + 9] == 0xffffff00u,
        "Normal link color, underline width or position differs");
    expect(pixels[12 * 20 + 7] == 0xff000000u && pixels[12 * 20 + 10] == 0xff000000u,
        "Underline draws beyond the label");
    expect(pixels[8 * 20 + 8] != 0xff000000u && pixels[7 * 20 + 8] == 0xff000000u,
        "Font baseline or widget translation differs");
    host.setFocused(true);
    host.handleEvent(pointer(SDL_MOUSEMOTION, 8, 9));
    pixels = draw();
    expect(pixels[12 * 20 + 8] == 0xffffffffu, "Hover link color differs");
    widget.mVisible = false;
    pixels = draw();
    expect(pixels[12 * 20 + 8] == 0xff000000u, "Hidden widget draws");

    const UiImage atlas(renderer.get(), Image{2, 1, {0xffff0000u, 0xff00ff00u}});
    AtlasButton button(0, listener, atlas, {0,0,1,1}, {1,0,1,1});
    button.Resize(3, 4, 2, 2);
    host.add(button);
    pixels = draw();
    expect(pixels[4 * 20 + 3] == 0xffff0000u, "Normal atlas crop or translation differs");
    host.handleEvent(pointer(SDL_MOUSEMOTION, 3, 4));
    pixels = draw();
    expect(pixels[4 * 20 + 3] == 0xff00ff00u, "Hover atlas crop differs");
    host.handleEvent(pointer(SDL_MOUSEBUTTONDOWN, 3, 4));
    pixels = draw();
    expect(pixels[5 * 20 + 4] == 0xff00ff00u && pixels[4 * 20 + 3] == 0xff000000u,
        "Pressed atlas image is not shifted by one pixel");
}

void originalTitleCapture(const std::filesystem::path& data, const std::filesystem::path& parent)
{
    std::unique_ptr<SDL_Surface, decltype(&SDL_FreeSurface)> surface(
        SDL_CreateRGBSurfaceWithFormat(0, 640, 480, 32, SDL_PIXELFORMAT_ARGB8888), SDL_FreeSurface);
    expect(bool(surface), SDL_GetError());
    std::unique_ptr<SDL_Renderer, decltype(&SDL_DestroyRenderer)> renderer(
        SDL_CreateSoftwareRenderer(surface.get()), SDL_DestroyRenderer);
    expect(bool(renderer), SDL_GetError());
    const ImageLoader resources(data);
    TitlePreview title(renderer.get(), 7, resources, "properties/default.xml");
    expect(title.progress() == 0 && !title.ready(), "Menu resources loaded before update");
    title.handleEvent(pointer(SDL_MOUSEBUTTONDOWN, 320, 450), true);
    title.handleEvent(pointer(SDL_MOUSEBUTTONUP, 320, 450), true);
    title.update();
    expect(!title.showingMenu() && title.progress() > 0 && title.progress() < 1,
        "Play was enabled before loading finished or progress did not advance");
    for (unsigned step = 0; step < 16 && !title.ready(); ++step) { title.update(); }
    expect(title.ready() && title.progress() == 1, "Menu loading did not finish");
    title.handleEvent(pointer(SDL_MOUSEBUTTONDOWN, 320, 450), true);
    title.handleEvent(SDL_Event{}, false);
    title.handleEvent(pointer(SDL_MOUSEBUTTONUP, 320, 450), true);
    title.update();
    expect(!title.showingMenu(), "Focus recovery replays a cancelled Play click");
    title.draw();
    const auto imagePath = parent / "title-preview.bmp";
    expect(SDL_SaveBMP(surface.get(), imagePath.u8string().c_str()) == 0, SDL_GetError());
    title.handleEvent(pointer(SDL_MOUSEBUTTONDOWN, 320, 450), true);
    title.handleEvent(pointer(SDL_MOUSEBUTTONUP, 320, 450), true);
    expect(!title.showingMenu(), "Screen changed inside a widget callback");
    title.update();
    expect(title.showingMenu(), "Play did not enter IntroScreen");
    title.draw();
    const auto menuPath = parent / "menu-preview.bmp";
    expect(SDL_SaveBMP(surface.get(), menuPath.u8string().c_str()) == 0, SDL_GetError());
    title.handleEvent(pointer(SDL_MOUSEMOTION, 400, 270), true);
    expect(title.menuSelection() == 0, "Hover changed the menu selection");
    title.handleEvent(pointer(SDL_MOUSEBUTTONDOWN, 400, 270), true);
    expect(title.menuSelection() == 1, "Press did not select Continue");
    title.handleEvent(pointer(SDL_MOUSEBUTTONUP, 400, 270), true);
    title.handleEvent(pointer(SDL_MOUSEBUTTONDOWN, 60, 170), true);
    title.handleEvent(pointer(SDL_MOUSEBUTTONUP, 60, 170), true);
    title.update();
    expect(title.menuSelection() == 0, "Sidebar New Game does not reset initial selection");
    const auto click = [&](int x, int y) {
        title.handleEvent(pointer(SDL_MOUSEBUTTONDOWN, x, y), true);
        title.handleEvent(pointer(SDL_MOUSEBUTTONUP, x, y), true);
        title.update();
    };
    const auto capture = [&](const char* name) {
        title.draw();
        expect(SDL_SaveBMP(surface.get(), (parent / name).u8string().c_str()) == 0, SDL_GetError());
    };
    title.handleEvent(pointer(SDL_MOUSEBUTTONDOWN, 480, 430), true);
    expect(title.menuPage() == IntroPage::Main, "Next activates before release");
    title.handleEvent(pointer(SDL_MOUSEBUTTONUP, 480, 430), true);
    expect(title.menuPage() == IntroPage::Main, "Menu page changes inside callback");
    title.update();
    expect(title.menuPage() == IntroPage::Modes && title.gameMode() == GameMode::Endless,
        "Next did not open mode selection with default Endless");
    capture("modes-preview.bmp");
    title.handleEvent(pointer(SDL_MOUSEBUTTONDOWN, 480, 430), true);
    title.handleEvent(SDL_Event{}, false);
    title.handleEvent(pointer(SDL_MOUSEBUTTONUP, 480, 430), true);
    title.update();
    expect(title.menuPage() == IntroPage::Modes, "Focus loss does not cancel Next");
    click(480, 430);
    expect(title.menuPage() == IntroPage::Difficulty, "Endless does not open difficulty selection");
    capture("difficulty-preview.bmp");
    click(400, 330);
    expect(title.difficulty() == 3, "Hard difficulty hit region is misplaced");
    click(370, 430);
    expect(title.menuPage() == IntroPage::Modes && title.gameMode() == GameMode::Endless,
        "Back lost the mode selection");
    title.handleEvent(pointer(SDL_MOUSEMOTION, 400, 280), true);
    expect(title.gameMode() == GameMode::Endless, "Hover selects a mode");
    click(400, 280);
    expect(title.gameMode() == GameMode::Fossil && title.menuPage() == IntroPage::Modes,
        "Fossil mode hit region or selection behavior differs");
    click(480, 430);
    expect(title.menuPage() == IntroPage::FossilRules, "Fossil does not open Strategic/Panic selection");
    capture("fossil-rules-preview.bmp");
    click(400, 270);
    expect(title.fossilRule() == 1, "Panic hit region is misplaced");
    click(370, 430);
    expect(title.menuPage() == IntroPage::Modes && title.gameMode() == GameMode::Fossil,
        "Back lost Fossil configuration");
    click(400, 350);
    expect(title.gameMode() == GameMode::TimeTrial && title.menuPage() == IntroPage::Modes,
        "Time Trial hit region differs");
    // Re-selecting the same choice advances on press, matching 0x424740.
    title.handleEvent(pointer(SDL_MOUSEBUTTONDOWN, 400, 350), true);
    title.update();
    expect(title.menuPage() == IntroPage::Difficulty && title.difficulty() == 3,
        "Repeated choice does not advance or lost difficulty");
    title.handleEvent(pointer(SDL_MOUSEBUTTONUP, 480, 430), true);
    title.update();
    expect(title.menuPage() == IntroPage::Difficulty, "Old-page release activates a new-page control");
    click(370, 430);
    click(400, 210);
    expect(title.gameMode() == GameMode::Stomped, "Stomped hit region differs");
    click(370, 430);
    expect(title.menuPage() == IntroPage::Main, "Back does not return to the initial page");
    std::cout << "Original title drawing captured to " << imagePath.u8string() << '\n';
}
} // namespace

int main(int argc, char** argv)
{
    SDL_SetMainReady();
    if (SDL_Init(0) != 0) { std::cerr << SDL_GetError() << '\n'; return 1; }
    int result = 1;
    try {
        expect(argc == 3 || argc == 4, "Expected fixture source, temporary directory and optional original data");
        testInput();
        testDrawing(std::filesystem::u8path(argv[1]), std::filesystem::u8path(argv[2]));
        if (argc == 4) {
            originalTitleCapture(std::filesystem::u8path(argv[3]), std::filesystem::u8path(argv[2]));
        }
        std::cout << "UI input, hyperlink layout and SDL drawing checks passed\n";
        result = 0;
    } catch (const std::exception& error) { std::cerr << error.what() << '\n'; }
    SDL_Quit();
    return result;
}
