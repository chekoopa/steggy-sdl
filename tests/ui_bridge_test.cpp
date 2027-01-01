#include "ui_bridge.h"
#include "title_preview.h"
#include "platform_loop.h"
#include "native_stomped_save.h"
#include "native_save_fixture.h"

#include <chrono>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace {
bool writePhaseTraces = true;
void expect(bool condition, const char* message)
{
    if (!condition) {
        throw std::runtime_error(message);
    }
}
void clearFrame(SDL_Renderer* renderer)
{
    expect(SDL_SetRenderDrawColor(renderer,24,28,32,255) == 0 && SDL_RenderClear(renderer) == 0,SDL_GetError());
}
// Isolate established flight/score/pressure fixtures from the entrance clock.
// Separate scenarios below exercise the default new-game entrance through SDL.
StompedBoardPreview settledBoard(SDL_Renderer* renderer, Uint32 windowId, const ImageLoader& resources,
    StompedLevels levels, int difficulty, std::uint32_t seed = 24690)
{
    return StompedBoardPreview(renderer,windowId,resources,std::move(levels),difficulty,seed,
        StompedBoardPreview::Start::SettledSnapshot);
}
void settleRound(StompedBoardPreview& board)
{
    for (unsigned i = 0; i < 4000 && (board.enteringRound() || board.changingCharge() || board.grid().originY < board.round().grid.originY); ++i) {
        board.update();
    }
    expect(!board.enteringRound() && !board.changingCharge() && board.grid().originY >= board.round().grid.originY,
        "Round did not finish its geometry, charge swap and downward arrival");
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

struct RecordedAudio : AudioSink {
    std::vector<std::string> sounds;
    std::vector<MusicCue> musicCues;
    std::array<bool,2> loops{};
    void sound(const char* name) override { sounds.emplace_back(name); }
    void music(MusicCue cue) override { musicCues.push_back(cue); loops.fill(false); }
    void loop(SoundLoop which, bool enabled) override { loops.at(unsigned(which)) = enabled; }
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
SDL_Event key(SDL_Keycode symbol, Uint32 windowId = 7, Uint8 repeat = 0)
{
    SDL_Event event{};
    event.type = SDL_KEYDOWN;
    event.key.windowID = windowId;
    event.key.keysym.sym = symbol;
    event.key.repeat = repeat;
    return event;
}

void testInput()
{
    expect(StompedEndStats::rank(1500) == 0 && StompedEndStats::rank(1501) == 1 &&
        StompedEndStats::rank(150000) == 18 && StompedEndStats::rank(150001) == 19,
        "Stomped rank thresholds are not strict or differ from the native table");
    Listener listener;
    Sexy::HyperlinkWidget widget(2, listener);
    widget.Resize(10, 20, 40, 30);
    WidgetHost host(7);
    RecordedAudio audio; host.setAudio(&audio);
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
    expect(audio.sounds == std::vector<std::string>({"click","click"}),"Canceled/disabled/foreign clicks produced audio or accepted clicks were silent");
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
    expect(SDL_SetRenderDrawColor(renderer.get(), 0, 0, 0, 255) == 0, SDL_GetError());
    expect(SDL_RenderClear(renderer.get()) == 0, SDL_GetError());
    const SDL_Rect outer{2,2,15,15};
    expect(SDL_RenderSetClipRect(renderer.get(), &outer) == 0, SDL_GetError());
    {
        SdlUiGraphics clipped(renderer.get(), 3, 3);
        clipped.ClipRect(0, 0, 2, 2);
        clipped.SetColor({255,255,255,255});
        clipped.FillRect(-3, -3, 20, 20);
    }
    SDL_Rect restored{};
    SDL_RenderGetClipRect(renderer.get(), &restored);
    expect(SDL_RenderIsClipEnabled(renderer.get()) && restored.x == outer.x && restored.y == outer.y &&
        restored.w == outer.w && restored.h == outer.h, "Widget clip state was not restored");
    expect(SDL_RenderSetClipRect(renderer.get(), nullptr) == 0, SDL_GetError());
    expect(SDL_RenderReadPixels(renderer.get(), nullptr, SDL_PIXELFORMAT_ARGB8888,
        pixels.data(), 20 * sizeof(std::uint32_t)) == 0, SDL_GetError());
    expect(pixels[3 * 20 + 3] == 0xffffffffu && pixels[5 * 20 + 5] == 0xff000000u,
        "Local widget clip rectangle differs");
    SDL_SetRenderDrawColor(renderer.get(),0,0,0,255); SDL_RenderClear(renderer.get());
    {
        SdlUiGraphics polygon(renderer.get(),2,3);
        polygon.ClipRect(0,0,12,12);
        // A concave outline: the upper-right notch must remain unpainted.
        polygon.fillPolygon({{-5,-5},{10,-5},{10,4},{4,4},{4,10},{-5,10}},{255,0,0,120});
    }
    expect(SDL_RenderReadPixels(renderer.get(),nullptr,SDL_PIXELFORMAT_ARGB8888,
        pixels.data(),20*sizeof(std::uint32_t)) == 0,SDL_GetError());
    expect((pixels[5*20+5]&0xffffff) == 0x780000 && (pixels[10*20+10]&0xffffff) == 0 &&
        (pixels[2*20+5]&0xffffff) == 0,"Concave polygon alpha, local translation or clipping differs");
    SdlUiFont legacy(renderer.get(), BitmapFont::load(resources, "font.txt"), -1);
    expect(legacy.StringWidth("AA") == 2, "Legacy glyph advance adjustment differs");
    SDL_SetRenderDrawColor(renderer.get(), 0,0,0,255);
    SDL_RenderClear(renderer.get());
    legacy.draw("AA", 2, 3, {255,255,255,255});
    expect(SDL_RenderReadPixels(renderer.get(), nullptr, SDL_PIXELFORMAT_ARGB8888,
        pixels.data(), 20 * sizeof(std::uint32_t)) == 0, SDL_GetError());
    expect(pixels[2 * 20 + 2] != 0xff000000u && pixels[2 * 20 + 3] != 0xff000000u &&
        pixels[2 * 20 + 4] == 0xff000000u, "Legacy text spacing was not applied to drawing");

    // Real SDL drawing/input with synthetic EGG metadata, independent of game assets.
    std::unique_ptr<SDL_Surface, decltype(&SDL_FreeSurface)> panelSurface(
        SDL_CreateRGBSurfaceWithFormat(0, 640, 480, 32, SDL_PIXELFORMAT_ARGB8888), SDL_FreeSurface);
    expect(bool(panelSurface), SDL_GetError());
    std::unique_ptr<SDL_Renderer, decltype(&SDL_DestroyRenderer)> panelRenderer(
        SDL_CreateSoftwareRenderer(panelSurface.get()), SDL_DestroyRenderer);
    expect(bool(panelRenderer), SDL_GetError());
    SdlUiFont panelFont(panelRenderer.get(), BitmapFont::load(resources, "font.txt"));
    StompedCatalog catalog;
    for (unsigned i = 0; i < 6; ++i) {
        StompedSet set;
        set.name = "A";
        set.difficultyMask = i == 4 ? 4 : 7;
        set.thumbnail = Image{108,106,std::vector<std::uint32_t>(108 * 106, 0xff123456u)};
        catalog.sets.push_back(std::move(set));
    }
    IntroMenuState state;
    state.setStompedSets({7,7,7,7,4,7});
    state.release(7); state.commitTransition();
    state.press(3); state.release(7); state.commitTransition();
    expect(state.page() == IntroPage::StompedSets, "Synthetic catalog did not open");
    StompedPicker picker(panelRenderer.get(), catalog, state, panelFont, panelFont, "A");
    WidgetHost panelHost(7);
    panelHost.add(picker);
    panelHost.setFocused(true);
    SDL_SetRenderDrawColor(panelRenderer.get(), 0,0,0,255);
    SDL_RenderClear(panelRenderer.get());
    panelHost.draw(panelRenderer.get());
    expect(!SDL_RenderIsClipEnabled(panelRenderer.get()), "Picker left the renderer clipped");
    std::vector<std::uint32_t> panelPixels(640 * 480);
    expect(SDL_RenderReadPixels(panelRenderer.get(), nullptr, SDL_PIXELFORMAT_ARGB8888,
        panelPixels.data(), 640 * sizeof(std::uint32_t)) == 0, SDL_GetError());
    expect(panelPixels[399 * 640 + 340] == 0xff123456u && panelPixels[400 * 640 + 340] == 0xff000000u,
        "Thumbnails draw outside the picker panel");
    panelHost.handleEvent(pointer(SDL_MOUSEMOTION, 345, 160));
    SDL_Event wheel{};
    wheel.type = SDL_MOUSEWHEEL;
    wheel.wheel.windowID = 7;
    wheel.wheel.y = -10;
    panelHost.handleEvent(wheel);
    expect(picker.scrollOffset() == 160, "Picker wheel scrolling or bottom clamp differs");
    panelHost.handleEvent(pointer(SDL_MOUSEBUTTONDOWN, 345, 220));
    panelHost.handleEvent(pointer(SDL_MOUSEBUTTONUP, 345, 220));
    expect(state.stompedSet() == 4 && !state.transitionPending(), "Scrolled picker hit testing differs");
    panelHost.handleEvent(pointer(SDL_MOUSEBUTTONDOWN, 345, 220));
    expect(state.transitionPending(), "Repeated set choice does not advance");
    state.commitTransition();
    expect(state.page() == IntroPage::Difficulty && state.difficulty() == 3,
        "Selected set's difficulty mask was not applied");
    panelHost.setFocused(false);
    panelHost.handleEvent(wheel);
    expect(picker.scrollOffset() == 160, "Inactive picker accepts wheel input");
}

void testNativeActive(SDL_Renderer* renderer, const ImageLoader& resources, const NativeStompedSave& source,
    const std::filesystem::path& parent)
{
    using namespace native_fixture;
    const auto canonical = NativeStompedSave::parse(encode(source));
    expect(canonical.game.words == source.game.words && canonical.sling.words == source.sling.words && canonical.grid.cells == source.grid.cells,
        "Controlled native fixture did not preserve the source fields");
    TestDirectory directory(parent);
    auto idle = importNativeStomped(renderer,7,resources,source);
    const auto legacy = captureStomped(*idle.board,resources,idle.resource,idle.difficulty,1);
    const auto current = captureStomped(*idle.board,resources,idle.resource,idle.difficulty,7);
    expect(current.state.size() == legacy.state.size()+8 && current.state.size() ==
        captureStomped(*idle.board,resources,idle.resource,idle.difficulty,3).state.size()+7,"Legacy feeder/arrival layout changed");
    saveStomped(directory.path/"legacy.dsv",legacy);
    auto legacyBoard = restoreStomped(renderer,7,resources,readStomped(directory.path/"legacy.dsv"));
    expect(captureStomped(*legacyBoard,resources,idle.resource,idle.difficulty,7).state == current.state,
        "Version 1 simulation did not migrate to the current model");
    const auto v4 = captureStomped(*idle.board,resources,idle.resource,idle.difficulty,4);
    auto v4Board = restoreStomped(renderer,7,resources,v4);
    expect(v4.state.size()+6 == current.state.size() &&
        captureStomped(*v4Board,resources,idle.resource,idle.difficulty,7).state == current.state,
        "Version 4 did not default the new charge flash to absent");
    const auto v5 = captureStomped(*idle.board,resources,idle.resource,idle.difficulty,5);
    auto v5Board = restoreStomped(renderer,7,resources,v5);
    expect(v5.state.size()+5 == current.state.size() &&
        captureStomped(*v5Board,resources,idle.resource,idle.difficulty,7).state == current.state,
        "Version 5 did not default the new impulse and special alert fields");
    for (unsigned pending : {1u,5u,8u,9u,10u,20u}) {
        auto saved = source; saved.game.words[264] = pending;
        const auto& round = idle.board->round();
        unsigned index = 0;
        while (index < 256 && ((saved.sequence[index] >= 15 && saved.sequence[index] != 20) || round.extraSequence[index])) { ++index; }
        expect(index < 256,"Reward fixture has no eligible scripted charge");
        saved.game.words[1436] = index; saved.game.words[1440] = 255;
        saved.held.reset(); number(saved.feeder,16,160); saved.feeder.words[57] = saved.feeder.words[58] = 0;
        auto imported = importNativeStomped(renderer,7,resources,NativeStompedSave::parse(encode(saved)));
        auto& board = *imported.board;
        expect(board.pendingEggBonus() == pending,"Native pending reward was discarded on import");
        const auto snapshot = captureStomped(board,resources,imported.resource,imported.difficulty);
        saveStomped(directory.path/"reward.dsv",snapshot);
        auto resumed = restoreStomped(renderer,7,resources,readStomped(directory.path/"reward.dsv"));
        for (unsigned version = 1; version <= 8; ++version) {
            bool rejected = false;
            try { captureStomped(board,resources,imported.resource,imported.difficulty,version); } catch (const std::exception&) { rejected = true; }
            expect(rejected,"Legacy export silently dropped a pending reward");
        }
        board.update(); resumed->update();
        expect(board.pendingEggBonus() == 0 && board.feeder().held() && board.feeder().held()->egg.bonus >= 1 &&
            board.feeder().held()->egg.bonus <= 10 && (pending == 20 || board.feeder().held()->egg.bonus == pending),
            "Native pending reward did not reach the next eligible charge");
        expect(captureStomped(board,resources,imported.resource,imported.difficulty).state ==
            captureStomped(*resumed,resources,imported.resource,imported.difficulty).state,"Pending reward selection diverged after reload");
    }
    for (unsigned invalid : {11u,19u,21u,0xffffffffu}) {
        auto bad = source; bad.game.words[264] = invalid;
        bool rejected = false;
        try { importNativeStomped(renderer,7,resources,NativeStompedSave::parse(encode(bad))); } catch (const std::exception&) { rejected = true; }
        expect(rejected,"Malformed native pending bonus was accepted");
    }
    {
        auto saved = source; saved.game.words[264] = 0;
        saved.game.words[1436] = 256; saved.game.words[1440] = 255;
        saved.held.reset(); number(saved.feeder,16,160); saved.feeder.words[57] = saved.feeder.words[58] = 0;
        saved.scene = {scene(7,250,650)}; saved.scene[0].fields.words[24] = 0;
        auto game = importNativeStomped(renderer,7,resources,NativeStompedSave::parse(encode(saved)));
        game.board->update();
        expect(game.board->debris().hatchlings.empty() && game.board->pendingEggBonus() == 20 &&
            game.board->feeder().held() && game.board->feeder().held()->egg.bonus == 0,
            "Same-tick reward was applied before the original feeder selection");
    }
    std::vector<std::uint32_t> pixels(640*480), restoredPixels(640*480);
    for (unsigned kind = 0; kind < 8; ++kind) {
        auto s = source; s.game.words[364] = 1;
        if (kind == 0) {
            s.flights.push_back(flight(s.loaded->type,s.loaded->bonus,251,400,-.6f,-.8f));
            s.game.words[348] = s.game.words[352] = s.loaded->type;
            s.loaded.reset(); s.thrown = s.held; s.held.reset();
            number(s.feeder,16,0); number(s.feeder,24,4); number(s.feeder,28,-8);
        } else if (kind == 1) {
            s.flights = {flight(1,2,203,400,0,-1,false),flight(0,0,280,330,0,-1)};
        } else if (kind == 2) {
            s.loaded.reset(); s.thrown = NativeSavedEgg{0,0,1.1f,265.5f,445};
            number(s.feeder,24,4); number(s.feeder,28,2.25f);
        } else if (kind == 3 || kind == 4 || kind == 5) {
            number(s.feeder,16,kind == 4 ? 0.f : 160.f);
            s.game.words[1436] = 0;
            if (kind != 5) { s.held.reset(); }
            s.feeder.words[57] = kind == 4; s.feeder.words[58] = kind == 5;
        } else {
            s.sling.words[2724] = 1; s.sling.words[2732] = kind == 6 ? 55 : 2;
            if (kind == 6) { s.replacing = NativeSavedEgg{0,0,0,123,456}; }
            else { s.loaded = NativeSavedEgg{0,0,2.6f,260,450}; }
        }
        const auto bytes = encode(s);
        auto imported = importNativeStomped(renderer,7,resources,NativeStompedSave::parse(bytes));
        auto& board = *imported.board;
        if (kind == 1) {
            auto front = s; front.flights[0].words[32] = 1;
            auto frontGame = importNativeStomped(renderer,7,resources,NativeStompedSave::parse(encode(front)));
            frontGame.board->draw();
            expect(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),640*4) == 0,SDL_GetError());
            board.draw();
            expect(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,restoredPixels.data(),640*4) == 0,SDL_GetError());
            expect(pixels != restoredPixels,"Native projectile foreground flag did not change sling occlusion");
        }
        expect(board.flyingEggs() == s.flights.size() && board.hasLoadedEgg() == bool(s.loaded) &&
            bool(board.feeder().held()) == bool(s.held) && bool(board.feeder().thrown()) == bool(s.thrown) &&
            board.changingCharge() == s.sling.flag(2724),"An active native object disappeared on import");
        const auto snapshot = captureStomped(board,resources,imported.resource,imported.difficulty);
        saveStomped(directory.path/"active.dsv",snapshot);
        auto resumed = restoreStomped(renderer,7,resources,readStomped(directory.path/"active.dsv"));
        if (kind == 0) {
            const auto v1Flight = captureStomped(board,resources,imported.resource,imported.difficulty,1);
            expect(captureStomped(board,resources,imported.resource,imported.difficulty,7).state.size() ==
                v1Flight.state.size()+9,"Legacy projectile layout changed");
            resumed = restoreStomped(renderer,7,resources,v1Flight);
        }
        if (kind == 1 || kind == 4) {
            bool failed = false;
            try { captureStomped(board,resources,imported.resource,imported.difficulty,1); } catch (const std::exception&) { failed = true; }
            expect(failed,"Legacy export silently dropped a new simulation field");
        }
        for (unsigned tick = 0; tick <= 200; ++tick) {
            if (tick%25 == 0) {
                clearFrame(renderer); board.draw();
                expect(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),640*4) == 0,SDL_GetError());
                clearFrame(renderer); resumed->draw();
                expect(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,restoredPixels.data(),640*4) == 0,SDL_GetError());
                expect(pixels == restoredPixels,"Native projectile/feeder/replacement drawing diverged after portable reload");
                expect(captureStomped(board,resources,imported.resource,imported.difficulty).state ==
                    captureStomped(*resumed,resources,imported.resource,imported.difficulty).state,
                    "Native projectile/feeder/replacement simulation diverged after portable reload");
            }
            if (tick == 200) { break; }
            board.update(); resumed->update();
            if (tick == 0) {
                if (kind == 0) {
                    expect(board.feeder().thrown() && board.feeder().thrown()->x == s.thrown->x+4 &&
                        board.feeder().thrown()->y == s.thrown->y-8 && board.feeder().hidden() == 8,"Native throw did not resume at its saved position and velocity");
                    bool failed = false;
                    try { captureStomped(board,resources,imported.resource,imported.difficulty,1); } catch (const std::exception&) { failed = true; }
                    expect(failed,"Crossing the board center did not move the projectile behind the sling");
                } else if (kind == 2) {
                    expect(board.hasLoadedEgg() && board.loadedType() == 0 && !board.feeder().thrown(),"Native thrown bomb did not reach the sling on the next tick");
                } else if (kind >= 3 && kind <= 5) {
                    expect(board.feeder().held() && board.feeder().hidden() == (kind == 4 ? 0.f : 168.f),"Native hide/select/invalidation clock was reset");
                    if (s.sequence[0] != 20) { expect(board.feeder().held()->egg.type == s.sequence[0],"Native deferred selection consumed the wrong queue entry"); }
                } else if (kind == 6) { expect(board.loadedType() == 0 && board.changingCharge(),"Pending native replacement did not switch on tick 56"); }
                else if (kind == 7) { expect(board.changingCharge(),"Native replacement ascent ended early"); }
            }
            if (kind == 7 && tick == 1) { expect(!board.changingCharge(),"Native replacement ascent did not end after two ticks"); }
            if (kind == 6 && tick == 56) { expect(!board.changingCharge(),"Native replacement did not complete its ascent"); }
        }
    }
    for (unsigned kind = 0; kind < 6; ++kind) {
        auto bad = source; bad.flights.push_back(flight(1,0,250,330,0,-1));
        if (kind == 0) { bad.flights[0].words[44] = 1; }
        else if (kind == 1) { number(bad.flights[0],40,1); }
        else if (kind == 2) { number(bad.flights[0],12,3); }
        else if (kind == 3) { bad.sling.words[2732] = 2; }
        else if (kind == 4) { bad.thrown = bad.held; number(bad.feeder,24,3); }
        else { bad.feeder.words[52] = 1000001; }
        bool failed = false;
        try { auto rejected = importNativeStomped(renderer,7,resources,NativeStompedSave::parse(encode(bad))); }
        catch (const std::exception&) { failed = true; }
        expect(failed,"An unsupported native projectile/feeder state entered the simulation");
    }
}

void testFieldShake(SDL_Renderer* renderer, const ImageLoader& resources, const NativeStompedSave& source,
    const std::filesystem::path& parent)
{
    using namespace native_fixture;
    auto s = source;
    s.game.words[920] = 1; s.game.words[300] = s.game.words[1444] = 0;
    s.flights.clear(); s.effects.clear(); s.scene.clear(); s.popups.clear(); s.marks.clear();
    s.grid.cells.fill(0); s.grid.cells[0] = 1; s.grid.lastRow = 0; s.grid.originY = 25; s.grid.attachments.clear();
    s.loaded = NativeSavedEgg{1,0,0,float(250+s.game.integer(344)),457};
    s.held.reset(); s.thrown.reset(); s.replacing.reset(); s.flash.reset();
    s.sling.words[2724] = s.sling.words[2732] = 0;
    const auto import = [&](const NativeStompedSave& saved) {
        return importNativeStomped(renderer,7,resources,NativeStompedSave::parse(encode(saved)));
    };
    auto game = import(s); auto& b = *game.board;
    auto steady = s; steady.game.words[920] = 2;
    if (game.difficulty == 1) {
        for (unsigned kind = 0; kind < 4; ++kind) {
            auto fixture = kind == 2 ? s : steady;
            if (kind < 2) {
                fixture.grid.lastRow = 10; fixture.grid.originY = float(38+kind); fixture.grid.cells[410] = 2;
                std::fill(fixture.grid.serializedTail.begin()+12,fixture.grid.serializedTail.begin()+22,0);
                fixture.game.words[896] = 0; number(fixture.game,888,0);
            } else if (kind == 3) { fixture.effects = {effect(5)}; fixture.game.words[300] = 16; }
            auto prepared = import(fixture);
            const auto bytes = captureNativeStomped(*prepared.board,resources,prepared.resource,prepared.difficulty,
                "Field draw test",source.thumbnail,12345).encode();
            const std::string label = std::array<const char*,4>{"bottom352","bottom353","last-shot","grind"}[kind];
            std::ofstream out(parent/("native-field-"+label+".sav"),std::ios::binary);
            out.write(reinterpret_cast<const char*>(bytes.data()),std::streamsize(bytes.size())); expect(bool(out),"Could not write field draw fixture");
        }
    }
    auto reference = import(steady);
    std::vector<std::uint32_t> fixed(640*480), pixels(640*480), resumedPixels(640*480);
    const auto render = [&](StompedBoardPreview& board, std::vector<std::uint32_t>& image) {
        // The application clears each frame before drawing the translated field.
        clearFrame(renderer);
        board.draw();
        expect(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,image.data(),640*4) == 0,SDL_GetError());
    };
    render(*reference.board,fixed);
    const auto overlap = resources.load("images/menuoverlap");
    const auto covered = [&](int x, int y) {
        x -= 150;
        return x >= 0 && x < overlap.width && y >= 0 && y < overlap.height && (overlap.pixels[y*overlap.width+x]>>24) != 0;
    };
    auto expected = *b.visualRandom(); unsigned shifted = 0;
    for (unsigned frame = 0; frame < 16; ++frame) {
        const int dx = int(expected.Next()&1u)-1, dy = int(expected.Next()&1u)-1;
        render(b,pixels); const auto offset = b.fieldDrawOffset();
        expect(offset.x == dx && offset.y == dy,"Field shake used the wrong MT values or axis order");
        auto actual = *b.visualRandom(); auto future = expected;
        for (unsigned i = 0; i < 4; ++i) { expect(actual.Next() == future.Next(),"Field draw consumed more or fewer than two MT values"); }
        for (int y = 0; y < 480; ++y) { for (int x = 0; x < 150; ++x) {
            expect(pixels[y*640+x] == fixed[y*640+x],"Field shake moved or overwrote the sidebar");
        } }
        unsigned checked = 0;
        for (int y = 30; y < 470; ++y) { for (int x = 160; x < 630; ++x) {
            if (!covered(x,y) && !covered(x-dx,y-dy)) {
                expect(pixels[y*640+x] == fixed[(y-dy)*640+x-dx],"A game layer did not follow the common shake offset"); ++checked;
            }
        } }
        expect(checked > 1000,"Shake comparison did not cover the gameplay image");
        if (!shifted && (dx || dy)) {
            SDL_Surface* image = SDL_CreateRGBSurfaceWithFormatFrom(pixels.data(),640,480,32,640*4,SDL_PIXELFORMAT_ARGB8888);
            expect(image != nullptr,SDL_GetError());
            const int saved = SDL_SaveBMP(image,(parent/"stomped-field-shake.bmp").u8string().c_str());
            SDL_FreeSurface(image); expect(saved == 0,SDL_GetError());
        }
        shifted += dx != 0 || dy != 0;
    }
    expect(shifted > 0,"Shake fixture never moved the field");
    TestDirectory directory(parent);
    saveStomped(directory.path/"shake.dsv",captureStomped(b,resources,game.resource,game.difficulty));
    auto resumed = restoreStomped(renderer,7,resources,readStomped(directory.path/"shake.dsv"));
    for (unsigned frame = 0; frame < 4; ++frame) {
        render(b,pixels); render(*resumed,resumedPixels);
        expect(captureStomped(b,resources,game.resource,game.difficulty).state ==
            captureStomped(*resumed,resources,game.resource,game.difficulty).state,"Field shake MT diverged after reload");
        if (pixels != resumedPixels) {
            const auto first = std::mismatch(pixels.begin(),pixels.end(),resumedPixels.begin()).first-pixels.begin();
            std::cerr << "Shake pixel mismatch at " << first%640 << ',' << first/640 << " frame " << frame << '\n';
        }
        expect(pixels == resumedPixels,"Field shake image diverged after reload");
    }
    b.handleEvent(key(SDLK_p),true); auto pausedMT = *b.visualRandom(); pausedMT.Next(); pausedMT.Next(); b.draw();
    auto pausedActual = *b.visualRandom();
    expect(pausedMT.Next() == pausedActual.Next(),"Paused last-shot rendering did not retain the native draw-time MT consumer");
    for (unsigned type : {5u,6u,7u}) {
        auto bonus = steady; bonus.effects = {effect(type)}; bonus.game.words[300] = 1u<<(type-1);
        auto active = import(bonus); RecordedAudio audio; active.board->setAudio(&audio);
        expect(audio.loops[0],"Moving-field bonus did not enable Grind");
        auto predicted = *active.board->visualRandom(); predicted.Next(); predicted.Next(); active.board->draw();
        auto observed = *active.board->visualRandom();
        expect(predicted.Next() == observed.Next(),"Grind shake depended on the last-shot warning");
    }
    // Test the sampled bottom independently of Grind and remaining==1.
    for (const int bottom : {352,353}) {
        auto boundary = steady;
        boundary.grid.lastRow = 10; boundary.grid.originY = float(bottom-314);
        boundary.grid.cells[410] = 2;
        std::fill(boundary.grid.serializedTail.begin()+12,boundary.grid.serializedTail.begin()+22,0);
        boundary.game.words[896] = 0;
        number(boundary.game,888,bottom == 352 ? -1.f : 0.f);
        auto atLine = import(boundary); auto& board = *atLine.board;
        board.update();
        expect(board.pressure().cachedBottom() == bottom && board.pressure().remaining() == 2 &&
            board.pressure().dangerTicks() == unsigned(bottom > 352),"Lower-line boundary did not sample 352/353 independently of Mama Meter");
        for (unsigned frame = 0; frame < 16; ++frame) {
            auto predicted = *board.visualRandom();
            render(board,pixels); const auto offset = board.fieldDrawOffset();
            expect(offset.x == 0 && offset.y == 0,"Grid danger alone translated the field unlike the original");
            auto observed = *board.visualRandom();
            expect(predicted.Next() == observed.Next(),"Grid danger alone consumed field-shake MT");
        }
        saveStomped(directory.path/"danger-shake.dsv",captureStomped(board,resources,atLine.resource,atLine.difficulty));
        auto reloaded = restoreStomped(renderer,7,resources,readStomped(directory.path/"danger-shake.dsv"));
        render(board,pixels); render(*reloaded,resumedPixels);
        expect(pixels == resumedPixels && captureStomped(board,resources,atLine.resource,atLine.difficulty).state ==
            captureStomped(*reloaded,resources,atLine.resource,atLine.difficulty).state,"Lower-line draw diverged after reload");
        auto lastShot = boundary; lastShot.game.words[920] = 1;
        auto atLastShot = import(lastShot); atLastShot.board->update();
        auto predictedShot = *atLastShot.board->visualRandom();
        const int shotX = int(predictedShot.Next()&1u)-1, shotY = int(predictedShot.Next()&1u)-1;
        render(*atLastShot.board,pixels);
        expect(atLastShot.board->fieldDrawOffset().x == shotX && atLastShot.board->fieldDrawOffset().y == shotY,
            "Lower-line danger suppressed the independent last-shot shake");
        auto actualShot = *atLastShot.board->visualRandom();
        expect(predictedShot.Next() == actualShot.Next(),"Danger plus last shot changed the two-draw MT budget");
        expect(!board.dangerLineShake(),"Optional danger shake is enabled by default");
        board.setDangerLineShake(true);
        for (unsigned frame = 0; frame < 8; ++frame) {
            auto predicted = *board.visualRandom();
            const int dx = bottom > 352 ? int(predicted.Next()&1u)-1 : 0;
            const int dy = bottom > 352 ? int(predicted.Next()&1u)-1 : 0;
            render(board,pixels);
            expect(board.fieldDrawOffset().x == dx && board.fieldDrawOffset().y == dy,"Optional danger shake ignored the sampled lower edge");
            auto observed = *board.visualRandom(); expect(predicted.Next() == observed.Next(),"Optional danger shake changed its MT budget");
        }
        board.setDangerLineShake(false); render(board,pixels);
        expect(board.fieldDrawOffset().x == 0 && board.fieldDrawOffset().y == 0,"Disabling optional danger shake retained its offset");
        // Keep the reload pair on the same MT sequence after the optional draws.
        *reloaded->visualRandom() = *board.visualRandom();
        if (bottom == 352) {
            // The first update moves down one pixel after sampling 352. The
            // following update sees 353 and activates danger, without adding
            // a new translation or draw-time MT consumer.
            board.update(); reloaded->update();
            expect(board.pressure().cachedBottom() == 353 && board.pressure().dangerTicks() == 1,
                "Crossing the line did not activate danger on the next grid sample");
            auto predicted = *board.visualRandom();
            render(board,pixels); render(*reloaded,resumedPixels);
            expect(board.fieldDrawOffset().x == 0 && board.fieldDrawOffset().y == 0 && pixels == resumedPixels,
                "Crossing the lower line changed field translation or reload pixels");
            auto observed = *board.visualRandom();
            expect(predicted.Next() == observed.Next(),"Crossing the lower line added shake MT consumption");
        }
    }
    std::cout << "Native field shake translation, sidebar, MT budget, bonus Grind, lower-line boundary and reload passed\n";
}

void testNativeScene(SDL_Renderer* renderer, const ImageLoader& resources, const NativeStompedSave& source,
    const std::filesystem::path& parent)
{
    using namespace native_fixture;
    const auto baseScore = unsigned(source.game.integer(568));
    const int difficulty = source.game.integer(120);
    const auto pointBase = [&](unsigned type) -> unsigned {
        return difficulty == 1 ? (type == 8 ? 20u : type == 9 ? 50u : 70u) :
            difficulty == 2 ? (type == 8 ? 50u : type == 9 ? 100u : 150u) : (type == 8 ? 100u : type == 9 ? 200u : 300u);
    };
    for (unsigned type = 1; type <= 10; ++type) {
        auto s = source; const unsigned ticks = type <= 4 ? 550 : type == 5 ? 120 : type <= 7 ? 20 : 3;
        s.effects = {effect(type,ticks,80)}; s.game.words[300] = type <= 7 ? 1u<<(type-1) : 0;
        auto game = importNativeStomped(renderer,7,resources,NativeStompedSave::parse(encode(s)));
        auto& b = *game.board;
        expect(b.bonuses().effects().size() == 1 && b.bonuses().effects()[0].offset == 80 && b.bonuses().effects()[0].radius == 12 &&
            b.bonuses().effects()[0].remaining == int(ticks) && b.bonuses().mask() == s.game.words.at(300),"Active native bonus was reset on import");
        b.update();
        if (type <= 7) {
            expect(b.bonuses().active(type) && b.bonuses().effects()[0].remaining == int(ticks)-1 && b.bonuses().effects()[0].radius == 13,
                "Native timed bonus did not resume its clock and orbit");
        } else {
            expect(b.bonuses().effects().empty() && b.score() == baseScore+pointBase(type) && b.debris().stars.size() == 40,
                "Native point effect did not award once with its saved type");
            b.update(); expect(b.score() == baseScore+pointBase(type),"Native point effect awarded twice");
        }
    }
    for (bool multiplierFirst : {true,false}) {
        auto s = source; s.effects = multiplierFirst ? std::vector<NativeSaveFields>{effect(2),effect(8)} :
            std::vector<NativeSaveFields>{effect(8),effect(2)}; s.game.words[300] = 2;
        auto game = importNativeStomped(renderer,7,resources,NativeStompedSave::parse(encode(s))); game.board->update();
        expect(game.board->score() == baseScore+pointBase(8)*(multiplierFirst ? 2 : 1),"Native active-list order changed point multiplication");
    }
    auto expiring = source; expiring.effects = {effect(1,0)}; expiring.game.words[300] = 1;
    auto expired = importNativeStomped(renderer,7,resources,NativeStompedSave::parse(encode(expiring)));
    expired.board->update(); expect(expired.board->bonuses().effects().empty() && expired.board->bonuses().mask() == 0,"Zero-time native effect did not expire on the next tick");
    auto travel = source; travel.scene = {scene(8)}; travel.scene[0].fields.words[40] = 2;
    auto moving = importNativeStomped(renderer,7,resources,NativeStompedSave::parse(encode(travel)));
    moving.board->update();
    expect(moving.board->bonuses().collections().size() == 1 && moving.board->bonuses().collections()[0].ticks == 1 &&
        moving.board->bonuses().collections()[0].x == 252.25f && moving.board->bonuses().collections()[0].y == 198.5f,
        "Native collection used its stored destination as velocity or reset its countdown");
    moving.board->update(); expect(moving.board->score() == baseScore && moving.board->bonuses().collections().empty(),"Native moving icon awarded before activation");
    moving.board->update(); expect(moving.board->score() == baseScore+pointBase(8),"Native moving icon lost its bonus type");

    auto s = source; s.effects = {effect(1,2),effect(2),effect(3,5),effect(5,3)}; s.game.words[300] = 23;
    for (unsigned kind = 1; kind <= 9; ++kind) { s.scene.push_back(scene(kind,200.f+float(kind%3)*50,150.f+float(kind/3)*40)); }
    auto dynamite = scene(2,300,250); dynamite.fields.words[20] = 0; dynamite.fields.words[24] = 2; s.scene.push_back(dynamite);
    s.popups.push_back(scene(6,250,300));
    auto imported = importNativeStomped(renderer,7,resources,NativeStompedSave::parse(encode(s)));
    auto& board = *imported.board;
    expect(board.fallingEggs() == 1 && board.fallingDynamites() == 1 && board.explosions() == 1 && board.shellFragments() == 1 &&
        board.debris().whites.size() == 1 && board.debris().yolks.size() == 1 && board.debris().stars.size() == 1 &&
        board.debris().hatchlings.size() == 1 && board.bonuses().collections().size() == 1 && board.scorePopups().size() == 2,
        "A native scene subtype disappeared on import");
    expect(board.scorePopups()[0].sceneOrder && !board.scorePopups()[1].sceneOrder && board.scorePopups()[0].blink == 3 &&
        board.scorePopups()[0].remaining == 125 && board.scorePopups()[0].x == s.scene[5].fields.number(4),"Native popup position, list or timer was reset");
    TestDirectory directory(parent);
    const auto snapshot = captureStomped(board,resources,imported.resource,difficulty);
    saveStomped(directory.path/"scene.dsv",snapshot);
    auto resumed = restoreStomped(renderer,7,resources,readStomped(directory.path/"scene.dsv"));
    for (unsigned version : {1u,2u}) {
        bool failed = false;
        try { captureStomped(board,resources,imported.resource,difficulty,version); } catch (const std::exception&) { failed = true; }
        expect(failed,"Legacy export dropped native scene ordering");
    }
    std::vector<std::uint32_t> pixels(640*480), otherPixels(640*480);
    for (unsigned tick = 0; tick <= 100; ++tick) {
        if (tick%10 == 0) {
            clearFrame(renderer); board.draw(); expect(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),640*4) == 0,SDL_GetError());
            clearFrame(renderer); resumed->draw(); expect(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,otherPixels.data(),640*4) == 0,SDL_GetError());
            expect(pixels == otherPixels && captureStomped(board,resources,imported.resource,difficulty).state ==
                captureStomped(*resumed,resources,imported.resource,difficulty).state,"Native mixed scene diverged after portable reload");
            if (tick == 0) {
                std::unique_ptr<SDL_Surface,decltype(&SDL_FreeSurface)> image(
                    SDL_CreateRGBSurfaceWithFormatFrom(pixels.data(),640,480,32,640*4,SDL_PIXELFORMAT_ARGB8888),SDL_FreeSurface);
                expect(bool(image),SDL_GetError());
                expect(SDL_SaveBMP(image.get(),(parent/("native-scene-import-"+std::to_string(difficulty)+".bmp")).u8string().c_str()) == 0,SDL_GetError());
            }
        }
        if (tick == 100) { break; }
        board.update(); resumed->update();
        if (tick == 0) {
            expect(board.bonuses().collections().empty() && board.bonuses().effects().back().type == 8 && board.score() == baseScore,
                "Native icon did not expire on its saved tick or awarded too early");
            expect(board.debris().whites[0].x == s.scene[2].fields.number(4)-1.25f &&
                board.debris().hatchlings[0].hold == 3 && board.scorePopups()[0].remaining == 124 &&
                board.scorePopups()[0].blink == 2 && board.fallingDynamiteEffects()[0].frame == 2,"Native particle/popup update started from defaults");
        }
        if (tick == 1) { expect(board.score() == baseScore+pointBase(8)*6,"Native collection did not award after the next active-effect update"); }
    }
    // Both sprites occupy the same pixels; reversing their native insertion order must change the frame.
    auto pair = source; pair.scene = {scene(1,250,420),scene(5,250,420)};
    auto first = importNativeStomped(renderer,7,resources,NativeStompedSave::parse(encode(pair)));
    std::reverse(pair.scene.begin(),pair.scene.end());
    auto second = importNativeStomped(renderer,7,resources,NativeStompedSave::parse(encode(pair)));
    clearFrame(renderer); first.board->draw(); expect(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),640*4) == 0,SDL_GetError());
    clearFrame(renderer); second.board->draw(); expect(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,otherPixels.data(),640*4) == 0,SDL_GetError());
    expect(pixels != otherPixels,"Native falling egg stayed in its old layer instead of preserving scene order");

    auto late = source; late.popups = {scene(6)};
    auto legacyGame = importNativeStomped(renderer,7,resources,NativeStompedSave::parse(encode(late)));
    for (unsigned version : {1u,2u}) {
        const auto old = captureStomped(*legacyGame.board,resources,legacyGame.resource,difficulty,version);
        auto oldBoard = restoreStomped(renderer,7,resources,old);
        expect(captureStomped(*oldBoard,resources,legacyGame.resource,difficulty).state ==
            captureStomped(*legacyGame.board,resources,legacyGame.resource,difficulty).state,"Legacy late-popup layout did not migrate");
    }
    for (unsigned kind = 0; kind < 6; ++kind) {
        auto bad = source;
        if (kind == 0) { bad.scene = {scene(0)}; }
        else if (kind == 1) { bad.scene = {scene(2)}; bad.scene[0].fields.words[24] = 3; }
        else if (kind == 2) { bad.effects = {effect(2)}; bad.effects[0].words[40] = 4; }
        else if (kind == 3) { bad.effects = {effect(1)}; number(bad.effects[0],28,1.5f); }
        else if (kind == 4) { bad.scene = {scene(8)}; bad.scene[0].fields.words[40] = 0; }
        else { bad.popups = {scene(3)}; }
        bool failed = false;
        try { auto rejected = importNativeStomped(renderer,7,resources,NativeStompedSave::parse(encode(bad))); }
        catch (const std::exception&) { failed = true; }
        expect(failed,"An unsupported native effect/frame/list state entered the simulation");
    }
}

ImportedStompedGame testNativePhaseExport(SDL_Renderer* renderer, const ImageLoader& resources,
    const StompedBoardPreview& board, const NativeStompedSave& expected, const std::string& resource,
    const std::filesystem::path& parent, const std::string& artifact = {})
{
    const int difficulty = expected.game.integer(120);
    const auto before = captureStomped(board,resources,resource,difficulty);
    const auto project = [&](const StompedBoardPreview& b) {
        return captureNativeStomped(b,resources,resource,difficulty,"Phase export",expected.thumbnail,12345);
    };
    const auto native = project(board); const auto parsed = NativeStompedSave::parse(native.encode());
    expect(before.state == captureStomped(board,resources,resource,difficulty).state,"Phase export changed live geometry, clocks or RNG");
    for (unsigned offset : {912u,913u,914u,1568u,1572u,1576u,896u,888u,892u}) {
        expect(parsed.game.words.at(offset) == expected.game.words.at(offset),"Native export changed a transition flag, movement or clock");
    }
    expect(parsed.game.flag(176) == expected.game.flag(176) &&
        parsed.game.flag(128) == (board.clearingRound() || (expected.game.flag(912) && !expected.game.flag(913) && !expected.game.flag(914))),
        "Native active-time/input flags disagree with the saved phase");
    expect(parsed.grid.cells == board.grid().cells && parsed.grid.originY == board.grid().originY && parsed.grid.lastRow == board.grid().lastRow &&
        parsed.roundIndex == expected.roundIndex && parsed.nextRoundOffset == expected.nextRoundOffset,"Phase export changed the saved grid or EGG cursor");
    auto restored = importNativeStomped(renderer,7,resources,parsed);
    expect(project(*restored.board).encode() == native.encode(),"Native phase changed on repeated export");
    if (writePhaseTraces && !artifact.empty() && difficulty == 1) {
        saveStomped(parent/(artifact+".dsv"),before);
        auto reference = importNativeStomped(renderer,7,resources,parsed);
        std::ofstream trace(parent/(artifact+".csv")); trace.precision(9);
        trace << "tick,gameTime,score,round,roundIndex,entering,reloaded,initial,clearing,settlement,alpha,hold,clearAlpha,width,offset,settle,y,lastRow,target,descending,impulse,remaining,meter,meterTarget,cellsHash\n";
        for (unsigned tick = 0; tick <= 650; ++tick) {
            const auto s = project(*reference.board); const auto& g = s.game;
            std::uint32_t hash = 0; for (auto cell : s.grid.cells) { hash = hash*31+cell; }
            trace << tick << ',' << g.integer(460) << ',' << g.integer(568) << ',' << g.integer(1464) << ',' << s.roundIndex;
            for (unsigned offset : {912u,913u,914u,1568u,1576u,1548u,1552u,1572u,104u,344u,908u}) { trace << ',' << g.integer(offset); }
            trace << ',' << s.grid.originY << ',' << s.grid.lastRow << ',' << g.number(892) << ',' << g.integer(896) << ',' << g.number(888)
                << ',' << g.integer(920) << ',' << g.integer(1448) << ',' << g.integer(1452) << ',' << hash << '\n';
            if (tick < 650) { reference.board->update(); }
        }
        expect(bool(trace),"Could not write native phase runtime reference");
    }
    return restored;
}

void testNativeTransitions(SDL_Renderer* renderer, const ImageLoader& resources, NativeStompedSave source,
    const std::filesystem::path& parent)
{
    using namespace native_fixture;
    source.selectionSeed = 12345;
    const int difficulty = source.game.integer(120);
    const auto first = source.levels.startingRound(difficulty);
    const auto setRound = [&](NativeStompedSave& s, std::size_t index, unsigned cycles = 0) {
        const auto& r = s.levels.rounds.at(index); auto& g = s.game;
        s.roundIndex = index; s.sequence = r.eggSequence;
        EggRandom random(s.selectionSeed,s.selectionSeed); s.grid = prepareStompedGrid(r.grid,random).grid;
        s.restartOffset = std::uint32_t(s.levels.rounds[first].fileOffset);
        s.nextRoundOffset = std::uint32_t(index+1 < s.levels.rounds.size() ? s.levels.rounds[index+1].fileOffset : s.embedded.size()-1);
        g.words[104] = r.targetWidth; g.words[108] = r.targetWidth/2; g.words[344] = std::uint32_t(r.horizontalOffset);
        g.words[900] = r.targetWidth; g.words[904] = std::uint32_t(r.horizontalOffset); g.words[908] = 0;
        g.words[916] = std::max(3,r.intervalParameter-int(cycles)*2); g.words[920] = g.words[916];
        g.words[1464] = unsigned(index-first+1)+cycles*unsigned(s.levels.rounds.size()-first);
        g.words[364] = g.words[1460] = g.words[1576] = 0; g.words[912] = g.words[914] = g.words[1568] = 0;
        g.words[913] = g.words[176] = 1; g.words[1548] = 255; g.words[1552] = g.words[1572] = 0;
        g.words[1436] = 1; unsigned last = 255;
        while (last > 0 && r.eggSequence[last] == 20) { --last; }
        g.words[1440] = r.extraSequence[last] ? 255 : last;
        g.strings[1497] = r.title; g.strings[1476] = "Round "+std::to_string(g.words[1464]);
        number(g,892,r.grid.originY); g.words[896] = 0;
        s.sling.words[2644] = 250+g.words[344]; s.sling.words[2724] = s.sling.words[2732] = 0; s.replacing.reset();
    };
    TestDirectory directory(parent);
    std::vector<std::uint32_t> pixels(640*480), otherPixels(640*480);
    for (unsigned phase = 0; phase < 3; ++phase) {
        auto s = source;
        if (phase == 0) { setRound(s,first); }
        const auto& r = s.levels.rounds.at(s.roundIndex);
        const auto empty = std::find(r.grid.cells.begin(),r.grid.cells.end(),0);
        expect(empty != r.grid.cells.end(),"Arrival fixture needs a source empty cell");
        const auto marker = std::size_t(empty-r.grid.cells.begin()); s.grid.cells[marker] = 9;
        s.game.words[912] = 1; s.game.words[176] = 0; s.game.words[914] = phase == 0;
        s.game.words[913] = phase == 2; s.game.words[908] = phase == 0 ? 49 : 0;
        s.game.words[1548] = phase == 0 ? 0 : phase == 1 ? 80 : 255;
        s.game.words[1552] = phase == 2 ? 3 : 10;
        if (phase < 2) {
            s.game.words[104] = r.targetWidth-(phase == 0 ? 20 : 6); s.game.words[108] = s.game.words[104]/2;
            s.game.words[344] = std::uint32_t(r.horizontalOffset+(phase == 0 ? 7 : 4));
            s.sling.words[2644] = 250+s.game.words[344]; s.game.words[920] = 100;
            s.grid.originY = RoundArrival::offscreenY(s.grid); s.nextRoundOffset = std::uint32_t(r.gridFileOffset);
            number(s.game,892,-50); s.game.words[896] = 0;
        } else { s.grid.originY = -55; number(s.game,892,r.grid.originY); s.game.words[896] = 1; }
        const auto bytes = encode(s); const auto parsed = NativeStompedSave::parse(bytes);
        expect(parsed.roundIndex == s.roundIndex,"Native grid-body position selected the wrong round");
        auto imported = importNativeStomped(renderer,7,resources,parsed); auto& b = *imported.board;
        RecordedAudio grindAudio; b.setAudio(&grindAudio);
        expect(b.enteringRound() && b.grid().cells[marker] == 9 && b.boardWidth() == int(s.game.words[104]),"Arrival import snapped or reloaded before Update");
        auto nativeReload = testNativePhaseExport(renderer,resources,b,s,imported.resource,parent,
            phase == 0 ? "native-phase-initial" : phase == 1 ? "native-phase-entry" : "native-phase-descending");
        const auto snapshot = captureStomped(b,resources,imported.resource,difficulty);
        saveStomped(directory.path/"arrival.dsv",snapshot);
        auto resumed = restoreStomped(renderer,7,resources,readStomped(directory.path/"arrival.dsv"));
        if (phase == 0) {
            bool failed = false;
            try { captureStomped(b,resources,imported.resource,difficulty,3); } catch (const std::exception&) { failed = true; }
            expect(failed,"Version 3 export dropped a pending initial snap");
            auto input = importNativeStomped(renderer,7,resources,parsed);
            input.board->handleEvent(pointer(SDL_MOUSEBUTTONDOWN,400,0),true);
            expect(input.board->shotInFlight(),"Imported initial entry blocked native pre-update input");
        }
        for (unsigned tick = 0; tick < 240; ++tick) {
            const int oldOffset = b.horizontalOffset();
            const bool wasEntering = b.enteringRound(); const auto oldTime = b.gameTime();
            b.update(); resumed->update(); nativeReload.board->update();
            if (wasEntering) { expect(b.gameTime() == oldTime,"Last entry tick advanced gameplay time before the next update"); }
            if (tick%20 == 0) {
                const auto a = captureNativeStomped(b,resources,imported.resource,difficulty,"Phase",s.thumbnail,12345);
                const auto c = captureNativeStomped(*nativeReload.board,resources,imported.resource,difficulty,"Phase",s.thumbnail,12345);
                expect(a.encode() == c.encode(),"Native arrival/reload continuation diverged after export");
            }
            expect(grindAudio.loops[0] == (phase == 1 && tick < 6),"Native geometry Grind did not match its six moving frames");
            if (b.horizontalOffset() != oldOffset) {
                expect(b.aimAngle() == EggFlight::aimAngle(250+b.horizontalOffset(),s.sling.integer(2636),s.sling.integer(2640)),
                    "Imported entry did not re-aim at its saved stationary pointer");
            }
            if (phase == 1 && tick == 1) {
                saveStomped(directory.path/"moving-aim.dsv",captureStomped(b,resources,imported.resource,difficulty));
                resumed = restoreStomped(renderer,7,resources,readStomped(directory.path/"moving-aim.dsv"));
            }
            if (tick%40 == 0) {
                expect(captureStomped(b,resources,imported.resource,difficulty).state ==
                    captureStomped(*resumed,resources,imported.resource,difficulty).state,"Imported arrival diverged after F5 reload");
            }
            if (phase == 0 && tick == 0) {
                expect(b.boardWidth() == r.targetWidth && b.horizontalOffset() == r.horizontalOffset && (b.grid().cells[marker]&255) == 0,
                    "Initial native entry did not snap and reload on its first tick");
            }
            if (phase == 1 && tick < 54) { expect((b.grid().cells[marker]&255) == 9,"Arrival reloaded the grid before geometry settled"); }
            if (phase == 1 && tick == 54) { expect((b.grid().cells[marker]&255) == 0,"Arrival missed its one-time reload at tick 55"); }
            if (phase == 2) { expect((b.grid().cells[marker]&255) == 9,"Already-reloaded native entry rebuilt its saved grid"); }
        }
        expect(!b.enteringRound() && b.grid().originY >= r.grid.originY,"Imported arrival did not finish its title and descent");
    }
    const auto clearBonus = difficulty == 1 ? 500u : difficulty == 2 ? 1000u : 2000u;
    for (unsigned which = 0; which < 5; ++which) {
        const unsigned count = which == 0 ? 0 : which == 1 ? 199 : which == 2 ? 200 : 399;
        auto s = source; if (which == 4) { setRound(s,s.levels.rounds.size()-1); }
        s.game.words[1568] = 1; s.game.words[176] = s.game.words[364] = 0;
        s.game.words[1576] = count; s.game.words[1572] = count == 0 ? 0 : 255; s.game.words[332] = 0xffffffffu;
        s.game.words[920] = 100; s.game.words[1448] = s.game.words[1452] = s.game.words[300] = s.game.words[1548] = 0;
        s.grid.cells.fill(0); s.grid.attachments.clear(); s.grid.lastRow = 0; s.grid.originY = count == 0 ? 25.f : -25.f;
        for (unsigned i = 0; i < 4; ++i) { s.grid.serializedTail[i] = std::uint8_t(100u>>(i*8)); }
        s.game.words[568] = source.game.words.at(568)+(count >= 200 ? clearBonus : 0);
        if (count >= 200) {
            auto popup = scene(6,250,270); popup.fields.strings[16] = "+"+std::to_string(clearBonus);
            popup.fields.words[20] = unsigned(popup.fields.strings[16].size()); popup.fields.words[32] = 400-count; number(popup.fields,36,0);
            s.popups.push_back(popup);
        }
        auto imported = importNativeStomped(renderer,7,resources,NativeStompedSave::parse(encode(s))); auto& b = *imported.board;
        auto nativeReload = testNativePhaseExport(renderer,resources,b,s,imported.resource,parent,
            which == 4 ? "native-phase-wrap" : "native-phase-clear"+std::to_string(count));
        const auto originalIndex = s.roundIndex;
        expect(b.clearingRound() && b.score() == s.game.words.at(568) && b.gameTime() == source.game.words.at(460),"Clearing import restarted the phase or score");
        saveStomped(directory.path/"clear.dsv",captureStomped(b,resources,imported.resource,difficulty));
        auto resumed = restoreStomped(renderer,7,resources,readStomped(directory.path/"clear.dsv"));
        for (unsigned tick = 0; tick < 650; ++tick) {
            b.update(); resumed->update(); nativeReload.board->update();
            if (tick%20 == 0) {
                const auto a = captureNativeStomped(b,resources,imported.resource,difficulty,"Phase",s.thumbnail,12345);
                const auto c = captureNativeStomped(*nativeReload.board,resources,imported.resource,difficulty,"Phase",s.thumbnail,12345);
                expect(a.encode() == c.encode(),"Native clear bonus/advance/wrap diverged after export");
            }
            if (tick == 0 && count == 199) { expect(b.score() == source.game.words.at(568)+clearBonus,"Native clear bonus was not awarded at tick 200"); }
            if (tick == 0 && count >= 200) { expect(b.score() == s.game.words.at(568),"Native clear bonus was awarded twice"); }
            if (b.clearingRound()) { expect(b.gameTime() == source.game.words.at(460),"Imported clearing advanced gameplay time"); }
            if (tick%50 == 0) {
                clearFrame(renderer); b.draw(); expect(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),640*4) == 0,SDL_GetError());
                clearFrame(renderer); resumed->draw(); expect(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,otherPixels.data(),640*4) == 0,SDL_GetError());
                expect(pixels == otherPixels && captureStomped(b,resources,imported.resource,difficulty).state ==
                    captureStomped(*resumed,resources,imported.resource,difficulty).state,"Native clearing/next entry diverged after F5 reload");
                clearFrame(renderer); nativeReload.board->draw();
                expect(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,otherPixels.data(),640*4) == 0,SDL_GetError());
                expect(pixels == otherPixels,"Exported native Cleared/next entry changed its rendered frame");
            }
        }
        expect(b.roundIndex() == (originalIndex+1 < s.levels.rounds.size() ? originalIndex+1 : first) &&
            b.roundNumber() == s.game.words.at(1464)+1 && b.score() == source.game.words.at(568)+clearBonus,
            "Native clearing did not advance exactly once with exactly one clear bonus");
        if (which == 4) { expect(b.roundInterval() == std::max(3,b.round().intervalParameter-2),"Native EOF wrap lost its cycle adjustment"); }
    }
    // The trigger is +364, including when no projectile has completed yet (+1460==0).
    auto fired = source; fired.grid.cells.fill(0); fired.grid.attachments.clear(); fired.grid.lastRow = 0;
    fired.game.words[364] = 1; fired.game.words[1460] = 0;
    auto triggered = importNativeStomped(renderer,7,resources,NativeStompedSave::parse(encode(fired)));
    triggered.board->update(); expect(triggered.board->clearingRound(),"Native first-shot flag was confused with completed-shot count");
    for (unsigned kind = 0; kind < 5; ++kind) {
        auto bad = source;
        if (kind == 0) { bad.game.words[912] = bad.game.words[1568] = 1; }
        else if (kind == 1) { bad.game.words[914] = 1; }
        else if (kind == 2) { bad.game.words[1576] = 400; }
        else if (kind == 3) { bad.game.words[912] = 1; bad.game.words[913] = 0; } // Still points to next marker, not the grid body.
        else { bad.game.words[912] = bad.game.words[913] = bad.game.words[176] = 1; bad.game.words[1548] = 255; bad.game.words[1552] = 3; }
        bool failed = false;
        try { auto rejected = importNativeStomped(renderer,7,resources,NativeStompedSave::parse(encode(bad))); }
        catch (const std::exception&) { failed = true; }
        expect(failed,"An inconsistent native round phase/offset was accepted");
    }
}

void testNativeChargeFlashAndLoss(SDL_Renderer* renderer, const ImageLoader& resources,
    const NativeStompedSave& source, const std::filesystem::path& parent)
{
    using namespace native_fixture;
    TestDirectory directory(parent);
    const auto import = [&](const NativeStompedSave& s) {
        return importNativeStomped(renderer,7,resources,NativeStompedSave::parse(encode(s)));
    };
    for (unsigned phase = 0; phase < 4; ++phase) {
        auto s = source;
        s.loaded = NativeSavedEgg{3,2,0,250.f+float(s.game.integer(344)),432};
        NativeSaveFields flash; flash.words = {{12,phase == 2 ? 0u : 31u},{16,phase != 1},{20,phase == 3 ? 15u : 1u},{24,3}};
        s.flash = flash;
        if (phase == 3) { s.game.words[912] = 1; s.game.words[176] = 0; s.game.words[1552] = 3; s.game.words[1548] = 255; }
        auto game = import(s); auto& b = *game.board;
        expect(b.hasLoadedEgg() && b.loadedType() == 0 && b.loadedBonus() == 0,
            "Native flash constructor did not clear the loaded type/bonus before restoring its clock");
        b.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,400,0),true);
        expect(!b.shotInFlight(),"Native blinking charge accepted input");
        const auto snapshot = captureStomped(b,resources,game.resource,game.difficulty);
        bool rejected = false;
        try { captureStomped(b,resources,game.resource,game.difficulty,4); } catch (const std::exception&) { rejected = true; }
        expect(rejected,"Legacy snapshot silently discarded a blinking charge");
        saveStomped(directory.path/"flash.dsv",snapshot);
        auto resumed = restoreStomped(renderer,7,resources,readStomped(directory.path/"flash.dsv"));
        b.handleEvent(key(SDLK_ESCAPE),true);
        for (unsigned tick = 0; tick < 40; ++tick) { b.update(); }
        b.handleEvent(key(SDLK_ESCAPE),true);
        expect(captureStomped(b,resources,game.resource,game.difficulty).state == snapshot.state,"Pause advanced a native charge flash");
        int remaining = flash.integer(12), toggle = flash.integer(20); bool bomb = flash.flag(16), active = true;
        unsigned type = 0;
        for (unsigned tick = 0; tick < 70; ++tick) {
            const bool advances = !b.enteringRound() && !b.clearingRound();
            if (active && advances) {
                if (--toggle <= 0) { toggle = 15; bomb = !bomb; type = bomb ? 0u : 3u; }
                if (--remaining < 0) { type = 0; active = false; }
            }
            b.update(); resumed->update();
            expect(b.loadedType() == type && b.loadedBonus() == 0,"Native flash toggle/expiry or frozen entry clock differs");
            expect(captureStomped(b,resources,game.resource,game.difficulty).state ==
                captureStomped(*resumed,resources,game.resource,game.difficulty).state,"Native flash diverged after portable reload");
        }
        b.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,400,0),true);
        expect(b.shotInFlight(),"Expired native charge flash kept input blocked");
    }
    const auto loss = [&](bool over, unsigned countdown = 350) {
        auto s = source; auto& g = s.game;
        g.words[304] = 1; g.words[305] = over; g.words[306] = 0; g.words[308] = countdown;
        g.words[320] = over ? 254 : 0; g.words[176] = 1; g.words[912] = g.words[914] = g.words[1568] = 0; g.words[913] = 1;
        s.grid.originY = over ? 496.f : 200.f;
        s.grid.cells.fill(0); s.grid.cells[405] = 0x301; s.grid.lastRow = 5;
        s.grid.attachments.clear(); s.marks.clear(); s.flights.clear(); s.effects.clear(); s.scene.clear(); s.popups.clear();
        g.words[300] = 0; s.loaded.reset(); s.held.reset(); s.thrown.reset(); s.replacing.reset(); s.flash.reset();
        const auto tailWord = [&](unsigned at, unsigned value) { for (unsigned i = 0; i < 4; ++i) { s.grid.serializedTail[at+i] = std::uint8_t(value>>(i*8)); } };
        tailWord(12,326); tailWord(17,7); s.grid.serializedTail[29] = 1;
        return s;
    };
    auto crushing = loss(false); auto game = import(crushing); auto& b = *game.board;
    RecordedAudio lossAudio; b.setAudio(&lossAudio);
    expect(b.pressure().phase() == StompedPressure::Phase::Crushing,"Native loss was restored as an active game");
    const auto score = b.score(), time = b.gameTime();
    const auto warning = b.mamaWarning().ticks();
    b.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,400,0),true); expect(!b.shotInFlight(),"Imported defeat accepted a shot");
    b.handleEvent(key(SDLK_ESCAPE),true); for (unsigned tick = 0; tick < 50; ++tick) { b.update(); }
    expect(b.grid().originY == 200 && b.grid().cell(4,5) == 0x301,"Pause advanced imported crushing");
    b.handleEvent(key(SDLK_ESCAPE),true); b.update();
    expect(b.grid().originY == 232 && b.grid().cell(4,5) == 0x200 && !b.shellEffects().empty() &&
        b.score() == score && b.babiesHatched() == unsigned(crushing.game.integer(468)) && b.mamaWarning().ticks() == warning,
        "Native crushing did not destroy the cell without points/babies or preserve its warning phase");
    for (unsigned tick = 1; tick < 10; ++tick) { b.update(); }
    expect(b.pressure().phase() == StompedPressure::Phase::GameOver && b.grid().originY == 496 &&
        b.pressure().gameOverAlpha() == 0 && b.gameTime() == time+10,"Native crushing/Game Over boundary differs");
    b.update(); expect(b.pressure().gameOverAlpha() == 2 && b.gameTime() == time+10,"Imported Game Over advanced time or lost fade");
    expect(lossAudio.musicCues == std::vector<MusicCue>{MusicCue::GameOver} &&
        std::count(lossAudio.sounds.begin(),lossAudio.sounds.end(),"footlands") == 1,
        "Defeat did not switch music and emit one landing sound");
    b.handleEvent(key(SDLK_ESCAPE),true); for (unsigned tick = 0; tick < 40; ++tick) { b.update(); }
    b.handleEvent(key(SDLK_ESCAPE),true);
    for (unsigned tick = 1; tick < 174; ++tick) { b.update(); }
    expect(std::count(lossAudio.sounds.begin(),lossAudio.sounds.end(),"xgameover") == 0,"Game Over voice ignored its delay or advanced while paused");
    b.update();
    expect(std::count(lossAudio.sounds.begin(),lossAudio.sounds.end(),"xgameover") == 1,"Game Over voice did not fire at tick 175");
    for (unsigned countdown : {350u,1u}) {
        const auto saved = loss(true,countdown); auto over = import(saved);
        expect(over.board->pressure().phase() == StompedPressure::Phase::GameOver && over.board->pressure().gameOverAlpha() == 254 &&
            over.gameOverTicks == 350-countdown,"Native Game Over fade/countdown was reset");
        over.board->update(); expect(over.board->pressure().gameOverAlpha() == 255,"Native Game Over fade did not clamp");
    }
    for (unsigned kind = 0; kind < 9; ++kind) {
        auto s = kind < 5 ? loss(true) : source;
        if (kind == 0) { s.game.words[304] = 0; }
        if (kind == 1) { s.game.words[308] = 0; }
        if (kind == 2) { s.grid.originY = 495; }
        if (kind == 3) { s.grid.serializedTail[29] = 0; }
        if (kind == 4) { s.game.words[306] = 1; }
        if (kind >= 5) {
            NativeSaveFields f; f.words = {{12,175},{16,1},{20,15},{24,3}}; s.flash = f;
            if (kind == 5) { s.loaded.reset(); }
            if (kind == 6) { s.flash->words[20] = 0; }
            if (kind == 7) { s.flash->words[12] = 176; }
            if (kind == 8) { s.flash->words[24] = 20; }
        }
        bool rejected = false; try { auto bad = import(s); } catch (const std::exception&) { rejected = true; }
        expect(rejected,"Inconsistent native loss/charge flash was accepted");
    }
    std::cout << "Native charge blink, pause/reload, crushing and Game Over import passed\n";
}

#include "native_recoil_test.h"
#include "replay_recoil_test.h"
#include "native_terminal_export.h"

void testNativeLateFlights(SDL_Renderer* renderer, const ImageLoader& resources,
    const NativeStompedSave& source, const std::filesystem::path& parent)
{
    using namespace native_fixture;
    TestDirectory directory(parent);
    const auto import = [&](const NativeStompedSave& s) {
        return importNativeStomped(renderer,7,resources,NativeStompedSave::parse(encode(s)));
    };
    const auto clear = [&] {
        auto s = source; auto& g = s.game;
        s.grid.cells.fill(0); s.grid.lastRow = 0; s.grid.originY = 25; s.grid.attachments.clear(); s.marks.clear();
        s.flights.clear(); s.effects.clear(); s.scene.clear(); s.popups.clear();
        g.words[1568] = 1; g.words[912] = g.words[914] = g.words[176] = g.words[364] = 0; g.words[913] = 1;
        g.words[1572] = 255; g.words[1576] = 0; g.words[920] = 100; g.words[1452] = g.words[300] = 0;
        g.words[332] = 0xffffffffu;
        for (unsigned i = 0; i < 4; ++i) { s.grid.serializedTail[i] = std::uint8_t(100u>>(i*8)); }
        return s;
    };
    auto active = clear(); active.game.words[1568] = 0; active.game.words[176] = active.game.words[364] = 1;
    active.game.words[920] = active.game.words[916]; active.game.words[1572] = 0;
    active.flights = {flight(3,0,250,100,0,-1),flight(2,0,250,400,1,0)};
    auto winning = import(active); winning.board->update();
    expect(winning.board->clearingRound() && winning.board->flyingEggs() == 2,
        "Winning tick discarded the flights before or after their update");
    for (unsigned tick = 0; tick < 30; ++tick) { winning.board->update(); }
    expect(winning.board->clearingRound() && winning.board->visibleEggs() == 1 && winning.board->flyingEggs() == 1 &&
        winning.board->pressure().remaining() == 99,"Late flight did not land during Cleared");

    auto matching = clear();
    const int left = 250-matching.game.integer(104)/2;
    matching.grid.cells[400] = 0x103; matching.grid.cells[500] = 3;
    matching.flights = {flight(3,0,float(left+3*33+16),45,0,-1)};
    {
        auto combo = matching; combo.game.words[332] = 2;
        auto game = import(combo); auto& actorBoard = *game.board;
        RecordedAudio speech; actorBoard.setAudio(&speech);
        std::unique_ptr<StompedBoardPreview> copy;
        const auto snapshot = [&] { return captureStomped(actorBoard,resources,game.resource,game.difficulty); };
        const auto reload = [&] {
            saveStomped(directory.path/"sidebar.dsv",snapshot());
            copy = restoreStomped(renderer,7,resources,readStomped(directory.path/"sidebar.dsv"));
        };
        reload();
        for (unsigned tick = 1; tick <= 152; ++tick) {
            actorBoard.update(); copy->update();
            expect(snapshot().state == captureStomped(*copy,resources,game.resource,game.difficulty).state,
                "Sidebar pending action or active speech diverged after reload");
            expect(actorBoard.announcer().body() == (tick < 100 ? -1 : tick < 103 ? 0 : tick < 106 ? 1 : 2),
                "Sidebar entrance did not follow its 100/103/106 boundaries");
            if (tick == 50) { expect(speech.sounds.end() == std::find(speech.sounds.begin(),speech.sounds.end(),"xsupercombo"),"Combo voice fired early"); }
            if (tick == 51) {
                expect(actorBoard.announcer().caption() == 2 &&
                    std::count(speech.sounds.begin(),speech.sounds.end(),"xsupercombo") == 1,"Combo caption/voice did not dispatch together");
            }
            if (tick == 49 || tick == 103 || tick == 120) { reload(); }
            if (tick == 106) {
                expect(actorBoard.announcer().caption() == 0 && actorBoard.announcer().mouth() == 1,
                    "Entrance did not clear the earlier caption while preserving its mouth sequence");
                actorBoard.handleEvent(key(SDLK_ESCAPE),true);
                const auto frozen = snapshot();
                for (unsigned i = 0; i < 12; ++i) { actorBoard.update(); }
                expect(snapshot().state == frozen.state,"Manual pause advanced sidebar speech");
                actorBoard.handleEvent(key(SDLK_ESCAPE),true);
                actorBoard.setModalPaused(true);
                for (unsigned i = 0; i < 12; ++i) { actorBoard.update(); }
                actorBoard.setModalPaused(false);
                expect(snapshot().state == captureStomped(*copy,resources,game.resource,game.difficulty).state,
                    "Modal pause advanced sidebar speech");
                clearFrame(renderer); actorBoard.draw();
                std::vector<std::uint32_t> pixels(640*480), restoredPixels(640*480);
                expect(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),640*4) == 0,SDL_GetError());
                clearFrame(renderer); copy->draw();
                expect(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,restoredPixels.data(),640*4) == 0,SDL_GetError());
                expect(pixels == restoredPixels,"Sidebar body, mouth or balloon drawing changed after reload");
                SDL_Surface* surface = SDL_CreateRGBSurfaceWithFormatFrom(pixels.data(),640,480,32,640*4,SDL_PIXELFORMAT_ARGB8888);
                expect(surface != nullptr,SDL_GetError());
                const int saved = SDL_SaveBMP(surface,(parent/"inchy-sidebar-combo.bmp").u8string().c_str());
                SDL_FreeSurface(surface); expect(saved == 0,SDL_GetError());
                for (const auto offset : {50u,42u,34u,26u,18u}) {
                    auto bad = snapshot(); bad.state[bad.state.size()-offset-16] = 255; // v11 appends two recoil integers.
                    bool rejected = false;
                    try { restoreStomped(renderer,7,resources,bad); } catch (const std::exception&) { rejected = true; }
                    expect(rejected,"Malformed sidebar pose or speech clock was accepted");
                }
            }
            if (tick == 151) { expect(actorBoard.announcer().mouth() == -1,"Super Combo mouth did not finish"); }
            if (tick == 152) { expect(actorBoard.announcer().caption() == 0,"Completed sidebar caption stayed visible"); }
        }
        expect(std::count(speech.sounds.begin(),speech.sounds.end(),"xsupercombo") == 1,"Reload or pause repeated a dispatched combo");
    }
    auto matched = import(matching); auto& b = *matched.board;
    const auto base = b.score(); const auto babies = b.babiesHatched();
    const auto points = StompedScore::calculate(25,0,-1,matched.difficulty)+StompedScore::calculate(3,0,-1,matched.difficulty);
    b.update();
    expect(!b.shotInFlight() && b.lastResolution().matched.size() == 3 && b.score() == base+points &&
        b.babiesHatched() == babies+1 && b.pressure().remaining() == 99 && b.scorePopups().size() == 2 &&
        b.scorePopups()[0].speed == 0 && b.scorePopups()[0].remaining == 199,
        "A late Cleared match lost scoring, hatch effects, pressure or static popup timing");
    saveStomped(directory.path/"late-clear.dsv",captureStomped(b,resources,matched.resource,matched.difficulty));
    auto resumed = restoreStomped(renderer,7,resources,readStomped(directory.path/"late-clear.dsv"));
    for (unsigned tick = 0; tick < 250; ++tick) {
        b.update(); resumed->update();
        if (tick%25 == 0) {
            expect(captureStomped(b,resources,matched.resource,matched.difficulty).state ==
                captureStomped(*resumed,resources,matched.resource,matched.difficulty).state,"Late Cleared hit diverged after F5");
        }
    }
    expect(b.score() == base+points+StompedScore::calculate(100,0,-1,matched.difficulty),
        "Late Cleared hit duplicated or suppressed the completion bonus");
    auto negative = clear(); negative.game.words[920] = 99; negative.game.words[1448] = std::uint32_t(-3);
    negative.game.words[1452] = std::uint32_t(int(132.0-98.0/double(negative.game.integer(916)-1)*132.0));
    auto eased = import(negative); eased.board->update(); eased.board->draw();
    expect(eased.board->pressure().remaining() == 99 && eased.board->pressure().meter() == -4,
        "Native Cleared hit counters were rejected or reset");

    auto crossing = clear(); crossing.grid.originY = -25; crossing.game.words[1576] = 399;
    crossing.flights = {flight(2,0,250,400,1,0),flight(0,0,220,420,-1,0)};
    auto carried = import(crossing); const auto index = carried.board->roundIndex();
    carried.board->update();
    expect(carried.board->roundIndex() != index && carried.board->flyingEggs() == 2,
        "Next round discarded surviving egg/bomb projectiles");
    for (unsigned tick = 0; tick < 650; ++tick) { carried.board->update(); }
    expect(carried.board->flyingEggs() == 2 && !carried.board->enteringRound(),
        "Body reload discarded surviving projectiles or failed to finish entry");

    for (bool over : {false,true}) {
        auto s = clear(); auto& g = s.game;
        g.words[1568] = 0; g.words[1572] = 0; g.words[176] = g.words[304] = 1; g.words[305] = over;
        g.words[308] = 350; g.words[320] = 0; g.words[920] = g.words[916];
        s.grid.serializedTail[29] = 1; s.grid.originY = over ? 496.f : 200.f;
        s.flights = {flight(3,0,float(left+3*33+16),550,0,-1),flight(2,0,250,550,1,0)};
        if (over) {
            // Destruction precedes projectiles: only eggs from this same tick
            // can form a late Game Over match before the next crush pass.
            s.flights = {flight(3,0,float(left+3*33+16),510,0,-1),flight(3,0,float(left+4*33+16),510,0,-1),
                flight(3,0,float(left+5*33+16),510,0,-1),flight(2,0,250,550,1,0)};
            s.grid.serializedTail[12] = 188; s.grid.serializedTail[13] = 2; // Native warning already reached 700.
        }
        auto lost = import(s); const auto score = lost.board->score();
        for (unsigned tick = 0; tick < (over ? 5u : 10u); ++tick) { lost.board->update(); }
        int remaining = int(g.words[916]);
        for (unsigned hit = 0; hit < (over ? 3u : 1u); ++hit) { if (--remaining <= 0) { remaining = int(g.words[916]); } }
        expect(lost.board->pressure().phase() == StompedPressure::Phase::GameOver && lost.board->flyingEggs() == 1 &&
            lost.board->pressure().remaining() == remaining,
            "Crushing/Game Over discarded or stopped updating a remaining flight");
        if (over) { expect(lost.board->score() == score+StompedScore::calculate(3,0,-1,lost.difficulty),
            "A Game Over projectile match lost its original score callback"); }
    }
    std::cout << "Native late flights across win, Cleared, entry, crushing and Game Over passed\n";
}

void testNativeImpulseAndAlert(SDL_Renderer* renderer, const ImageLoader& resources,
    NativeStompedSave source, const std::filesystem::path& parent)
{
    using namespace native_fixture;
    source.selectionSeed = 12345;
    TestDirectory directory(parent);
    const auto import = [&](const NativeStompedSave& s) {
        return importNativeStomped(renderer,7,resources,NativeStompedSave::parse(encode(s)));
    };
    for (unsigned kind = 0; kind < 9; ++kind) {
        auto s = source; auto& f = s.feeder; auto& g = s.game;
        const bool special = kind != 3 && kind != 8;
        f.words[48] = special; f.words[52] = kind == 1 ? 2 : kind == 2 ? 35 : 0; f.words[56] = 0;
        number(f,16,kind == 2 ? 16.f : 0.f);
        const float impulse = kind < 3 ? 0.f : kind == 7 ? -2.f : kind == 8 ? .5f : 4.f;
        number(g,888,impulse);
        if (kind == 3 || kind == 8) { g.words[896] = 1; number(g,892,58); }
        if (kind == 4) {
            g.words[912] = g.words[913] = 1; g.words[176] = 0; g.words[1548] = 255; g.words[1552] = 3;
            s.grid.originY = -55; g.words[896] = 1; number(g,892,25);
        }
        if (kind == 5) {
            g.words[1568] = 1; g.words[176] = g.words[364] = 0; g.words[1572] = 255; g.words[1576] = 399;
            g.words[920] = 100; g.words[332] = 0xffffffffu;
            s.grid.originY = -25; s.grid.cells.fill(0); s.grid.lastRow = 0; s.grid.attachments.clear(); s.marks.clear();
            for (unsigned i = 0; i < 4; ++i) { s.grid.serializedTail[i] = std::uint8_t(100u>>(i*8)); }
        }
        if (kind == 6) {
            s.grid.originY = 39; s.grid.lastRow = 10;
            s.effects = {effect(5)}; g.words[300] = 16;
        }
        if (kind == 7) {
            s.loaded.reset(); s.thrown = s.held; s.thrown->x = float(265+g.integer(344)); s.thrown->y = 420;
            number(f,24,4); number(f,28,0);
        }
        auto game = import(s); auto& b = *game.board;
        auto nativeReload = testNativePhaseExport(renderer,resources,b,s,game.resource,parent,
            kind == 3 ? "native-phase-impulse" : kind == 8 ? "native-phase-descent" : "");
        const auto initial = captureStomped(b,resources,game.resource,game.difficulty);
        bool rejected = false; try { captureStomped(b,resources,game.resource,game.difficulty,5); } catch (const std::exception&) { rejected = true; }
        expect(rejected,"Legacy snapshot discarded a pending impulse or special alert");
        saveStomped(directory.path/"impulse-alert.dsv",initial);
        auto resumed = restoreStomped(renderer,7,resources,readStomped(directory.path/"impulse-alert.dsv"));
        b.handleEvent(key(SDLK_ESCAPE),true);
        for (unsigned tick = 0; tick < 30; ++tick) { b.update(); }
        b.handleEvent(key(SDLK_ESCAPE),true);
        expect(captureStomped(b,resources,game.resource,game.difficulty).state == initial.state,"Pause advanced a restored impulse/alert");
        std::vector<std::uint32_t> pixels(640*480), restoredPixels(640*480);
        for (unsigned tick = 1; tick <= 140; ++tick) {
            const bool wasEntering = b.enteringRound(); const float oldY = b.grid().originY; const auto oldTime = b.gameTime();
            const bool firstTransition = kind == 5 && wasEntering && oldTime == unsigned(s.game.integer(460));
            b.update(); resumed->update(); nativeReload.board->update();
            if (wasEntering) { expect(b.gameTime() == oldTime+(firstTransition ? 1u : 0u),"Entry time gate disagrees with the first transition tick"); }
            if (tick%20 == 0) {
                const auto a = captureNativeStomped(b,resources,game.resource,game.difficulty,"Phase",s.thumbnail,12345);
                const auto c = captureNativeStomped(*nativeReload.board,resources,game.resource,game.difficulty,"Phase",s.thumbnail,12345);
                expect(a.encode() == c.encode(),"Native impulse/descent/raise continuation diverged after export");
            }
            if (kind == 0 && (tick == 1 || tick == 17 || tick == 18 || tick == 20 || tick == 21)) {
                expect(b.feeder().alertVisible() == (tick <= 17 || tick == 21),"Special alert lost the 35/5 shared-clock boundary");
            }
            if (kind == 1 && (tick == 1 || tick == 3 || tick == 4 || tick == 20 || tick == 21 || tick == 24)) {
                expect(b.feeder().alertVisible() == (tick <= 3 || tick == 21),"Special alert changed the order of its two decrements");
            }
            if (kind == 2 && (tick == 1 || tick == 17 || tick == 18)) {
                expect(b.feeder().alertVisible() == (tick == 18),"Hidden actor incorrectly ran the extra alert pass");
            }
            if (kind == 3 && tick == 1) { expect(b.grid().originY == 21,"Native impulse was replaced with ordinary descent"); }
            if (kind == 4 && tick <= 3) { expect(b.grid().originY == -55+2*float(tick),"Entry applied the suspended impulse"); }
            if (kind == 4 && tick == 4) { expect(!wasEntering && b.grid().originY == oldY-4,"Entry consumed the suspended impulse speed"); }
            if (kind == 6 && tick == 1) { expect(std::abs(b.grid().originY-38.9f) < .00001f,"Danger did not freeze the impulse before Raise"); }
            if (kind == 6 && tick == 40) { expect(b.grid().originY < 30,"Raise did not release the saved impulse after rescue"); }
            if (kind == 7 && tick == 1) { expect(!b.feeder().thrown() && b.hasLoadedEgg(),"Special alert skipped the delivery tick"); }
            if (kind == 8 && tick == 1) {
                expect(b.grid().originY == 24.5f,"Sub-unit native impulse was dropped before movement");
                captureStomped(b,resources,game.resource,game.difficulty,5); // Both new fields are now inactive.
            }
            if (tick%10 == 0) {
                expect(captureStomped(b,resources,game.resource,game.difficulty).state ==
                    captureStomped(*resumed,resources,game.resource,game.difficulty).state,"Impulse/special alert diverged after F5");
            }
            if (tick%35 == 0) {
                clearFrame(renderer); b.draw(); expect(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),640*4) == 0,SDL_GetError());
                clearFrame(renderer); resumed->draw(); expect(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,restoredPixels.data(),640*4) == 0,SDL_GetError());
                expect(pixels == restoredPixels,"Impulse/special alert rendering diverged after F5");
                clearFrame(renderer); nativeReload.board->draw();
                expect(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,restoredPixels.data(),640*4) == 0,SDL_GetError());
                expect(pixels == restoredPixels,"Exported native movement changed its rendered frame");
            }
        }
        if (kind == 0) {
            b.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,400,0),true);
            expect(b.shotInFlight(),"Special actor flag blocked a normal shot");
            captureStomped(b,resources,game.resource,game.difficulty,5); // A real throw cleared +48.
        }
    }
    auto emptyHand = source; emptyHand.feeder.words[48] = 1; emptyHand.held.reset();
    auto empty = import(emptyHand); empty.board->handleEvent(pointer(SDL_MOUSEBUTTONDOWN,400,0),true);
    bool rejected = false; try { captureStomped(*empty.board,resources,empty.resource,empty.difficulty,5); } catch (const std::exception&) { rejected = true; }
    expect(rejected,"A throw without a held egg cleared the special alert flag");
    for (float value : {-1001.f,1001.f}) {
        auto bad = source; number(bad.game,888,value); rejected = false;
        try { auto game = import(bad); } catch (const std::exception&) { rejected = true; }
        expect(rejected,"Out-of-range native impulse was accepted");
    }
    std::cout << "Native impulse/damping, suspended entry/clear, special alert and F5 passed\n";
}

void testNativeSceneExport(SDL_Renderer* renderer, const ImageLoader& resources, NativeStompedSave base,
    const std::string& resource, int difficulty, const std::filesystem::path& parent)
{
    using namespace native_fixture;
    base.grid.serializedTail[23] = 0; base.marks.clear();
    for (auto& cell : base.grid.cells) { cell &= ~0x100u; }
    const auto project = [&](const StompedBoardPreview& board) {
        return captureNativeStomped(board,resources,resource,difficulty,"Scene export",base.thumbnail,12345);
    };
    const auto verify = [&](NativeStompedSave fixture, const std::string& artifact, unsigned ticks) {
        auto source = importNativeStomped(renderer,7,resources,NativeStompedSave::parse(encode(fixture)));
        const auto before = captureStomped(*source.board,resources,resource,difficulty);
        const auto exported = project(*source.board);
        expect(captureStomped(*source.board,resources,resource,difficulty).state == before.state,
            "Native scene export changed live particles, bonuses or RNG");
        // These two fields are unused caches not retained by the port.
        for (auto& f : fixture.effects) { f.words[12] = fixture.game.words.at(296); }
        for (auto& o : fixture.scene) { if (o.kind == 8) { number(o.fields,16,float(250+source.board->boardWidth()/2)); number(o.fields,20,190.f); } }
        fixture.description = "Scene export";
        expect(exported.encode() == encode(fixture),"Native bonus/scene projection differs from the independent fixture fields or order");
        auto restored = importNativeStomped(renderer,7,resources,NativeStompedSave::parse(exported.encode()));
        expect(project(*restored.board).encode() == exported.encode(),"Native scene changed on repeated export");
        if (!artifact.empty()) { saveStomped(parent/(artifact+".dsv"),before); }
        std::vector<std::uint32_t> first(640*480), second(first.size());
        std::ofstream trace, fields;
        if (!artifact.empty()) {
            trace.open(parent/(artifact+".csv")); trace.precision(9);
            trace << "tick,gameTime,score,mask,effects,collections,falling,dynamite,explosions,shells,whites,yolks,stars,hatchlings,popups\n";
            if (artifact == "native-scene-mixed") {
                fields.open(parent/(artifact+"-fields.csv")); fields.precision(9);
                fields << "gameTime,list,index,kind,offset,format,value\n";
            }
        }
        for (unsigned tick = 0; tick <= ticks; ++tick) {
            if (trace.is_open()) {
                const auto& b = *restored.board; const auto& d = b.debris();
                trace << tick << ',' << b.gameTime() << ',' << b.score() << ',' << b.bonuses().mask() << ',' << b.bonuses().effects().size()
                    << ',' << b.bonuses().collections().size() << ',' << b.fallingEggs() << ',' << b.fallingDynamites() << ',' << b.explosions()
                    << ',' << b.shellFragments() << ',' << d.whites.size() << ',' << d.yolks.size() << ',' << d.stars.size()
                    << ',' << d.hatchlings.size() << ',' << b.scorePopups().size() << '\n';
            }
            if (fields.is_open()) {
                const auto s = project(*restored.board);
                const auto dump = [&](const auto& objects, const char* list) {
                    for (std::size_t i = 0; i < objects.size(); ++i) {
                        const auto& o = objects[i];
                        for (const auto& word : o.fields.words) {
                            const auto offset = word.first;
                            const bool floating = offset == 4 || offset == 8 ||
                                (o.kind == 1 || o.kind == 2 || o.kind == 7 ? offset == 28 || offset == 32 :
                                o.kind == 3 || o.kind == 4 ? offset == 20 || offset == 24 :
                                o.kind == 5 ? offset >= 28 : o.kind == 6 ? offset == 36 :
                                o.kind == 8 ? offset >= 16 && offset <= 28 : o.kind == 9 && offset >= 24);
                            fields << s.game.integer(460) << ',' << list << ',' << i << ',' << o.kind << ',' << offset << ',' << (floating ? "float" : "word") << ',';
                            if (floating) { fields << o.fields.number(offset); } else { fields << o.fields.integer(offset); }
                            fields << '\n';
                        }
                    }
                };
                dump(s.scene,"scene"); dump(s.popups,"popups");
            }
            if (tick%10 == 0) {
                clearFrame(renderer); source.board->draw();
                expect(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,first.data(),640*4) == 0,SDL_GetError());
                clearFrame(renderer); restored.board->draw();
                expect(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,second.data(),640*4) == 0,SDL_GetError());
                expect(first == second,"Native scene export changed particle layering or bonus drawing");
                if (!artifact.empty() && tick == 0) {
                    SDL_Surface* image = SDL_CreateRGBSurfaceWithFormatFrom(first.data(),640,480,32,640*4,SDL_PIXELFORMAT_ARGB8888);
                    expect(image != nullptr,SDL_GetError()); const int saved = SDL_SaveBMP(image,(parent/(artifact+".bmp")).u8string().c_str());
                    SDL_FreeSurface(image); expect(saved == 0,SDL_GetError());
                }
            }
            expect(captureStomped(*source.board,resources,resource,difficulty).state == captureStomped(*restored.board,resources,resource,difficulty).state,
                "Native export/reload changed bonus awards, particle physics or removal timing");
            if (tick < ticks) { source.board->update(); restored.board->update(); }
        }
        expect((!trace.is_open() || bool(trace)) && (!fields.is_open() || bool(fields)),"Could not write native scene runtime trace");
    };
    for (unsigned type = 1; type <= 10; ++type) {
        auto s = base; s.effects = {effect(type,type <= 4 ? 499 : type <= 7 ? 2 : 1)};
        s.game.words[300] = type <= 7 ? 1u<<(type-1) : 0;
        verify(s,"",30);
    }
    for (const bool multiplierFirst : {true,false}) {
        auto s = base; s.effects = multiplierFirst ? std::vector<NativeSaveFields>{effect(2),effect(8)} : std::vector<NativeSaveFields>{effect(8),effect(2)};
        s.game.words[300] = 2;
        verify(s,multiplierFirst ? "native-scene-award-first" : "native-scene-award-last",35);
    }
    for (const unsigned remaining : {0u,1u}) {
        auto s = base; s.effects = {effect(1,remaining)}; s.game.words[300] = 1; verify(s,"",3);
    }
    auto mixed = base; mixed.effects = {effect(1,700),effect(2,700)}; mixed.game.words[300] = 3;
    // Deliberately interleave types, with both variants of kind 2 and text lists.
    for (const unsigned kind : {9u,1u,6u,2u,5u,8u,7u,3u,4u}) { mixed.scene.push_back(scene(kind)); }
    mixed.scene[5].fields.words[32] = 1; mixed.scene[5].fields.words[40] = 20;
    auto dynamite = scene(2,300,250); dynamite.fields.words[20] = 0; dynamite.fields.words[24] = 2; mixed.scene.push_back(dynamite);
    mixed.popups = {scene(6,250,300)};
    verify(mixed,"native-scene-mixed",100);
    auto collection = base; collection.scene = {scene(8)}; collection.scene[0].fields.words[40] = 1;
    verify(collection,"",4);
    std::cout << "Native SAV bonus 1-10, award order/expiry, all scene kinds, layered text, pixels and continuation passed\n";
}

void testNativeMotionExport(SDL_Renderer* renderer, const ImageLoader& resources, NativeStompedSave base,
    const std::string& resource, int difficulty, const std::filesystem::path& parent)
{
    base.grid.serializedTail[23] = 0; base.marks.clear();
    for (auto& cell : base.grid.cells) { cell &= ~0x100u; }
    base.game.words[364] = 1;
    const auto project = [&](const StompedBoardPreview& board) {
        return captureNativeStomped(board,resources,resource,difficulty,"Motion export",base.thumbnail,12345);
    };
    const auto verify = [&](StompedBoardPreview& board, const std::string& artifact, unsigned expectedFlights) {
        const auto before = captureStomped(board,resources,resource,difficulty);
        const auto exported = project(board);
        expect(captureStomped(board,resources,resource,difficulty).state == before.state,"Motion export changed the live state or RNG");
        const auto parsed = NativeStompedSave::parse(exported.encode());
        expect(parsed.flights.size() == expectedFlights && parsed.sling.flag(2724) == board.changingCharge(),
            "Motion export lost a projectile or charge replacement");
        auto restored = importNativeStomped(renderer,7,resources,parsed);
        expect(project(*restored.board).encode() == exported.encode(),"Motion state changed on native SAV reload");
        if (!artifact.empty()) {
            saveStomped(parent/(artifact+".dsv"),before);
            // Reference samples are produced after the native reload, with the
            // same seed. No unsaved MT/selection state is assumed to survive.
            auto reference = importNativeStomped(renderer,7,resources,parsed);
            std::ofstream trace(parent/(artifact+".csv")); trace.precision(9);
            trace << "tick,gameTime,loadedType,loadedY,swapping,offset,heldType,thrownX,thrownY,flights,x0,y0,vx0,vy0,x1,y1,vx1,vy1\n";
            unsigned samples = 0;
            for (unsigned tick = 0; tick <= 130; ++tick) {
                try {
                    const auto s = project(*reference.board);
                    trace << tick << ',' << s.game.integer(460) << ',' << (s.loaded ? int(s.loaded->type) : -1) << ',' << (s.loaded ? s.loaded->y : 0)
                        << ',' << s.sling.flag(2724) << ',' << s.sling.integer(2732) << ',' << (s.held ? int(s.held->type) : -1)
                        << ',' << (s.thrown ? s.thrown->x : 0) << ',' << (s.thrown ? s.thrown->y : 0) << ',' << s.flights.size();
                    for (unsigned i = 0; i < 2; ++i) { for (const auto offset : {24u,28u,36u,40u}) {
                        trace << ',' << (i < s.flights.size() ? s.flights[i].number(offset) : 0);
                    } }
                    trace << '\n'; ++samples;
                } catch (const std::exception&) { break; } // Impact creates the still-unsupported transient scene.
                reference.board->update();
            }
            expect(samples >= 20 && bool(trace),"Motion runtime reference was too short or could not be written");
        }
        for (unsigned tick = 0; tick < 12; ++tick) {
            board.update(); restored.board->update();
            expect(project(board).encode() == project(*restored.board).encode(),"Projectile, delivery or swap continuation diverged after SAV reload");
        }
    };
    for (const unsigned tick : {0u,1u,20u,29u,30u,40u,43u}) {
        auto game = importNativeStomped(renderer,7,resources,base); auto& board = *game.board;
        board.handleEvent(pointer(SDL_MOUSEMOTION,620,421),true);
        board.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,620,421),true);
        for (unsigned step = 1; step <= tick; ++step) {
            if (tick == 43 && step == 40) { board.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,620,421),true); }
            board.update();
        }
        verify(board,tick == 1 ? "native-motion-flight" : tick == 43 ? "native-motion-multiple" : "",tick == 43 ? 2 : 1);
    }
    {
        auto bomb = base; bomb.loaded->type = 0; bomb.loaded->bonus = 0; bomb.loaded->spark = 1.7f;
        auto game = importNativeStomped(renderer,7,resources,bomb);
        game.board->handleEvent(pointer(SDL_MOUSEMOTION,620,421),true); game.board->handleEvent(pointer(SDL_MOUSEBUTTONDOWN,620,421),true);
        game.board->update(); clearFrame(renderer); game.board->draw();
        const auto projected = project(*game.board);
        expect(projected.flights[0].integer(4) == 0 && projected.flights[0].number(12) > 0,"Bomb spark phase was not exported");
        verify(*game.board,"",1);
    }
    for (const bool pending : {true,false}) { for (const unsigned offset : pending ? std::vector<unsigned>{0,55} : std::vector<unsigned>{56,2,1}) {
        auto swap = base; swap.sling.words[2724] = 1; swap.sling.words[2732] = offset;
        swap.loaded->y += float(offset);
        if (pending) { swap.replacing = NativeSavedEgg{3,0,0,123,456}; }
        else { swap.loaded->type = 3; }
        auto game = importNativeStomped(renderer,7,resources,swap);
        game.board->handleEvent(pointer(SDL_MOUSEBUTTONDOWN,400,0),true);
        expect(!game.board->shotInFlight(),"Swap fixture accepted a premature shot");
        verify(*game.board,pending && offset == 55 ? "native-motion-swap55" : !pending && offset == 1 ? "native-motion-swap1" : "",0);
        const auto current = project(*game.board);
        expect(!pending || current.loaded->type == (offset == 55 ? 3u : 1u),"Replacement did not cross the saved handoff boundary");
    } }
    for (const unsigned kind : {0u,1u,2u}) {
        auto feeder = base; feeder.held.reset(); feeder.sling.words[2724] = 0;
        native_fixture::number(feeder.feeder,16,160.f); feeder.feeder.words[57] = kind == 1; feeder.feeder.words[58] = kind == 2;
        if (kind == 2) { feeder.held = base.held; }
        auto game = importNativeStomped(renderer,7,resources,feeder); verify(*game.board,"",0);
    }
    {
        auto flashing = base; NativeSaveFields flash;
        flash.words = {{12,175},{16,1},{20,15},{24,base.loaded->type}}; flashing.flash = flash;
        auto game = importNativeStomped(renderer,7,resources,flashing);
        const auto saved = project(*game.board);
        expect(saved.flash && saved.flash->integer(12) == 175 && saved.flash->integer(24) == int(base.loaded->type),
            "SAV export discarded the charge flash clocks or original type");
    }
    std::cout << "Native SAV moving eggs, multi-flight/bomb, delivery clocks and replacement boundaries passed\n";
}

void testNativeExport(SDL_Renderer* renderer, const ImageLoader& resources, const NativeStompedSave& source,
    const std::filesystem::path& parent)
{
    expect(source.encode() == native_fixture::encode(source),"Production SAV encoder differs from the independently used fixture encoder");
    const auto originalBytes = resources.readBinary(source.game.integer(120) == 2 ? "slot2.sav" : "slot4.sav",32*1024*1024);
    const auto reencoded = source.encode();
    expect(reencoded.size() == originalBytes.size() &&
        std::equal(reencoded.begin()+NativeSaveHeader::byteSize,reencoded.end(),originalBytes.begin()+NativeSaveHeader::byteSize),
        "Production SAV wire body differs byte-for-byte from the supplied original file");
    auto imported = importNativeStomped(renderer,7,resources,source); auto& board = *imported.board;
    // Let the imported entrance descent finish, without firing or changing the source files.
    for (unsigned tick = 0; tick < 240; ++tick) { board.update(); }
    const auto before = captureStomped(board,resources,imported.resource,imported.difficulty);
    const auto native = captureNativeStomped(board,resources,imported.resource,imported.difficulty,"Port export",source.thumbnail,12345);
    expect(captureStomped(board,resources,imported.resource,imported.difficulty).state == before.state,
        "Native export consumed RNG or changed the live board");
    const auto parsed = NativeStompedSave::parse(native.encode());
    auto reloaded = importNativeStomped(renderer,7,resources,parsed);
    const auto& restored = *reloaded.board;
    expect(restored.grid().cells == board.grid().cells && restored.grid().originY == board.grid().originY &&
        restored.grid().lastRow == board.grid().lastRow && restored.score() == board.score() &&
        restored.roundNumber() == board.roundNumber() && restored.gameTime() == board.gameTime() &&
        restored.loadedType() == board.loadedType() && restored.loadedBonus() == board.loadedBonus() &&
        restored.pressure().remaining() == board.pressure().remaining() && restored.pressure().meter() == board.pressure().meter() &&
        restored.feeder().held()->egg.type == board.feeder().held()->egg.type && restored.feeder().held()->egg.bonus == board.feeder().held()->egg.bonus,
        "Export/import lost stable gameplay fields");
    expect(parsed.embedded == source.embedded && parsed.game.words.at(576) == source.game.words.at(576) &&
        parsed.description == "Port export" && parsed.selectionSeed == 12345 && parsed.roundIndex == board.roundIndex(),
        "Native export changed its EGG, score identity, seed or metadata");
    TestDirectory directory(parent); const auto file = directory.path/"SLOT7.SAV";
    writeNewNativeStomped(file,native);
    bool rejected = false; try { writeNewNativeStomped(file,native); } catch (const std::exception&) { rejected = true; }
    expect(rejected && std::filesystem::file_size(file) == native.encode().size(),"SAV export overwrote an existing file");
    for (unsigned kind = 0; kind < 3; ++kind) {
        auto bad = native;
        if (kind == 0) { bad.description = std::string(20,'x'); }
        else if (kind == 1) { bad.thumbnail.pixels.pop_back(); }
        else { bad.nextRoundOffset = 0; }
        rejected = false; try { writeNewNativeStomped(directory.path/"bad.sav",bad); } catch (const std::exception&) { rejected = true; }
        expect(rejected && !std::filesystem::exists(directory.path/"bad.sav"),"Invalid SAV metadata created a partial file");
    }
    saveStomped(parent/("native-export-"+std::to_string(imported.difficulty)+".dsv"),before);
    board.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,400,0),true);
    expect(board.shotInFlight(),"Native export fixture could not fire");
    const auto moving = captureNativeStomped(board,resources,imported.resource,imported.difficulty,"Port export",source.thumbnail,12345);
    expect(moving.flights.size() == 1 && moving.thrown && !moving.loaded,"SAV export discarded the launched or carried egg");
    auto fresh = settledBoard(renderer,7,resources,StompedLevels::load(resources,imported.resource),imported.difficulty,12345);
    const auto freshSave = captureNativeStomped(fresh,resources,imported.resource,imported.difficulty,"Fresh port game",source.thumbnail,12345);
    std::uint32_t hatchPeriod = 0;
    for (unsigned i = 0; i < 4; ++i) { hatchPeriod |= std::uint32_t(freshSave.grid.serializedTail[24+i])<<(8*i); }
    expect(hatchPeriod == GridHatchMarks::period(fresh.round().parameter),"Fresh port export did not rebuild the original runtime hatch period");
    auto freshReloaded = importNativeStomped(renderer,7,resources,NativeStompedSave::parse(freshSave.encode()));
    expect(freshReloaded.board->grid().cells == fresh.grid().cells && freshReloaded.board->loadedType() == fresh.loadedType() &&
        freshReloaded.board->roundNumber() == 1 && freshReloaded.board->score() == 0,"Fresh port game did not survive original SAV projection");
    saveStomped(parent/("native-export-fresh-"+std::to_string(imported.difficulty)+".dsv"),
        captureStomped(fresh,resources,imported.resource,imported.difficulty));
    if (imported.difficulty == 1) {
        testNativeMotionExport(renderer,resources,freshSave,imported.resource,imported.difficulty,parent);
        testNativeSceneExport(renderer,resources,freshSave,imported.resource,imported.difficulty,parent);
    }
    std::cout << "Native SAV wire encoding, stable projection, reseeding, live-state preservation and create-only export passed\n";
}

void testOccupiedBombTargets(SDL_Renderer* renderer,const ImageLoader& resources,const StompedLevels& bombLevels)
{
    // Native 0x417020 interleaves each occupied target's explosion with its
    // own baby/debris callback rather than batching all target flashes first.
    auto markedBombLevels=bombLevels;auto& markedBombGrid=markedBombLevels.rounds[0].grid;
    markedBombGrid.cells[400]=1u|0x100u;markedBombGrid.cells[501]=2u|0x100u;
    auto markedBombBoard=settledBoard(renderer,7,resources,markedBombLevels,1,24690);RecordedAudio markedBombAudio;
    markedBombBoard.setAudio(&markedBombAudio);const auto originalBombGrid=markedBombBoard.grid();
    markedBombBoard.handleEvent(pointer(SDL_MOUSEMOTION,400,0),true);markedBombBoard.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,400,0),true);
    expect(markedBombBoard.shotInFlight(),"Marked bomb audio fixture did not launch through SDL");markedBombAudio.sounds.clear();
    for(unsigned i=0;i<200&&markedBombBoard.shotInFlight();++i) { markedBombBoard.update(); }
    std::vector<std::string> expectedBombSounds{"explosion","kaboom"};unsigned markedBombTargets=0;
    for(const auto p:markedBombBoard.lastResolution().bombTargets) {
        expectedBombSounds.emplace_back("explosion");
        if(originalBombGrid.cell(p.column,p.row)&0x100u) { expectedBombSounds.emplace_back("mama1");++markedBombTargets; }
    }
    std::vector<std::string> targetSounds;
    for(const auto& s:markedBombAudio.sounds) { if(s=="explosion"||s=="kaboom"||s=="mama1") { targetSounds.push_back(s); } }
    // The independently running grid warning may sound while this bomb flies.
    // Compare the complete relevant callback stream without that ambient cue.
    if(markedBombTargets!=2||markedBombBoard.lastResolution().bombHits!=3||targetSounds!=expectedBombSounds) {
        std::cerr<<"occupied bomb: marked="<<markedBombTargets<<" hits="<<markedBombBoard.lastResolution().bombHits<<" got:";
        for(const auto& s:markedBombAudio.sounds) { std::cerr<<' '<<s; }std::cerr<<" expected:";
        for(const auto& s:expectedBombSounds) { std::cerr<<' '<<s; }std::cerr<<'\n';
    }
    expect(markedBombTargets==2&&markedBombBoard.lastResolution().bombHits==3&&targetSounds==expectedBombSounds,
        "Stomped bomb target explosion did not precede its own mama/debris callback");
    expect(markedBombBoard.debris().hatchlings.size()==2&&markedBombBoard.shellEffects().size()==12,
        "Marked bomb fixture lost actual hatchlings or target shell pieces");
}

void testTankVoices(SDL_Renderer* renderer, const ImageLoader& resources, const StompedLevels& original)
{
    auto bomb=original;auto& r=bomb.rounds[0];r.intervalParameter=3;r.grid={};r.grid.originY=25;r.grid.lastRow=4;r.grid.setEggTypeLimit(5);
    r.grid.cells[0]=5;r.grid.cells[400]=18;r.grid.cells[501]=19;r.grid.cells[602]=3;r.grid.cells[603]=2;r.grid.cells[604]=2;
    r.eggSequence.fill(20);r.eggSequence[0]=0;r.eggSequence[1]=1;r.extraSequence.fill(0);
    testOccupiedBombTargets(renderer,resources,bomb);
    constexpr const char* voices[] = {"","fireinthehole","charge","kaboom","blastit"};
    const auto shot = [&](bool danger, bool bomb, unsigned seed, bool reward=false) {
        auto levels = original; auto& round = levels.rounds[levels.startingRound(1)];
        round.grid.cells.fill(0); round.grid.attachments.clear(); round.grid.originY = danger ? 340.f : 25.f;
        round.grid.lastRow = 1; round.grid.cells[0] = 2;
        std::fill(round.grid.serializedTail.begin()+12,round.grid.serializedTail.end(),0);
        round.grid.setEggTypeLimit(5);
        for (int column = 3; column <= 6; ++column) { round.grid.cells[column*100] = 1; }
        round.grid.cells[401] = 1;
        round.eggSequence.fill(1); round.eggSequence[0] = bomb ? 0 : 1; round.extraSequence.fill(0);
        auto board = settledBoard(renderer,7,resources,std::move(levels),1,seed);
        RecordedAudio audio; board.setAudio(&audio);
        board.handleEvent(pointer(SDL_MOUSEMOTION,400,0),true);
        board.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,400,0),true);
        auto probe=EggFlight::launch(250+board.horizontalOffset(),board.aimAngle(),bomb?0:1);
        for (unsigned tick = 0; tick < 200 && board.shotInFlight(); ++tick) {
            auto grid=board.grid();probe.update(grid,board.boardWidth());
            if(reward&&probe.state()!=EggFlight::State::Flying) {
                // Explicitly stage one scene exit alongside a real SDL impact.
                auto& babies=const_cast<EggDebris&>(board.debris()).hatchlings;
                babies.emplace_back(220,651,0);babies.back().hold=0;
                const auto before=audio.sounds.size();board.setModalPaused(true);board.update();board.setModalPaused(false);
                expect(audio.sounds.size()==before&&babies.size()==1,"Pause consumed the staged hatchling reward");
            }
            board.update();
        }
        expect(!board.shotInFlight() && (bomb || board.lastResolution().matched.size() >= 5),"Tank voice fixture did not resolve its intended shot");
        unsigned emitted = 0;
        for (unsigned word = 1; word <= 4; ++word) {
            emitted += unsigned(std::count(audio.sounds.begin(),audio.sounds.end(),voices[word]));
        }
        if (danger) {
            expect(board.pressure().dangerTicks() && board.tank().pose() == Tank::Pose::Blink && emitted == 0,
                "Danger failed to suppress Tank speech at the gameplay/audio boundary");
            return 0u;
        }
        const auto word = board.tank().wordFrame();
        expect(board.tank().pose() == Tank::Pose::Speaking && emitted == 1 &&
            std::count(audio.sounds.begin(),audio.sounds.end(),voices[word]) == 1,
            "Tank's selected speech did not emit exactly one corresponding voice");
        expect(!bomb || word == 3,"Bomb emitted another voice instead of Kaboom");
        const auto voice = std::find(audio.sounds.begin(),audio.sounds.end(),voices[word]);
        const auto explosion = std::find(audio.sounds.begin(),audio.sounds.end(),"explosion");
        expect(explosion < voice,"Tank voice order relative to destruction differs from native calls");
        if(reward) {
            const auto issued=std::find(audio.sounds.begin(),audio.sounds.end(),"reward");
            expect(issued!=audio.sounds.end()&&voice<issued&&issued+1==audio.sounds.end()&&std::count(audio.sounds.begin(),audio.sounds.end(),"reward")==1,
                "Hatchling reward preceded same-tick projectile/Tank callbacks");
            expect(board.debris().hatchlings.empty(),"Staged scene reward did not remove the hatchling");
            const auto count=audio.sounds.size();board.update();expect(audio.sounds.size()==count,"Hatchling reward or impact audio repeated");
        }
        return 1u<<(word-1);
    };
    unsigned seen = 0;
    for (unsigned seed = 1; seed <= 32 && seen != 15; ++seed) { seen |= shot(false,false,seed); }
    expect(seen == 15,"Tank voice scenarios did not cover all four original phrases");
    shot(false,true,24690); shot(true,false,24690); shot(true,true,24690);
    shot(false,false,24690,true);shot(false,true,24690,true);
    std::cout << "Tank four voices, single dispatch, bomb/destruction ordering and danger suppression passed\n";
}

void testSavePresentation(SDL_Renderer* renderer, SDL_Surface* surface, const ImageLoader& resources,
    const std::filesystem::path& parent, TitlePreview& background)
{
    const auto properties = Properties::parse(resources.readText("properties/default.xml"));
    auto catalog = SaveGameCatalog::load(resources,{});
    expect(!catalog.entries.empty(),"Save presentation fixture needs an original save header");
    if (catalog.entries.size() > 5) { catalog.entries.resize(5); }
    std::array<SaveGameEntry,8> slots{};
    for (unsigned i = 0; i < catalog.entries.size(); ++i) { slots[i] = catalog.entries[i]; slots[i].occupied = true; }
    const auto tiny = BitmapFont::load(resources,"data/tinyfont.txt");
    const auto expectText = [&](const std::string& value, int centerX, int top) {
        const auto layout = tiny.layout(value); unsigned checked = 0;
        for (const auto& glyph : layout.glyphs) {
            const auto& atlas = tiny.layers()[glyph.layer].atlas;
            for (int y = 0; y < glyph.source.h; ++y) { for (int x = 0; x < glyph.source.w; ++x) {
                const auto expected = atlas.pixels[(glyph.source.y+y)*atlas.width+glyph.source.x+x];
                if ((expected>>24) != 255) { continue; }
                SDL_Rect pixel{centerX-layout.width/2+glyph.destination.x+x,top+glyph.destination.y+y,1,1};
                Uint32 actual = 0;
                expect(SDL_RenderReadPixels(renderer,&pixel,SDL_PIXELFORMAT_ARGB8888,&actual,4) == 0,SDL_GetError());
                expect((actual&0xffffff) == (expected&0xffffff),"Save label differs from native TinyFont position or color"); ++checked;
            } }
        }
        expect(checked > 5,"Save label comparison did not cover opaque glyph pixels");
    };
    SaveGameDialog dialog(renderer,7,resources,properties,slots);
    const auto draw = [&] { clearFrame(renderer); background.draw(); dialog.draw(); };
    draw();
    const auto bounds = dialog.bounds(), save = dialog.saveBounds(), cancel = dialog.cancelBounds();
    expect(bounds.x == 190 && bounds.y == 15 && bounds.w == 428 && bounds.h == 450 &&
        save.x == 306 && save.y == 383 && save.w == 96 && save.h == 32 &&
        cancel.x == 406 && cancel.y == 383,"Save window or footer differs from native Resize");
    expectText(slots[0].mode,284,165); expectText(slots[0].description,284,242);
    expectText(properties.string("EMPTY"),524,265); expectText(properties.string("EMPTY"),524,342);
    const auto thumb = dialog.slotBounds(0);
    expect(thumb.x == 254 && thumb.y == 177 && thumb.w == 60 && thumb.h == 60,"Save thumbnail moved away from its native rectangle");
    std::array<Uint32,3600> pixels{};
    expect(SDL_RenderReadPixels(renderer,&thumb,SDL_PIXELFORMAT_ARGB8888,pixels.data(),60*4) == 0,SDL_GetError());
    expect(slots[0].thumbnail.has_value(),"Save presentation fixture has no thumbnail");
    for (unsigned i = 0; i < pixels.size(); ++i) {
        expect(pixels[i] == (slots[0].thumbnail->pixels[i]|0xff000000u),"Save thumbnail treated native RGB bytes as alpha");
    }
    dialog.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,280,200),false);
    dialog.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,280,200,8),true);
    expect(dialog.selected() == -1,"Save slot accepted an unfocused or foreign-window click");
    dialog.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,280,200),true); draw();
    SDL_Rect frame{252,175,1,1}; Uint32 selected = 0;
    expect(SDL_RenderReadPixels(renderer,&frame,SDL_PIXELFORMAT_ARGB8888,&selected,4) == 0 && selected == 0xffffffffu,
        "Selected save slot did not have its native white frame");
    expect(SDL_SaveBMP(surface,(parent/"save-layout.bmp").u8string().c_str()) == 0,SDL_GetError());

    IntroMenuState state; state.setSaveGames(catalog.entries.size());
    state.press(11); state.release(7); state.commitTransition();
    SdlUiFont font(renderer,BitmapFont::load(resources,"data/tinyfont.txt"));
    SdlUiFont emptyFont(renderer,BitmapFont::load(resources,"data/AnnounceFont.txt"),-4);
    SaveGamePicker picker(renderer,catalog,state,font,emptyFont,properties.string("NO_GAMES")); picker.refresh();
    clearFrame(renderer); SdlUiGraphics g(renderer,335,130); picker.Draw(&g);
    expectText(slots[0].mode,380,135); expectText(slots[0].description,380,208);
    SDL_Rect sample{336,220,1,1}; Uint32 panel = 0;
    expect(SDL_RenderReadPixels(renderer,&sample,SDL_PIXELFORMAT_ARGB8888,&panel,4) == 0,SDL_GetError());
    SDL_Rect band{350,219,240,6}; std::array<Uint32,240*6> bandPixels{};
    expect(SDL_RenderReadPixels(renderer,&band,SDL_PIXELFORMAT_ARGB8888,bandPixels.data(),240*4) == 0,SDL_GetError());
    expect(std::all_of(bandPixels.begin(),bandPixels.end(),[&](Uint32 pixel) { return pixel == panel; }),
        "Continue retained the extra filename row below the original description");
    picker.MouseDown(45,45,0,1); expect(state.saveGame() == 0,"Continue thumbnail hit rectangle moved");
    std::cout << "Save/Continue native layout, labels, opaque thumbnails and slot selection passed\n";
}

void testSaveSlots(SDL_Renderer* renderer, SDL_Surface* surface, const ImageLoader& resources, const std::filesystem::path& parent)
{
    TestDirectory directory(parent); const auto quick = directory.path/"stomped.dsv";
    const auto original = resources.readBinary("slot4.sav",32*1024*1024);
    TitlePreview title(renderer,7,resources,"properties/default.xml",{}, {}, {},{},quick);
    title.loadNativeSave("slot4.sav"); title.draw();
    testSavePresentation(renderer,surface,resources,parent,title);
    const auto buttonAtlas = resources.load("images/pausebuttons",false);
    const auto expectSaveButton = [&](int sourceX, int pressedOffset) {
        clearFrame(renderer); title.draw();
        SDL_Rect area{32+pressedOffset,285+pressedOffset,25,24};
        std::array<Uint32,25*24> pixels{};
        expect(SDL_RenderReadPixels(renderer,&area,SDL_PIXELFORMAT_ARGB8888,pixels.data(),25*4) == 0,SDL_GetError());
        unsigned checked = 0;
        for (int y = 0; y < 24; ++y) { for (int x = 0; x < 25; ++x) {
            const auto expected = buttonAtlas.pixels[y*buttonAtlas.width+sourceX+x];
            if ((expected>>24) == 255) {
                expect((pixels[y*25+x]&0xffffff) == (expected&0xffffff),"Save icon crop or pressed offset differs from native atlas frames 4/5");
                ++checked;
            }
        } }
        expect(checked > 50,"Save icon comparison did not cover enough opaque pixels");
    };
    expectSaveButton(100,0);
    title.handleEvent(pointer(SDL_MOUSEMOTION,44,297),true); expectSaveButton(125,0);
    title.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,44,297),true); expectSaveButton(125,1);
    expect(!title.saveDialog(),"Save icon opened its dialog on press");
    title.handleEvent(pointer(SDL_MOUSEMOTION,400,200),true);
    title.handleEvent(pointer(SDL_MOUSEBUTTONUP,400,200),true); title.update();
    expect(!title.saveDialog(),"Dragging out of the save icon still opened its dialog");
    expectSaveButton(100,0);
    const auto click = [&](int x, int y) {
        title.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,x,y),true); title.handleEvent(pointer(SDL_MOUSEBUTTONUP,x,y),true); title.update();
    };
    const auto enter = [&] { title.handleEvent(key(SDLK_RETURN),true); title.update(); };
    const auto escape = [&] { title.handleEvent(key(SDLK_ESCAPE),true); title.update(); };
    const auto describe = [&](const char* value) {
        auto select = key(SDLK_a); select.key.keysym.mod = KMOD_CTRL; title.handleEvent(select,true);
        SDL_Event text{}; text.type = SDL_TEXTINPUT; text.text.windowID = 7; SDL_strlcpy(text.text.text,value,sizeof(text.text.text));
        title.handleEvent(text,true);
    };
    title.handleEvent(key(SDLK_p),true);
    const auto paused = captureStomped(*title.board(),resources,title.stompedResource(),title.difficulty());
    title.handleEvent(key(SDLK_F6),true);
    title.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,400,0),true);
    expect(!title.saveDialog() && title.paused(),"Save dialog opened inside input dispatch or failed to lock the board");
    title.update(); expect(title.saveDialog(),"F6 did not open the slot picker");
    for (unsigned tick = 0; tick < 30; ++tick) { title.update(); }
    expect(captureStomped(*title.board(),resources,title.stompedResource(),title.difficulty()).state == paused.state,
        "Open slot picker advanced the paused game");
    enter(); expect(title.saveDialog() && !title.saveDescription(),"Save accepted a missing slot selection");
    const auto slot = title.saveDialog()->slotBounds(7); click(slot.x+20,slot.y+20); enter();
    expect(title.saveDescription() && !std::filesystem::exists(SaveGameCatalog::slotPath(quick,7)),"Slot selection wrote before description approval");
    describe("cancelled"); escape(); expect(title.saveDialog() && !title.saveDescription(),"Description cancel lost the slot picker");
    escape();
    expect(!title.saveDialog() && title.paused() && captureStomped(*title.board(),resources,title.stompedResource(),title.difficulty()).state == paused.state,
        "Save cancellation changed the party or manual pause");
    title.handleEvent(key(SDLK_p),true); title.draw();
    const auto before = captureStomped(*title.board(),resources,title.stompedResource(),title.difficulty());
    click(44,297); expect(title.saveDialog(),"Native sidebar disk button did not open save slots");
    title.draw(); expect(SDL_SaveBMP(surface,(parent/"save-slots.bmp").u8string().c_str()) == 0,SDL_GetError());
    click(slot.x+20,slot.y+20); enter(); describe("checkpoint-seven");
    title.draw(); expect(SDL_SaveBMP(surface,(parent/"save-description.bmp").u8string().c_str()) == 0,SDL_GetError());
    title.handleEvent(key(SDLK_RETURN),true);
    expect(title.showingBoard(),"Description approval replaced the board inside input dispatch"); title.update();
    const auto path = SaveGameCatalog::slotPath(quick,7); auto saved = readStomped(path);
    expect(title.showingBoard() && title.saveNotice() && title.paused() && saved.description == "checkpoint-seven" && saved.thumbnail && saved.thumbnail->pixels.size() == 3600 &&
        saved.state == before.state && !std::filesystem::exists(quick) && resources.readBinary("slot4.sav",32*1024*1024) == original,
        "Slot save lost frozen state/metadata, wrote F5 or modified original SAV");
    const auto frozen = captureStomped(*title.board(),resources,title.stompedResource(),title.difficulty());
    click(75,170); title.handleEvent(key(SDLK_F5),true);
    for (unsigned tick = 0; tick < 40; ++tick) { title.update(); }
    expect(title.saveNotice() && !title.newGameConfirmation() && !std::filesystem::exists(quick) &&
        captureStomped(*title.board(),resources,title.stompedResource(),title.difficulty()).state == frozen.state,
        "Save-success dialog leaked input or advanced the saved game");
    title.draw(); expect(SDL_SaveBMP(surface,(parent/"save-complete.bmp").u8string().c_str()) == 0,SDL_GetError());
    auto foreignEnter = key(SDLK_RETURN); foreignEnter.key.windowID = 8; title.handleEvent(foreignEnter,true); title.update();
    expect(title.saveNotice(),"Foreign-window Enter closed save confirmation");
    const auto okay = title.saveNotice()->yesBounds();
    title.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,okay.x+20,okay.y+16),true);
    title.handleEvent(SDL_Event{},false);
    title.handleEvent(pointer(SDL_MOUSEBUTTONUP,okay.x+20,okay.y+16),true); title.update();
    expect(title.saveNotice(),"Focus recovery confirmed a cancelled OK click");
    title.handleEvent(key(SDLK_RETURN),true);
    expect(title.showingBoard() && title.saveNotice(),"Save confirmation returned to the menu inside input dispatch"); title.update();
    expect(!title.showingBoard() && !title.saveNotice() && title.menuPage() == IntroPage::Main,"OK did not finish the saved-game flow");
    click(400,270); click(480,430); click(480,430);
    expect(title.showingBoard() && captureStomped(*title.board(),resources,title.stompedResource(),title.difficulty()).state == saved.state,
        "Continue did not restore the selected port slot");
    title.handleEvent(key(SDLK_F6),true); title.update(); click(slot.x+20,slot.y+20); enter();
    expect(title.saveOverwrite() && !title.saveDescription(),"Occupied port slot skipped overwrite confirmation");
    escape(); expect(!title.saveOverwrite() && title.saveDialog(),"Overwrite No discarded the picker");
    enter();
    const auto yes = title.saveOverwrite()->yesBounds(); click(yes.x+20,yes.y+16);
    expect(title.saveDescription(),"Overwrite Yes did not open the previous description");
    describe("replacement");
    auto temporary = path; temporary += ".tmp"; std::filesystem::create_directory(temporary);
    { std::ofstream blocked(temporary/"block"); blocked << 'x'; }
    enter();
    expect(title.saveDescription() && title.showingBoard() && title.paused() && readStomped(path).description == "checkpoint-seven",
        "Failed overwrite lost the previous save or closed the retry dialog");
    std::filesystem::remove(temporary/"block"); std::filesystem::remove(temporary); enter();
    expect(title.saveNotice() && title.showingBoard(),"Successful overwrite did not open Game Saved");
    const auto overwriteOkay = title.saveNotice()->yesBounds();
    expect(overwriteOkay.w == 292 && overwriteOkay.h == 32,"Game Saved did not use a single full-width footer button");
    click(overwriteOkay.x+20,overwriteOkay.y+16);
    expect(!title.showingBoard() && readStomped(path).description == "replacement","Slot overwrite did not recover after a write failure");
    saved = readStomped(path);
    for (unsigned i = 0; i < 8; ++i) { saveStomped(SaveGameCatalog::slotPath(quick,i),saved); }
    click(400,270); click(480,430);
    const auto nativeCount = SaveGameCatalog::load(resources,{}).entries.size();
    expect(title.saves().entries.size() == nativeCount+8,"Continue omitted native or numbered port slots");
    click(535,405); // Next page, in the picker footer.
    const auto last = nativeCount+7;
    click(370+int(last%9%3)*90,165+int(last%9/3)*90);
    expect(title.selectedSave() == int(last),"Paged save picker selected the wrong catalog index");
    click(480,430); expect(title.showingBoard(),"Continue could not load a save from the second page");
    std::cout << "Save slots, description, overwrite, failure/retry, native preservation and paged Continue passed\n";
}

void testExtendedOptions(SDL_Renderer* renderer, const ImageLoader& resources, const std::filesystem::path& parent)
{
    const auto properties = Properties::parse(resources.readText("properties/default.xml"));
    OptionsDialog dialog(renderer,7,resources,properties,{});
    const auto click = [&](int x, int y) {
        dialog.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,x,y),true);
        dialog.handleEvent(pointer(SDL_MOUSEBUTTONUP,x,y),true); dialog.update();
    };
    const auto capture = [&](const char* name) {
        clearFrame(renderer); dialog.draw();
        std::vector<std::uint32_t> pixels(640*480);
        expect(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),640*4) == 0,SDL_GetError());
        auto* surface = SDL_CreateRGBSurfaceWithFormatFrom(pixels.data(),640,480,32,640*4,SDL_PIXELFORMAT_ARGB8888);
        expect(surface != nullptr,SDL_GetError());
        const int result = SDL_SaveBMP(surface,(parent/name).u8string().c_str()); SDL_FreeSurface(surface);
        expect(result == 0,SDL_GetError());
    };
    expect(!dialog.showingExtendedOptions() && !dialog.settings().dangerLineShake,"Options did not start on its main page");
    capture("options-extended-entry.bmp");
    dialog.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,400,300),true);
    expect(!dialog.showingExtendedOptions(),"Extended Options opened on press");
    dialog.handleEvent(pointer(SDL_MOUSEBUTTONUP,400,300),true);
    expect(!dialog.showingExtendedOptions(),"Extended Options opened inside its callback");
    dialog.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,263,160),true); dialog.update();
    expect(dialog.showingExtendedOptions() && !dialog.settings().dangerLineShake,"Old page input reached the new checkbox");
    click(263,198); click(391,198); click(451,134); click(400,235); click(400,268);
    expect(!dialog.settings().fullscreen && !dialog.settings().customCursors && dialog.settings().musicVolume == 0.85 &&
        !dialog.takeHighScoresRequest() && !dialog.takeCreditsRequest(),"Hidden Options controls reacted in Extended Options");
    click(263,160); expect(dialog.settings().dangerLineShake,"Extended Options checkbox did not toggle");
    capture("extended-options-preview.bmp");
    click(400,335);
    expect(!dialog.showingExtendedOptions() && !dialog.closeRequested() && dialog.settings().dangerLineShake,
        "Back closed Options or lost its draft");
    click(263,160); expect(dialog.settings().dangerLineShake,"Hidden extended checkbox reacted on the main page");
    dialog.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,400,300),true); dialog.handleEvent(SDL_Event{},false);
    dialog.handleEvent(pointer(SDL_MOUSEBUTTONUP,400,300),true); dialog.update();
    expect(!dialog.showingExtendedOptions(),"Focus recovery replayed the Extended Options click");
    click(400,300); dialog.handleEvent(key(SDLK_ESCAPE),true); dialog.update();
    expect(!dialog.showingExtendedOptions() && !dialog.closeRequested() && dialog.settings().dangerLineShake,
        "Extended Escape applied settings or closed its parent");
    click(400,300); dialog.handleEvent(key(SDLK_RETURN),true); dialog.update();
    expect(!dialog.showingExtendedOptions() && !dialog.closeRequested(),"Extended Enter closed its parent");
    dialog.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,400,90),true);
    dialog.handleEvent(pointer(SDL_MOUSEMOTION,410,100),true); dialog.handleEvent(pointer(SDL_MOUSEBUTTONUP,410,100),true);
    click(410,310); click(273,170); click(410,345);
    expect(!dialog.showingExtendedOptions() && !dialog.settings().dangerLineShake && dialog.bounds().x == 215 && dialog.bounds().y == 60,
        "Extended Options lost the dragged position or draft");
    click(410,345); expect(dialog.closeRequested(),"Main DONE did not close Options");
    std::cout << "Extended Options navigation, draft, hidden controls, focus and drag passed\n";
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
    testExtendedOptions(renderer.get(),resources,parent);
    testReplayRecoil(renderer.get(),resources,parent);
    {
        RecordedAudio speech;
        TitlePreview intro(renderer.get(),7,resources,"properties/default.xml"); intro.setAudio(&speech);
        for (unsigned tick = 0; tick < 16 && !intro.ready(); ++tick) { intro.update(); }
        const auto click = [&](int x, int y) {
            intro.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,x,y),true);
            intro.handleEvent(pointer(SDL_MOUSEBUTTONUP,x,y),true); intro.update();
        };
        click(320,450); expect(intro.showingMenu(),"Welcome fixture did not enter the menu");
        for (unsigned tick = 0; tick < 124; ++tick) { intro.update(); }
        expect(intro.introPose().body == 1 && std::count(speech.sounds.begin(),speech.sounds.end(),"inchypop") == 0,"Inchy body popped before tick 125");
        intro.update(); expect(intro.introPose().body == 0 && std::count(speech.sounds.begin(),speech.sounds.end(),"inchypop") == 1,"Inchy body/sound did not pop on tick 125");
        for (unsigned tick = 125; tick < 174; ++tick) { intro.update(); }
        expect(std::count(speech.sounds.begin(),speech.sounds.end(),"xwelcometodynomite") == 0,"Welcome voice played before tick 175");
        click(90,260); expect(intro.showingOptions(),"Welcome fixture did not open modal Options");
        for (unsigned tick = 0; tick < 50; ++tick) { intro.update(); }
        expect(intro.introTicks() == 174 && intro.introPose().mouth == -1,"Modal window advanced Inchy's face");
        expect(std::count(speech.sounds.begin(),speech.sounds.end(),"xwelcometodynomite") == 0,"Welcome clock advanced in modal Options");
        intro.handleEvent(key(SDLK_RETURN),true); intro.update();
        expect(!intro.showingOptions(),"Welcome fixture did not close Options");
        intro.handleEvent(SDL_Event{},false); for (unsigned tick = 0; tick < 50; ++tick) { intro.update(); }
        expect(std::count(speech.sounds.begin(),speech.sounds.end(),"xwelcometodynomite") == 0,"Welcome clock advanced without focus");
        intro.handleEvent(SDL_Event{},true); intro.update();
        expect(intro.introPose().mouth == 0,"Welcome mouth did not start with the voice");
        intro.draw();
        std::vector<std::uint32_t> closed(640*480), open(640*480);
        expect(SDL_RenderReadPixels(renderer.get(),nullptr,SDL_PIXELFORMAT_ARGB8888,closed.data(),640*4) == 0,SDL_GetError());
        for (unsigned tick = 0; tick < 5; ++tick) { intro.update(); }
        expect(intro.introPose().mouth == 1,"Welcome mouth frame did not change after five ticks");
        intro.draw();
        expect(SDL_RenderReadPixels(renderer.get(),nullptr,SDL_PIXELFORMAT_ARGB8888,open.data(),640*4) == 0,SDL_GetError());
        unsigned changed = 0;
        for (int y = 0; y < 480; ++y) { for (int x = 0; x < 640; ++x) {
            if (closed[std::size_t(y)*640+x] != open[std::size_t(y)*640+x]) {
                expect(x >= 242 && x < 265 && y >= 108 && y < 130,"Welcome animation changed pixels outside its mouth"); ++changed;
            }
        } }
        expect(changed > 0,"Welcome mouth frames rendered identically");
        expect(SDL_SaveBMP(surface.get(),(parent/"inchy-welcome-speaking.bmp").u8string().c_str()) == 0,SDL_GetError());
        for (unsigned tick = 0; tick < 50; ++tick) { intro.update(); }
        expect(std::count(speech.sounds.begin(),speech.sounds.end(),"xwelcometodynomite") == 1,"Welcome was skipped or repeated");
    }
    {
        RecordedAudio speech;
        TitlePreview intro(renderer.get(),7,resources,"properties/default.xml"); intro.setAudio(&speech);
        for (unsigned tick = 0; tick < 16 && !intro.ready(); ++tick) { intro.update(); }
        for (const auto point : {SDL_Point{320,450},SDL_Point{480,430},SDL_Point{400,220},SDL_Point{480,430},SDL_Point{480,430}}) {
            intro.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,point.x,point.y),true);
            intro.handleEvent(pointer(SDL_MOUSEBUTTONUP,point.x,point.y),true); intro.update();
        }
        expect(intro.showingBoard(),"Welcome cancellation fixture did not start Stomped");
        expect(speech.musicCues.back() == MusicCue::GameStart &&
            std::count(speech.musicCues.begin(),speech.musicCues.end(),MusicCue::Stomped) == 0,"New game omitted its jingle or started Stomped before shooting");
        for (unsigned tick = 0; tick < 200; ++tick) { intro.update(); }
        expect(std::count(speech.sounds.begin(),speech.sounds.end(),"xwelcometodynomite") == 0,"Menu greeting leaked into gameplay");
        intro.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,400,0),true);
        expect(speech.musicCues.back() == MusicCue::Stomped && intro.board()->shotInFlight(),"First accepted shot did not start game music");
        for (unsigned tick = 0; tick < 100; ++tick) { intro.update(); }
        intro.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,400,0),true);
        expect(std::count(speech.musicCues.begin(),speech.musicCues.end(),MusicCue::Stomped) == 1,"Later shot restarted the music");
    }
    {
        TestDirectory directory(parent);
        const auto save = directory.path/"sidebar.dsv";
        TitlePreview app(renderer.get(),7,resources,"properties/default.xml",{}, {}, {}, {},save);
        for (unsigned i = 0; i < 16 && !app.ready(); ++i) { app.update(); }
        const auto click = [&](int x, int y) {
            app.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,x,y),true);
            app.handleEvent(pointer(SDL_MOUSEBUTTONUP,x,y),true); app.update();
        };
        click(320,450);
        for (unsigned i = 0; i < 51; ++i) { app.update(); }
        expect(app.sidebarAnnouncer().body() == -1 && app.sidebarAnnouncer().blinkClock() >= 249,
            "Hidden menu sidebar did not advance its MT clock");
        const auto* identity = &app.sidebarAnnouncer();
        for (const auto point : {SDL_Point{480,430},SDL_Point{400,220},SDL_Point{480,430},SDL_Point{480,430}}) { click(point.x,point.y); }
        expect(app.showingBoard() && &app.board()->announcer() == &app.sidebarAnnouncer(),"Game did not share the app sidebar actor");
        for (unsigned i = 0; i < 200; ++i) { app.update(); }
        for (unsigned i = 0; i < 500 && app.sidebarAnnouncer().blinkClock() != 30; ++i) { app.update(); }
        expect(app.sidebarAnnouncer().body() == 2 && app.sidebarAnnouncer().blinkClock() == 30,"Blink fixture did not reach its visible boundary");
        app.draw(); std::vector<std::uint32_t> before(640*480), after(640*480);
        expect(SDL_RenderReadPixels(renderer.get(),nullptr,SDL_PIXELFORMAT_ARGB8888,before.data(),640*4) == 0,SDL_GetError());
        app.update(); app.draw();
        expect(app.sidebarAnnouncer().blinkClock() == 29 && app.sidebarAnnouncer().blinking(),"App advanced the sidebar twice or missed the first blink");
        expect(SDL_RenderReadPixels(renderer.get(),nullptr,SDL_PIXELFORMAT_ARGB8888,after.data(),640*4) == 0,SDL_GetError());
        unsigned changed = 0;
        for (int y = 313; y < 386; ++y) { for (int x = 40; x < 113; ++x) {
            if (before[y*640+x] != after[y*640+x]) { ++changed; expect(x >= 69 && x < 84 && y >= 342 && y < 349,"Blink changed pixels outside its 15x7 mask"); }
        } }
        expect(changed > 0,"Blink mask did not change the portrait");
        expect(SDL_SaveBMP(surface.get(),(parent/"inchy-sidebar-blinking.bmp").u8string().c_str()) == 0,SDL_GetError());
        app.handleEvent(key(SDLK_p),true); const int frozen = app.sidebarAnnouncer().blinkClock();
        for (unsigned i = 0; i < 20; ++i) { app.update(); }
        expect(app.sidebarAnnouncer().blinkClock() == frozen,"Manual pause advanced the app sidebar");
        app.handleEvent(key(SDLK_p),true);
        app.handleEvent(key(SDLK_F5),true); app.update();
        expect(app.saveNotice(),"F5 omitted its saved-game confirmation"); app.handleEvent(key(SDLK_RETURN),true); app.update();
        const auto saved = readStomped(save);
        auto resumed = restoreStomped(renderer.get(),7,resources,saved);
        for (unsigned invalid = 0; invalid < 2; ++invalid) {
            auto bad = saved;
            if (invalid) { bad.state[bad.state.size()-17] = 2; }
            else { bad.state[bad.state.size()-25] = 255; bad.state[bad.state.size()-24] = 127; }
            bool rejected = false;
            try { restoreStomped(renderer.get(),7,resources,bad); } catch (const std::exception&) { rejected = true; }
            expect(rejected,"Malformed app sidebar blink state was accepted");
        }
        click(400,270); click(480,430); click(480,430);
        expect(app.showingBoard(),"Sidebar fixture did not Continue after F5");
        for (unsigned i = 0; i < 120; ++i) {
            app.update(); resumed->update();
            expect(captureStomped(*app.board(),resources,app.stompedResource(),app.difficulty()).state ==
                captureStomped(*resumed,resources,saved.resource,saved.difficulty).state,"App sidebar/MT diverged from standalone DSV continuation");
        }
        identity = &app.sidebarAnnouncer();
        click(70,170); expect(app.newGameConfirmation(),"Sidebar fixture did not open New Game");
        const auto yes = app.newGameConfirmation()->yesBounds(); click(yes.x+20,yes.y+16);
        expect(!app.showingBoard() && &app.sidebarAnnouncer() == identity,"Returning to the menu destroyed the sidebar actor");
        for (unsigned i = 0; i < 7; ++i) { app.update(); }
        expect(app.sidebarAnnouncer().body() == -1,"Menu did not complete the sidebar hide animation");
        const int menuClock = app.sidebarAnnouncer().blinkClock(); app.update();
        expect(app.sidebarAnnouncer().blinkClock() == menuClock-1 || menuClock == -50,"Hidden menu stopped the global blink clock");
    }
    // Optional, user-provided SAV fixtures never become part of the repository.
    for (const auto* name : {"SLOT2.SAV","SLOT4.SAV"}) {
        if (!std::filesystem::exists(data/name)) { continue; }
        const auto bytes = resources.readBinary(name,32*1024*1024);
        const auto native = NativeStompedSave::parse(bytes);
        testNativeExport(renderer.get(),resources,native,parent);
        TestDirectory importedDirectory(parent);
        const auto importedFile = importedDirectory.path/"imported.dsv";
        TitlePreview imported(renderer.get(),7,resources,"properties/default.xml",{}, {}, {}, {},importedFile);
        RecordedAudio transitions; imported.setAudio(&transitions);
        imported.loadNativeSave(name);
        expect(transitions.musicCues == std::vector<MusicCue>({MusicCue::Intro,MusicCue::Stomped}),"Native import did not select scene music");
        const auto* b = imported.board();
        const auto importedResource = imported.stompedResource();
        const auto importedDifficulty = imported.difficulty();
        expect(imported.ready() && imported.showingBoard() && b && !b->enteringRound() && !b->pressure().lost(),
            "Native save did not enter a ready, active board");
        expect(b->grid().cells == native.grid.cells && b->grid().attachments.size() == native.grid.attachments.size() &&
            b->grid().originY == native.grid.originY && b->grid().lastRow == native.grid.lastRow &&
            b->grid().serializedTail == native.grid.serializedTail,"Import rebuilt the source grid instead of restoring the saved one");
        expect(b->roundIndex() == native.roundIndex && b->score() == unsigned(native.game.integer(568)) &&
            b->gameTime() == unsigned(native.game.integer(460)) && b->bestCombo() == native.game.integer(464) &&
            b->loadedType() == native.loaded->type && b->loadedBonus() == native.loaded->bonus &&
            b->feeder().held()->egg.type == native.held->type && b->pressure().remaining() == native.game.integer(920),
            "Native score, timer, charge or pressure was reset");
        expect((name[4] == '2' && b->roundIndex() == 11 && b->score() == 4130 && imported.difficulty() == 2 && b->roundNumber() == 3) ||
            (name[4] == '4' && b->roundIndex() == 1 && b->score() == 620 && imported.difficulty() == 1 && b->roundNumber() == 2),
            "Native fixtures disagree with independently inspected metadata");
        const auto snapshot = captureStomped(*b,resources,imported.stompedResource(),imported.difficulty());
        auto resumed = restoreStomped(renderer.get(),7,resources,snapshot);
        expect(captureStomped(*resumed,resources,imported.stompedResource(),imported.difficulty()).state == snapshot.state,
            "Imported state failed the portable snapshot round-trip");
        imported.draw();
        expect(SDL_SaveBMP(surface.get(),(parent/(std::string("imported-")+name+".bmp")).u8string().c_str()) == 0,SDL_GetError());
        SDL_Event saveEvent{}; saveEvent.type = SDL_KEYDOWN; saveEvent.key.windowID = 7; saveEvent.key.keysym.sym = SDLK_F5;
        imported.handleEvent(saveEvent,true); imported.update(); imported.draw();
        expect(imported.saveNotice() && imported.showingBoard(),"F5 import did not wait for acknowledgement");
        imported.handleEvent(key(SDLK_RETURN),true); imported.update();
        expect(transitions.musicCues.back() == MusicCue::Intro,"F5 return to menu retained game music");
        expect(!imported.showingBoard() && imported.menuPage() == IntroPage::Main && readStomped(importedFile).state == snapshot.state,
            "F5 after import did not save exactly or return to a drawable menu");
        for (unsigned tick = 0; tick < 180; ++tick) { imported.update(); }
        expect(imported.introPose().body == 0 && imported.introPose().mouth == -1 &&
            std::count(transitions.sounds.begin(),transitions.sounds.end(),"xwelcometodynomite") == 0,
            "Return from a saved party repeated the first-entry greeting");
        for (const auto point : {SDL_Point{400,270},SDL_Point{480,430},SDL_Point{480,430}}) {
            imported.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,point.x,point.y),true);
            imported.handleEvent(pointer(SDL_MOUSEBUTTONUP,point.x,point.y),true); imported.update();
        }
        expect(imported.showingBoard() && imported.difficulty() == importedDifficulty && imported.stompedResource() == importedResource &&
            captureStomped(*imported.board(),resources,importedResource,importedDifficulty).state == snapshot.state,
            "Continue after native import lost the resource, difficulty or simulation");
        auto running = restoreStomped(renderer.get(),7,resources,readStomped(importedFile));
        RecordedAudio effects; running->setAudio(&effects);
        for (unsigned tick = 0; tick < 200; ++tick) {
            if (tick == 0 || tick == 70) {
                const auto shot = pointer(SDL_MOUSEBUTTONDOWN,400,0);
                running->handleEvent(shot,true); resumed->handleEvent(shot,true);
            }
            running->update(); resumed->update();
            if (tick%25 == 0) {
                expect(captureStomped(*running,resources,importedResource,importedDifficulty).state ==
                    captureStomped(*resumed,resources,importedResource,importedDifficulty).state,
                    "Imported game diverged after file reload and firing");
            }
        }
        expect(std::count(effects.sounds.begin(),effects.sounds.end(),"rubbershot") == 2,
            "Restored board did not emit exactly one sound per accepted shot");
        for (unsigned kind = 0; kind < 4; ++kind) {
            auto damaged = bytes;
            if (kind == 0) { damaged.resize(14442); }
            else if (kind == 1) { damaged.pop_back(); }
            else if (kind == 2) { damaged[0] = 'X'; }
            else { damaged[14444] = 2; } // Invalid original boolean.
            bool failed = false;
            try { NativeStompedSave::parse(damaged); } catch (const std::exception&) { failed = true; }
            expect(failed,"Malformed native save was accepted");
        }
        auto unsupported = native; unsupported.flights.push_back({});
        bool failed = false;
        try { auto rejected = importNativeStomped(renderer.get(),7,resources,unsupported); } catch (const std::exception&) { failed = true; }
        expect(failed,"A malformed native flight was silently dropped");
        testFieldShake(renderer.get(),resources,native,parent);
        testNativeActive(renderer.get(),resources,native,parent);
        testNativeScene(renderer.get(),resources,native,parent);
        testNativeTransitions(renderer.get(),resources,native,parent);
        testNativeChargeFlashAndLoss(renderer.get(),resources,native,parent);
        testNativeTerminalExport(renderer.get(),resources,native,parent);
        testNativeLateFlights(renderer.get(),resources,native,parent);
        testNativeImpulseAndAlert(renderer.get(),resources,native,parent);
        std::cout << name << ": native grid/score/queue import, portable reload and firing passed\n";
    }
    testSaveSlots(renderer.get(),surface.get(),resources,parent);
    // Continue lists all native headers, including unknown or unreadable modes.
    TitlePreview saveBrowser(renderer.get(),7,resources,"properties/default.xml");
    for (unsigned i = 0; i < 16 && !saveBrowser.ready(); ++i) { saveBrowser.update(); }
    const auto browserClick = [&](int x, int y) {
        saveBrowser.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,x,y),true);
        saveBrowser.handleEvent(pointer(SDL_MOUSEBUTTONUP,x,y),true); saveBrowser.update();
    };
    browserClick(320,450); browserClick(400,270);
    saveBrowser.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,480,430),true);
    saveBrowser.handleEvent(pointer(SDL_MOUSEBUTTONUP,480,430),true);
    saveBrowser.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,380,175),true); // Stale input before Update.
    saveBrowser.handleEvent(pointer(SDL_MOUSEBUTTONUP,380,175),true); saveBrowser.update();
    expect(saveBrowser.menuPage() == IntroPage::SavedGames && saveBrowser.selectedSave() == -1 && !saveBrowser.showingBoard(),
        "Entering Continue accepts old-page input or auto-loads a native save");
    browserClick(480,430);
    expect(!saveBrowser.showingBoard() && saveBrowser.selectedSave() == -1,"Let's Play accepted no slot");
    const auto catalog = SaveGameCatalog::load(resources,{});
    expect(saveBrowser.saves().entries.size() == catalog.entries.size(),"Menu lost native save headers");
    saveBrowser.draw();
    expect(SDL_SaveBMP(surface.get(),(parent/"saved-games-preview.bmp").u8string().c_str()) == 0,SDL_GetError());
    std::vector<std::uint32_t> savePixels(640*480);
    expect(SDL_RenderReadPixels(renderer.get(),nullptr,SDL_PIXELFORMAT_ARGB8888,savePixels.data(),640*4) == 0,SDL_GetError());
    for (std::size_t i = 0; i < catalog.entries.size(); ++i) {
        const auto& entry = catalog.entries[i];
        const int x = 350+int(i%3)*90, y = 145+int(i/3)*90;
        if (entry.thumbnail) {
            for (int py = 0; py < 60; ++py) { for (int px = 0; px < 60; ++px) {
                expect(savePixels[std::size_t((y+py)*640+x+px)] == (entry.thumbnail->pixels[std::size_t(py*60+px)]|0xff000000u),
                    "Native thumbnail is misplaced or treated as an alpha image");
            } }
        }
        if (entry.mode != "Stomped Puzzle" && entry.mode != "Time Trial" && entry.mode != "Endless Puzzle" && entry.mode != "Fossil Puzzle") {
            browserClick(x+30,y+30); browserClick(480,430);
            expect(!saveBrowser.showingBoard() && !saveBrowser.showingTimeTrial() && !saveBrowser.showingEndless() && !saveBrowser.showingFossil() && saveBrowser.selectedSave() == int(i) && saveBrowser.menuPage() == IntroPage::SavedGames,
                "Unsupported mode changed selection, loaded a fallback or left the picker");
        }
    }
    browserClick(370,430);
    expect(saveBrowser.menuPage() == IntroPage::Main && saveBrowser.menuSelection() == 1,"Back from saves lost the Main selection");
    browserClick(480,430);
    expect(saveBrowser.menuPage() == IntroPage::SavedGames && saveBrowser.selectedSave() == -1,"Reopening saves retained a stale native selection");
    for (const auto* name : {"slot2.sav","slot4.sav"}) {
        const auto found = std::find_if(catalog.entries.begin(),catalog.entries.end(),[&](const auto& entry) { return entry.resource == name; });
        if (found == catalog.entries.end()) { continue; }
        const auto i = std::size_t(found-catalog.entries.begin());
        const int x = 380+int(i%3)*90, y = 175+int(i/3)*90;
        browserClick(x,y);
        expect(saveBrowser.selectedSave() == int(i) && !saveBrowser.showingBoard(),"First thumbnail click did not select the slot");
        saveBrowser.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,480,430),true);
        saveBrowser.handleEvent(SDL_Event{},false);
        saveBrowser.handleEvent(pointer(SDL_MOUSEBUTTONUP,480,430),true); saveBrowser.update();
        expect(!saveBrowser.showingBoard(),"Focus recovery replayed a cancelled save load");
        saveBrowser.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,x,y),true);
        expect(!saveBrowser.showingBoard(),"Active thumbnail loaded inside input dispatch");
        saveBrowser.handleEvent(pointer(SDL_MOUSEBUTTONUP,x,y),true); saveBrowser.update();
        const auto native = NativeStompedSave::parse(resources.readBinary(name,32*1024*1024));
        expect(saveBrowser.showingBoard() && saveBrowser.board()->grid().cells == native.grid.cells &&
            saveBrowser.board()->score() == unsigned(native.game.integer(568)) && saveBrowser.difficulty() == native.game.integer(120),
            "Selected native slot loaded the wrong file, grid, score or difficulty");
        // Return with New Game; a slot selection is never confused with the previous board.
        browserClick(75,170);
        const auto yes = saveBrowser.newGameConfirmation()->yesBounds(); browserClick(yes.x+yes.w/2,yes.y+yes.h/2);
        browserClick(400,270); browserClick(480,430);
        expect(saveBrowser.menuPage() == IntroPage::SavedGames && !saveBrowser.showingBoard(),"New Game did not return to native slot selection");
    }
    unsigned settingsApplyCalls = 0;
    bool rejectSettings = false;
    std::vector<std::string> creditsUrls;
    TestDirectory snapshotDirectory(parent);
    const auto snapshotFile = snapshotDirectory.path/"stomped.dsv";
    TitlePreview title(renderer.get(), 7, resources, "properties/default.xml",{},[&](const GameSettings&) {
        ++settingsApplyCalls; return !rejectSettings;
    },[&](const std::string& url) { creditsUrls.push_back(url); return true; },{},snapshotFile);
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
    const auto toggleDangerShake = [&] {
        const auto bounds = title.options()->bounds();
        click(bounds.x+195,bounds.y+250);
        expect(title.options()->showingExtendedOptions(),"Extended Options did not open from the parent dialog");
        click(bounds.x+58,bounds.y+110);
        title.handleEvent(key(SDLK_ESCAPE),true); title.update();
        expect(title.showingOptions() && !title.options()->showingExtendedOptions(),"Extended Options did not return to its paused parent");
    };
    click(90,260);
    expect(title.showingOptions() && title.options() && title.options()->bounds().x == 205 &&
        title.options()->bounds().y == 50 && title.options()->bounds().h == 339,"Sidebar did not open the native Options geometry");
    expect(!title.options()->settings().dangerLineShake,"Options enabled danger shake by default");
    toggleDangerShake();
    expect(title.options()->settings().dangerLineShake && !title.settings().dangerLineShake,"Danger shake checkbox changed the applied settings before DONE");
    click(480,430);
    expect(title.menuPage() == IntroPage::Main && title.showingOptions(),"Modal Options passed a click through to Next");
    title.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,508,134),true);
    title.handleEvent(pointer(SDL_MOUSEMOTION,600,134),true);
    title.handleEvent(pointer(SDL_MOUSEBUTTONUP,600,134),true);
    expect(title.options()->settings().musicVolume == 1,"Options thumb capture failed outside the slider");
    click(451,134); click(404,166);
    expect(title.options()->settings().musicVolume == 0.5 && title.options()->settings().soundVolume == 0.25,
        "Volume track click or release notification differs");
    title.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,263,198),true);
    expect(title.options()->settings().fullscreen,"Fullscreen checkbox did not toggle on press");
    title.handleEvent(pointer(SDL_MOUSEBUTTONUP,10,10),true);
    click(391,198);
    title.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,448,134),true);
    title.handleEvent(SDL_Event{},false);
    title.handleEvent(pointer(SDL_MOUSEMOTION,540,134),true);
    title.handleEvent(pointer(SDL_MOUSEBUTTONUP,540,134),true);
    expect(title.options()->settings().musicVolume == 0.5,"Focus loss did not cancel slider capture");
    capture("options-preview.bmp");
    const auto dialogPixels = resources.load("images/dialog");
    std::vector<std::uint32_t> optionsPixels(640*480);
    expect(SDL_RenderReadPixels(renderer.get(),nullptr,SDL_PIXELFORMAT_ARGB8888,
        optionsPixels.data(),640*sizeof(std::uint32_t)) == 0,SDL_GetError());
    unsigned skinPixels = 0;
    for (unsigned corner = 0; corner < 4; ++corner) {
        for (int y = 0; y < 30; ++y) {
            for (int x = (corner&1 ? 16 : 0); x < 30; ++x) {
                const int sourceX = (corner&1 ? 96 : 0)+x, sourceY = (corner&2 ? 96 : 0)+y;
                const auto pixel = dialogPixels.pixels[std::size_t(sourceY*144+sourceX)];
                if ((pixel>>24) != 255) { continue; }
                const int targetX = 205+(corner&1 ? 332 : 0)+x, targetY = 50+(corner&2 ? 291 : 0)+y;
                expect(optionsPixels[std::size_t(targetY*640+targetX)] == pixel,"Dialog tiling changed an opaque native corner pixel");
                ++skinPixels;
            }
        }
    }
    expect(skinPixels > 0,"No opaque Options skin pixels checked");
    rejectSettings = true;
    click(400,335);
    expect(title.showingOptions() && settingsApplyCalls == 1 && title.settings().musicVolume == 0.85 &&
        !title.settings().fullscreen && !title.settings().dangerLineShake,"Failed application closed Options or replaced the applied state");
    capture("options-apply-error.bmp");
    rejectSettings = false;
    title.handleEvent(key(SDLK_RETURN),true); title.update();
    expect(!title.showingOptions() && settingsApplyCalls == 2 && title.settings().musicVolume == 0.5 &&
        title.settings().soundVolume == 0.25 && title.settings().fullscreen && title.settings().customCursors && title.settings().dangerLineShake,
        "DONE did not apply settings after the event batch");
    title.handleEvent(SDL_Event{},false); title.draw();
    std::vector<std::uint32_t> cursorBase(640*480), cursorExpected(640*480);
    expect(SDL_RenderReadPixels(renderer.get(),nullptr,SDL_PIXELFORMAT_ARGB8888,
        cursorBase.data(),640*sizeof(std::uint32_t)) == 0,SDL_GetError());
    title.handleEvent(pointer(SDL_MOUSEMOTION,610,100),true);
    capture("options-custom-cursor.bmp");
    expect(SDL_RenderReadPixels(renderer.get(),nullptr,SDL_PIXELFORMAT_ARGB8888,
        optionsPixels.data(),640*sizeof(std::uint32_t)) == 0,SDL_GetError());
    const auto cursorPixels = resources.load("images/cursor1");
    {
        auto cursorCanvas = cursorBase;
        std::unique_ptr<SDL_Surface,decltype(&SDL_FreeSurface)> cursorSurface(
            SDL_CreateRGBSurfaceWithFormatFrom(cursorCanvas.data(),640,480,32,640*4,SDL_PIXELFORMAT_ARGB8888),SDL_FreeSurface);
        expect(bool(cursorSurface),SDL_GetError());
        std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)> cursorRenderer(
            SDL_CreateSoftwareRenderer(cursorSurface.get()),SDL_DestroyRenderer);
        expect(bool(cursorRenderer),SDL_GetError());
        UiImage cursor(cursorRenderer.get(),cursorPixels);
        SdlUiGraphics cursorGraphics(cursorRenderer.get());
        cursor.draw(cursorGraphics,610-cursorPixels.width/2,100-cursorPixels.height/2);
        expect(SDL_RenderReadPixels(cursorRenderer.get(),nullptr,SDL_PIXELFORMAT_ARGB8888,
            cursorExpected.data(),640*sizeof(std::uint32_t)) == 0,SDL_GetError());
    }
    unsigned cursorChanged = 0;
    for (int y = 0; y < cursorPixels.height; ++y) {
        for (int x = 0; x < cursorPixels.width; ++x) {
            const int px = 610-cursorPixels.width/2+x, py = 100-cursorPixels.height/2+y;
            if (px < 0 || px >= 640 || py < 0 || py >= 480) { continue; }
            const auto offset = std::size_t(py*640+px);
            expect(optionsPixels[offset] == cursorExpected[offset],"Custom cursor mask or central hotspot differs");
            // Cursor1 has no fully opaque pixels: verify the actual blended image.
            if (cursorExpected[offset] != cursorBase[offset]) { ++cursorChanged; }
        }
    }
    expect(cursorChanged > 0,"Custom cursor reference drew no visible pixels");
    click(90,260);
    expect(title.options()->settings().customCursors && title.options()->settings().fullscreen && title.options()->settings().dangerLineShake &&
        title.options()->settings().soundVolume == 0.25,"Reopened Options lost its settings");
    click(263,198); click(391,198);
    toggleDangerShake();
    title.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,400,90),true);
    title.handleEvent(pointer(SDL_MOUSEMOTION,410,100),true);
    title.handleEvent(pointer(SDL_MOUSEBUTTONUP,410,100),true);
    expect(title.options()->bounds().x == 215 && title.options()->bounds().y == 60,"Dialog drag did not move its controls");
    capture("options-dragged.bmp");
    title.handleEvent(key(SDLK_ESCAPE),true); title.update();
    expect(!title.showingOptions() && !title.settings().customCursors && !title.settings().fullscreen && !title.settings().dangerLineShake && settingsApplyCalls == 3,
        "Escape did not finish Options or restore system-cursor settings");
    click(90,260); rejectSettings = true;
    click(400,335);
    expect(title.showingOptions() && settingsApplyCalls == 4,"Application failure was not retained for retry");
    title.handleEvent(key(SDLK_ESCAPE),true); title.update(); rejectSettings = false;
    expect(!title.showingOptions() && settingsApplyCalls == 4 && !title.paused(),
        "Escape after an application error did not discard the draft and release the modal pause");

    click(90,260);
    // Keep an unapplied draft and a moved Options window beneath Credits.
    click(498,134);
    title.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,225,95),true);
    title.handleEvent(pointer(SDL_MOUSEMOTION,235,105),true);
    title.handleEvent(pointer(SDL_MOUSEBUTTONUP,235,105),true);
    const auto creditsParent = title.options()->bounds();
    const auto creditsDraft = title.options()->settings().musicVolume;
    expect(creditsDraft == 0.75 && title.settings().musicVolume == 0.5,"Credits fixture needs an unapplied volume change");
    title.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,400,245),true);
    expect(!title.showingHighScores(),"High Scores opened on press");
    title.handleEvent(pointer(SDL_MOUSEBUTTONUP,400,245),true);
    expect(title.showingHighScores() && !title.highScores(),"High Scores was not deferred until Update");
    title.handleEvent(key(SDLK_ESCAPE),true); title.update();
    expect(title.highScores() && title.paused() && title.showingOptions() && settingsApplyCalls == 4,
        "Pending High Scores passed Escape to Options or applied its draft");
    const auto hsBounds = title.highScores()->bounds();
    expect(hsBounds.x == 181 && hsBounds.y == 50 && hsBounds.w == 428 && hsBounds.h == 400,
        "High Scores geometry differs from the native dialog");
    capture("high-scores-menu.bmp");
    // The file loader has its own byte-format tests; check that the dialog retains all four table kinds.
    expect(title.highScores()->scores().tables[0].mode == HighScoreMode::Stomped &&
        title.highScores()->scores().tables[3].mode == HighScoreMode::TimeTrial,"High Scores lost a mode table");
    title.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,395,396),true);
    title.handleEvent(SDL_Event{},false);
    title.handleEvent(pointer(SDL_MOUSEBUTTONUP,395,396),true); title.update();
    expect(title.showingHighScores(),"Focus recovery replayed High Scores DONE");
    title.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,201,90),true);
    title.handleEvent(pointer(SDL_MOUSEMOTION,211,100),true);
    title.handleEvent(pointer(SDL_MOUSEBUTTONUP,211,100),true);
    expect(title.highScores()->bounds().x == 191 && title.highScores()->bounds().y == 60,"High Scores drag failed");
    title.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,395,406),true); title.update();
    expect(title.showingHighScores(),"High Scores DONE closed on press");
    title.handleEvent(pointer(SDL_MOUSEBUTTONUP,395,406),true); title.update();
    expect(!title.showingHighScores() && title.showingOptions() && title.paused() && settingsApplyCalls == 4 &&
        title.options()->bounds().x == creditsParent.x && title.options()->bounds().y == creditsParent.y &&
        title.options()->settings().musicVolume == creditsDraft,"High Scores lost parent position/draft or modal pause");
    click(400,245);
    title.handleEvent(key(SDLK_ESCAPE),true); title.update();
    expect(!title.showingHighScores() && title.showingOptions(),"High Scores Escape dismissed Options");
    title.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,400,278),true);
    expect(!title.showingCredits(),"Credits opened on press");
    title.handleEvent(pointer(SDL_MOUSEBUTTONUP,400,278),true);
    expect(title.showingCredits() && !title.credits(),"Credits was not deferred until Update");
    title.handleEvent(key(SDLK_ESCAPE),true);
    title.update();
    expect(title.credits() && title.paused() && title.showingOptions() && settingsApplyCalls == 4,
        "Pending Credits passed Escape to Options or applied its draft");
    const auto creditsBounds = title.credits()->bounds();
    expect(creditsBounds.x == 220 && creditsBounds.y == 60 && creditsBounds.w == 350 && creditsBounds.h == 350,
        "Credits geometry differs from the native dialog");
    capture("credits-menu.bmp");
    expect(creditsUrls.empty(),"Credits opened a link without user input");
    // Native link hit rectangles are wider than their labels.
    title.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,390,155),true);
    title.handleEvent(SDL_Event{},false);
    title.handleEvent(pointer(SDL_MOUSEBUTTONUP,390,155),true); title.update();
    expect(creditsUrls.empty(),"Focus recovery replayed a Credits link");
    title.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,390,155),true);
    title.handleEvent(pointer(SDL_MOUSEBUTTONUP,10,10),true); title.update();
    expect(creditsUrls.empty(),"Release outside activated a Credits link");
    title.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,390,155),true);
    title.handleEvent(pointer(SDL_MOUSEBUTTONUP,390,155),true);
    expect(creditsUrls.empty(),"Credits opened a URL inside its widget callback");
    title.update();
    expect(creditsUrls == std::vector<std::string>{"http://www.raptisoft.com"} && title.showingCredits(),
        "Raptisoft link differs from the native URL or dismissed Credits");
    click(390,235);
    expect(creditsUrls == std::vector<std::string>{"http://www.raptisoft.com","https://soundcloud.com/skaven252"},
        "Skaven link differs from the native URL");
    title.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,240,105),true);
    title.handleEvent(pointer(SDL_MOUSEMOTION,250,115),true);
    title.handleEvent(pointer(SDL_MOUSEBUTTONUP,250,115),true);
    expect(title.credits()->bounds().x == 230 && title.credits()->bounds().y == 70,"Credits drag did not move the dialog");
    click(400,165);
    expect(creditsUrls.size() == 3 && creditsUrls.back() == "http://www.raptisoft.com","Credits drag left stale link hit rectangles");
    capture("credits-dragged.bmp");
    click(400,365);
    expect(!title.showingCredits() && title.showingOptions() && title.paused() &&
        title.options()->bounds().x == creditsParent.x && title.options()->bounds().y == creditsParent.y &&
        title.options()->settings().musicVolume == creditsDraft && settingsApplyCalls == 4,
        "DONE lost the parent Options position/draft, applied settings, or removed modal pause");
    click(400,278);
    title.handleEvent(key(SDLK_ESCAPE),true); title.update();
    expect(!title.showingCredits() && title.showingOptions(),"Escape did not return from Credits to Options");
    title.handleEvent(key(SDLK_ESCAPE),true); title.update();
    expect(!title.showingOptions() && !title.paused() && settingsApplyCalls == 5,"Nested Credits left the menu paused");

    title.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,75,430),true);
    expect(!title.showingExitConfirmation(),"Exit dialog opened on press instead of release");
    title.handleEvent(pointer(SDL_MOUSEBUTTONUP,75,430),true);
    expect(title.showingExitConfirmation() && !title.exitConfirmation() && !title.quitRequested(),
        "Exit dialog was created inside a widget callback or exited without confirmation");
    title.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,480,430),true);
    title.handleEvent(pointer(SDL_MOUSEBUTTONUP,480,430),true);
    title.update();
    expect(title.exitConfirmation() && title.menuPage() == IntroPage::Main && title.paused(),
        "Pending confirmation did not block events from the old menu");
    const auto exitBounds = title.exitConfirmation()->bounds();
    expect(exitBounds.x == 220 && exitBounds.y == 150 && exitBounds.w == 368 && exitBounds.h == 196,
        "Exit dialog geometry or measured two-line height differs from the original");
    const auto yes = title.exitConfirmation()->yesBounds(), no = title.exitConfirmation()->noBounds();
    expect(yes.x == 258 && yes.y == 276 && yes.w == 142 && no.x == 408 && no.y == 276,
        "Exit Yes/No inset, spacing or button height differs");
    capture("exit-confirmation-menu.bmp");
    title.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,yes.x+20,yes.y+16),true);
    title.handleEvent(SDL_Event{},false);
    title.handleEvent(pointer(SDL_MOUSEBUTTONUP,yes.x+20,yes.y+16),true);
    title.update();
    expect(title.showingExitConfirmation() && !title.quitRequested(),"Focus recovery confirmed a cancelled Yes press");
    title.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,yes.x+20,yes.y+16),true);
    title.handleEvent(pointer(SDL_MOUSEBUTTONUP,no.x+20,no.y+16),true);
    title.update();
    expect(title.showingExitConfirmation() && !title.quitRequested(),"Release over No activated the captured Yes button");
    title.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,yes.x+20,yes.y+16),false);
    title.handleEvent(pointer(SDL_MOUSEBUTTONUP,yes.x+20,yes.y+16),false);
    title.update();
    expect(title.showingExitConfirmation() && !title.quitRequested(),"Unfocused confirmation accepted input");
    click(no.x+20,no.y+16);
    expect(!title.showingExitConfirmation() && !title.quitRequested() && !title.paused() && title.menuPage() == IntroPage::Main,
        "No did not close the dialog and preserve the menu");
    click(75,430);
    title.handleEvent(key(SDLK_RETURN),true); title.handleEvent(key(SDLK_p),true); title.update();
    expect(title.showingExitConfirmation() && !title.quitRequested(),"An unrelated key implicitly confirmed exit");
    title.handleEvent(key(SDLK_ESCAPE,7,1),true); title.update();
    expect(title.showingExitConfirmation(),"Repeated Escape cancelled the confirmation");
    title.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,400,175),true);
    title.handleEvent(pointer(SDL_MOUSEMOTION,410,185),true);
    title.handleEvent(pointer(SDL_MOUSEBUTTONUP,410,185),true);
    expect(title.exitConfirmation()->bounds().x == 230 && title.exitConfirmation()->bounds().y == 160 &&
        title.exitConfirmation()->noBounds().x == 418,"Confirmation drag did not move its child controls");
    capture("exit-confirmation-dragged.bmp");
    title.handleEvent(key(SDLK_ESCAPE),true); title.update();
    expect(!title.showingExitConfirmation() && !title.quitRequested(),"Escape did not cancel Exit Game");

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
    expect(title.stompedCount() == 1 && title.stompedResource() == "default.egg",
        "Original DEFAULT.EGG was not discovered");
    click(480, 430);
    expect(title.menuPage() == IntroPage::Difficulty, "Single Stomped set did not skip the list");
    capture("stomped-difficulty-preview.bmp");
    click(370, 430);
    expect(title.menuPage() == IntroPage::Modes, "Single-set Back unexpectedly opens the list");
    click(480, 430);
    click(480, 430);
    expect(title.showingBoard() && title.boardRound() == 18 && title.boardTitle() == "Not so Easy",
        "Let's Play did not load the Hard starting record");
    const auto originalLevels = StompedLevels::load(resources, "default.egg");
    testTankVoices(renderer.get(),resources,originalLevels);
    const auto& originalRound = originalLevels.rounds[18];
    expect(title.board()->enteringRound() && !title.board()->changingCharge() &&
        title.board()->grid().originY == RoundArrival::offscreenY(title.board()->grid()) &&
        title.board()->boardWidth() == originalRound.targetWidth,
        "Let's Play skipped the initial offscreen grid or animated the first width");
    capture("stomped-first-round-start.bmp");
    for (unsigned i = 0; i < 50; ++i) { title.update(); }
    expect(title.board()->enteringRound() && title.board()->grid().originY < originalRound.grid.originY,
        "Initial menu-started field did not descend while announcing the round");
    capture("stomped-first-round-middle.bmp");
    for (unsigned i = 0; i < 1000 && (title.board()->enteringRound() ||
        title.board()->grid().originY < originalRound.grid.originY); ++i) { title.update(); }
    expect(!title.board()->enteringRound() && title.board()->grid().originY >= originalRound.grid.originY &&
        std::equal(title.board()->grid().cells.begin(),title.board()->grid().cells.end(),originalRound.grid.cells.begin(),
            [](auto a, auto b) { return (a&~0x100u) == (b&~0x100u); }),"Menu-started field did not settle with its source cells intact");
    capture("stomped-board-preview.bmp");
    const auto beforeQuickSave = captureStomped(*title.board(),resources,"default.egg",3);
    title.handleEvent(key(SDLK_F5),true);
    expect(title.showingBoard() && title.paused() && !std::filesystem::exists(snapshotFile),"F5 wrote inside an input callback");
    title.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,400,0),true); title.update();
    expect(title.saveNotice() && title.showingBoard() && std::filesystem::exists(snapshotFile),"F5 did not wait for saved-game acknowledgement");
    title.handleEvent(key(SDLK_RETURN),true); title.update();
    expect(!title.showingBoard() && title.menuPage() == IntroPage::Main && std::filesystem::exists(snapshotFile),
        "F5 did not save and return to the main menu");
    auto rawSnapshot = [&] { std::ifstream input(snapshotFile,std::ios::binary); return std::vector<std::uint8_t>(std::istreambuf_iterator<char>(input),{}); }();
    { auto damaged = rawSnapshot; damaged[20] ^= 1; std::ofstream out(snapshotFile,std::ios::binary); out.write(reinterpret_cast<const char*>(damaged.data()),std::streamsize(damaged.size())); }
    click(400,270); click(480,430); click(480,430);
    expect(!title.showingBoard() && title.menuPage() == IntroPage::SavedGames,"Damaged Continue data entered gameplay or discarded the selection page");
    { std::ofstream out(snapshotFile,std::ios::binary); out.write(reinterpret_cast<const char*>(rawSnapshot.data()),std::streamsize(rawSnapshot.size())); }
    click(480,430);
    expect(title.showingBoard() && title.boardRound() == 18 && title.difficulty() == 3 &&
        captureStomped(*title.board(),resources,"default.egg",3).state == beforeQuickSave.state,
        "Continue did not restore the exact saved simulation or accepted stale input after F5");
    const auto* boardBeforeSaveFailure = title.board();
    std::filesystem::create_directory(snapshotFile.u8string()+".tmp");
    title.handleEvent(key(SDLK_F5),true); title.update();
    expect(title.board() == boardBeforeSaveFailure && !title.paused() &&
        captureStomped(*title.board(),resources,"default.egg",3).state == beforeQuickSave.state &&
        readStomped(snapshotFile).state == beforeQuickSave.state,"Failed save replaced the board or the previous file");

    TitlePreview coldContinue(renderer.get(),7,resources,"properties/default.xml",{}, {}, {}, {},snapshotFile);
    for (unsigned i = 0; i < 16 && !coldContinue.ready(); ++i) { coldContinue.update(); }
    const auto coldClick = [&](int x, int y) {
        coldContinue.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,x,y),true);
        coldContinue.handleEvent(pointer(SDL_MOUSEBUTTONUP,x,y),true); coldContinue.update();
    };
    coldClick(320,450); coldClick(400,270); coldClick(480,430); coldClick(480,430);
    expect(coldContinue.showingBoard() && coldContinue.gameMode() == GameMode::Stomped && coldContinue.difficulty() == 3 &&
        coldContinue.stompedResource() == "default.egg" && captureStomped(*coldContinue.board(),resources,"default.egg",3).state == beforeQuickSave.state,
        "A fresh application did not Continue with the saved resource, difficulty and complete state");

    // Continue an active shot through matching, particles, Cleared and the next round.
    StompedBoardPreview uninterrupted(renderer.get(),7,resources,originalLevels,1,24690);
    settleRound(uninterrupted);
    uninterrupted.handleEvent(pointer(SDL_MOUSEMOTION,151,0),true);
    uninterrupted.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,151,0),true);
    const auto flightSnapshot = captureStomped(uninterrupted,resources,"default.egg",1);
    auto resumed = restoreStomped(renderer.get(),7,resources,flightSnapshot);
    expect(resumed->shotInFlight() && captureStomped(*resumed,resources,"default.egg",1).state == flightSnapshot.state,
        "Snapshot did not preserve the in-flight shot, queue and simulation clocks");
    std::vector<std::uint32_t> snapshotPixels(640*480), resumedPixels(640*480);
    for (unsigned tick = 0; tick < 900; ++tick) {
        uninterrupted.update(); resumed->update();
        if (tick%20 == 0) {
            clearFrame(renderer.get()); uninterrupted.draw();
            expect(SDL_RenderReadPixels(renderer.get(),nullptr,SDL_PIXELFORMAT_ARGB8888,snapshotPixels.data(),640*4) == 0,SDL_GetError());
            clearFrame(renderer.get()); resumed->draw();
            expect(SDL_RenderReadPixels(renderer.get(),nullptr,SDL_PIXELFORMAT_ARGB8888,resumedPixels.data(),640*4) == 0,SDL_GetError());
            expect(snapshotPixels == resumedPixels,"Restored drawing diverged from uninterrupted simulation");
            expect(captureStomped(uninterrupted,resources,"default.egg",1).state == captureStomped(*resumed,resources,"default.egg",1).state,
                "Restored RNG, bonus, particle or round state diverged after updates and drawing");
        }
        if (tick == 50 || tick == 500) { resumed = restoreStomped(renderer.get(),7,resources,captureStomped(*resumed,resources,"default.egg",1)); }
    }
    expect(uninterrupted.roundNumber() == 2 && resumed->roundNumber() == 2,"Snapshot evolution did not exercise a round transition");
    uninterrupted.handleEvent(key(SDLK_p),true);
    const auto pausedSnapshot = captureStomped(uninterrupted,resources,"default.egg",1);
    resumed = restoreStomped(renderer.get(),7,resources,pausedSnapshot);
    for (unsigned tick = 0; tick < 30; ++tick) { resumed->update(); }
    expect(resumed->paused() && captureStomped(*resumed,resources,"default.egg",1).state == pausedSnapshot.state,
        "Continue dropped manual pause or advanced the restored simulation");
    for (unsigned invalid = 0; invalid < 3; ++invalid) {
        auto bad = pausedSnapshot;
        if (invalid == 0) { bad.state.pop_back(); }
        else if (invalid == 1) { bad.state.push_back(0); }
        else { bad.resourceStamp ^= 1; }
        bool failed = false;
        try { auto rejected = restoreStomped(renderer.get(),7,resources,bad); }
        catch (const std::exception&) { failed = true; }
        expect(failed,"Malformed or mismatched snapshot entered a board");
    }
    title.draw();
    const auto eggAtlas = resources.load("images/eggsheet");
    std::vector<std::uint32_t> boardPixels(640 * 480);
    expect(SDL_RenderReadPixels(renderer.get(), nullptr, SDL_PIXELFORMAT_ARGB8888,
        boardPixels.data(), 640 * sizeof(std::uint32_t)) == 0, SDL_GetError());
    std::vector<SDL_Rect> dynamiteOverlays;
    const auto& drawnGrid = title.board()->grid();
    for (const auto cell : drawnGrid.attachments) {
        if (const auto* d = title.board()->dynamites().at(cell)) {
            const auto xy = GridDynamites::world(*d,drawnGrid,title.board()->boardWidth());
            const int jitter = drawnGrid.cell(cell.column,cell.row)&0x100u ? 4 : 0;
            dynamiteOverlays.push_back({150+xy.first-24-jitter,xy.second-24-jitter,48+2*jitter,48+2*jitter});
            dynamiteOverlays.push_back({150+int(double(xy.first)+double(d->vx)*29.0)-5-jitter,
                int(double(xy.second)+double(d->vy)*29.0)-5-jitter,11+2*jitter,11+2*jitter});
        }
    }
    unsigned checkedEggs = 0;
    for (int row = 0; row <= int(originalRound.grid.lastRow); ++row) {
        for (int column = 0; column < StompedGrid::columns; ++column) {
            const auto type = originalRound.grid.cell(column,row) & 255;
            if (type < 1 || type > 19 || (title.board()->grid().cell(column,row)&0x100)) { continue; }
            const int x = 150 + 250 - originalRound.targetWidth / 2 + 16 + column * 33 + (row % 2 ? 16 : 0);
            const int y = int(title.board()->grid().originY) + row * 33;
            const SDL_Point center{x,y};
            // Randomly displaced dynamites can cover a neighboring egg center.
            if (std::any_of(dynamiteOverlays.begin(),dynamiteOverlays.end(),[&](const auto& area) {
                return SDL_PointInRect(&center,&area) == SDL_TRUE;
            })) { continue; }
            const auto expected = eggAtlas.pixels[19 * eggAtlas.width + (type - 1) * 35 + 17];
            // The new-game announcement now covers the middle rows.
            if (x > 300 && x < 500 && y > 40 && y < 300 && (y < 95 || y > 180) && (expected >> 24) == 255) {
                const auto actual = boardPixels[std::size_t(y * 640 + x)];
                if (actual != expected) {
                    SDL_SaveBMP(surface.get(),(parent/"egg-center-mismatch.bmp").u8string().c_str());
                    throw std::runtime_error("Egg atlas mismatch at "+std::to_string(column)+","+std::to_string(row)+
                        " type "+std::to_string(type)+" pixel "+std::to_string(x)+","+std::to_string(y)+
                        " expected "+std::to_string(expected)+" actual "+std::to_string(actual));
                }
                ++checkedEggs;
            }
        }
    }
    expect(checkedEggs > 0, "No opaque egg centers checked");
    // Platform routing must leave Escape available to the board. A press
    // captured before pausing must not activate New Game on its later release.
    title.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,60,170),true);
    PlatformState pausePlatform(7,true);
    pausePlatform.handleEvent(key(SDLK_ESCAPE));
    title.handleEvent(key(SDLK_ESCAPE),pausePlatform.focused());
    expect(pausePlatform.running() && title.paused(),"Escape quit the app or failed to pause the menu-started game");
    title.handleEvent(pointer(SDL_MOUSEBUTTONUP,60,170),true);
    const auto pausedGrid = title.board()->grid();
    const auto pausedBody = title.board()->feeder().bodyOffset();
    const auto pausedTankClock = title.board()->tank().idleTicks();
    for (unsigned i = 0; i < 500; ++i) { title.update(); }
    title.handleEvent(pointer(SDL_MOUSEMOTION,639,400),true);
    title.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,400,0),true);
    title.handleEvent(pointer(SDL_MOUSEBUTTONUP,400,0),true);
    title.handleEvent(key(SDLK_ESCAPE,7,1),true);
    title.handleEvent(key(SDLK_SPACE,8),true);
    title.handleEvent(key(SDLK_p),false);
    expect(title.showingBoard() && title.paused() && !title.board()->shotInFlight() &&
        title.board()->grid().cells == pausedGrid.cells && title.board()->grid().originY == pausedGrid.originY &&
        title.board()->feeder().bodyOffset() == pausedBody && title.board()->tank().idleTicks() == pausedTankClock,
        "Paused board advanced, accepted a shot/invalid key or retained a stale button capture");
    capture("stomped-paused.bmp");
    const auto pauseFont = BitmapFont::load(resources,"data/AnnounceFont.txt");
    const auto pauseLayout = pauseFont.layout("Paused");
    expect(SDL_RenderReadPixels(renderer.get(),nullptr,SDL_PIXELFORMAT_ARGB8888,
        boardPixels.data(),640*sizeof(std::uint32_t)) == 0,SDL_GetError());
    unsigned pausePixels = 0;
    for (const auto& glyph : pauseLayout.glyphs) {
        const auto& atlas = pauseFont.layers()[glyph.layer].atlas;
        for (int y = 0; y < glyph.source.h; ++y) {
            for (int x = 0; x < glyph.source.w; ++x) {
                if (atlas.pixels[std::size_t((glyph.source.y+y)*atlas.width+glyph.source.x+x)] != 0xffffffffu) { continue; }
                const int px = 400-pauseLayout.width/2+glyph.destination.x+x;
                const int py = 400+glyph.destination.y+y;
                expect((boardPixels[std::size_t(py*640+px)]&0xffffff) == 0xffff00,"Paused label did not use the original yellow font at top 400");
                ++pausePixels;
            }
        }
    }
    expect(pausePixels > 0,"No opaque Paused glyph pixels checked");
    title.handleEvent(key(SDLK_SPACE),true);
    expect(!title.paused(),"Space did not resume the game");
    title.handleEvent(key(SDLK_p),true);
    expect(title.paused(),"P did not pause the game");
    click(110,297);
    expect(!title.paused(),"Sidebar play button did not resume the game");
    click(110,297);
    expect(title.paused(),"Sidebar pause button did not stop the game");
    click(90,260);
    expect(title.showingOptions() && title.paused(),"Paused game did not open Options");
    expect(!title.board()->dangerLineShake(),"New or continued board enabled danger shake by default");
    toggleDangerShake();
    expect(title.options()->settings().dangerLineShake && !title.board()->dangerLineShake(),"Options draft changed live board shake");
    const auto modalGrid = title.board()->grid();
    const auto modalTank = title.board()->tank().idleTicks();
    for (unsigned i = 0; i < 500; ++i) { title.update(); }
    click(60,170);
    expect(title.showingBoard() && title.showingOptions() && title.board()->grid().cells == modalGrid.cells &&
        title.board()->grid().originY == modalGrid.originY && title.board()->tank().idleTicks() == modalTank,
        "Options advanced the paused game or passed New Game through");
    capture("options-paused-board.bmp");
    click(400,268);
    expect(title.showingCredits() && title.paused(),"Paused board did not open nested Credits");
    for (unsigned i = 0; i < 500; ++i) { title.update(); }
    click(60,170); title.handleEvent(key(SDLK_SPACE),true); title.handleEvent(key(SDLK_p),true);
    expect(title.showingCredits() && title.showingOptions() && title.board()->tank().idleTicks() == modalTank &&
        title.board()->grid().cells == modalGrid.cells && title.board()->grid().originY == modalGrid.originY,
        "Credits advanced the board or passed gameplay input through");
    capture("credits-paused-board.bmp");
    title.handleEvent(key(SDLK_RETURN),true); title.update();
    expect(!title.showingCredits() && title.showingOptions() && title.paused(),"Credits Enter removed parent modal pause");
    click(400,235);
    expect(title.showingHighScores() && title.paused(),"Paused board did not open High Scores");
    for (unsigned i = 0; i < 500; ++i) { title.update(); }
    click(60,170); click(75,430); click(400,0); title.handleEvent(key(SDLK_SPACE),true); title.handleEvent(key(SDLK_p),true);
    expect(title.showingHighScores() && title.showingOptions() && !title.showingExitConfirmation() && !title.showingNewGameConfirmation() &&
        title.board()->tank().idleTicks() == modalTank && title.board()->grid().cells == modalGrid.cells &&
        title.board()->grid().originY == modalGrid.originY && !title.board()->shotInFlight(),
        "High Scores advanced the board or passed gameplay input through");
    capture("high-scores-paused-board.bmp");
    title.handleEvent(key(SDLK_RETURN),true); title.update();
    expect(!title.showingHighScores() && title.showingOptions() && title.paused(),"High Scores Enter removed parent modal pause");


    title.handleEvent(key(SDLK_ESCAPE),true); title.update();
    expect(!title.showingOptions() && title.paused(),"Closing Options removed the player's manual pause");
    expect(title.board()->dangerLineShake(),"Options did not apply danger shake to the current board");
    click(110,297);
    expect(!title.paused(),"Manual pause did not resume after closing Options");
    click(90,260);
    expect(title.paused() && title.showingOptions(),"Options did not pause a running game");
    expect(title.options()->settings().dangerLineShake,"Reopened board Options lost danger shake");
    toggleDangerShake();
    const auto runningTank = title.board()->tank().idleTicks();
    click(400,268);
    for (unsigned i = 0; i < 100; ++i) { title.update(); }
    expect(title.showingCredits() && title.board()->tank().idleTicks() == runningTank,"Running board updated beneath Credits");
    title.handleEvent(key(SDLK_ESCAPE),true); title.update();
    expect(title.showingOptions() && title.paused(),"Closing Credits resumed the board before Options closed");
    click(400,235);
    for (unsigned i = 0; i < 100; ++i) { title.update(); }
    expect(title.showingHighScores() && title.board()->tank().idleTicks() == runningTank,"Running board updated beneath High Scores");
    title.handleEvent(key(SDLK_ESCAPE),true); title.update();
    expect(title.showingOptions() && title.paused(),"Closing High Scores resumed the board before Options closed");
    for (unsigned i = 0; i < 100; ++i) { title.update(); }
    expect(title.board()->tank().idleTicks() == runningTank,"Modal pause did not stop the simulation");
    title.handleEvent(key(SDLK_ESCAPE),true); title.update();
    expect(!title.showingOptions() && !title.paused(),"Closing Options did not resume an originally running game");
    expect(!title.board()->dangerLineShake(),"Options did not disable danger shake on the current board");
    click(110,297);
    click(75,430);
    expect(title.showingExitConfirmation() && title.paused(),"Paused Stomped did not open Exit Game");
    const auto exitGrid = title.board()->grid();
    const auto exitTank = title.board()->tank().idleTicks();
    for (unsigned i = 0; i < 500; ++i) { title.update(); }
    click(90,260); click(60,170);
    title.handleEvent(key(SDLK_SPACE),true); title.handleEvent(key(SDLK_p),true);
    expect(title.showingExitConfirmation() && !title.showingOptions() && title.showingBoard() &&
        title.board()->tank().idleTicks() == exitTank && title.board()->grid().cells == exitGrid.cells &&
        title.board()->grid().originY == exitGrid.originY,"Exit confirmation updated the game or passed input through");
    capture("exit-confirmation-paused-board.bmp");
    const auto pausedNo = title.exitConfirmation()->noBounds();
    click(pausedNo.x+20,pausedNo.y+16);
    expect(!title.showingExitConfirmation() && title.paused() && !title.quitRequested(),
        "Cancelling exit removed the player's manual pause");
    click(110,297); click(75,430);
    for (unsigned i = 0; i < 100; ++i) { title.update(); }
    expect(title.paused() && title.showingExitConfirmation(),"Running game was not paused for exit confirmation");
    title.handleEvent(key(SDLK_ESCAPE),true); title.update();
    expect(!title.paused() && !title.quitRequested(),"Cancelling exit did not resume an originally running game");
    click(110,297);
    const auto* newGameBoard = title.board();
    const auto newGameGrid = title.board()->grid();
    const auto newGameTank = title.board()->tank().idleTicks();
    title.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,60,170),true);
    expect(!title.showingNewGameConfirmation() && title.board() == newGameBoard,"New Game acted on press");
    title.handleEvent(pointer(SDL_MOUSEBUTTONUP,60,170),true);
    expect(title.showingNewGameConfirmation() && !title.newGameConfirmation() && title.board() == newGameBoard,
        "New Game destroyed the board or constructed the dialog inside a widget callback");
    title.handleEvent(key(SDLK_ESCAPE),true); // Must not cancel a not-yet-created dialog or toggle manual pause.
    click(75,430);
    expect(title.newGameConfirmation() && !title.showingExitConfirmation() && title.paused(),
        "Pending New Game leaked input to the board");
    const auto ngBounds = title.newGameConfirmation()->bounds();
    expect(ngBounds.x == 220 && ngBounds.y == 150 && ngBounds.w == 368 && ngBounds.h == 196,
        "New Game did not use the native confirmation geometry");
    for (unsigned i = 0; i < 500; ++i) { title.update(); }
    click(90,260); click(400,0); title.handleEvent(key(SDLK_p),true); title.handleEvent(key(SDLK_SPACE),true);
    title.handleEvent(key(SDLK_RETURN),true); title.update();
    expect(title.showingNewGameConfirmation() && !title.showingOptions() && title.board() == newGameBoard &&
        title.board()->grid().cells == newGameGrid.cells && title.board()->grid().originY == newGameGrid.originY &&
        title.board()->tank().idleTicks() == newGameTank && !title.board()->shotInFlight(),
        "New Game confirmation changed the board, implicitly accepted Enter, or passed gameplay input through");
    capture("new-game-confirmation-paused.bmp");
    auto ngYes = title.newGameConfirmation()->yesBounds();
    title.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,ngYes.x+20,ngYes.y+16),true);
    title.handleEvent(SDL_Event{},false);
    title.handleEvent(pointer(SDL_MOUSEBUTTONUP,ngYes.x+20,ngYes.y+16),true); title.update();
    expect(title.showingNewGameConfirmation() && title.board() == newGameBoard,"Focus recovery confirmed New Game");
    const auto ngNo = title.newGameConfirmation()->noBounds();
    click(ngNo.x+20,ngNo.y+16);
    expect(!title.showingNewGameConfirmation() && title.board() == newGameBoard && title.paused(),
        "NO removed the current game or its manual pause");
    click(110,297);
    expect(!title.paused(),"Cancelling New Game left the manual pause stuck");
    click(400,0);
    expect(title.board()->shotInFlight(),"New Game cancellation fixture did not fire an egg");
    click(60,170);
    const auto flightGrid = title.board()->grid();
    const auto flightCount = title.board()->flyingEggs();
    const auto flightTank = title.board()->tank().idleTicks();
    for (unsigned i = 0; i < 500; ++i) { title.update(); }
    expect(title.board()->flyingEggs() == flightCount && title.board()->grid().cells == flightGrid.cells &&
        title.board()->tank().idleTicks() == flightTank,"New Game did not freeze a shot already in flight");
    capture("new-game-confirmation-flight.bmp");
    title.handleEvent(key(SDLK_ESCAPE),true); title.update();
    expect(!title.showingNewGameConfirmation() && !title.paused() && title.board() == newGameBoard &&
        title.board()->flyingEggs() == flightCount,"Escape lost an in-flight shot or failed to resume the running game");
    for (unsigned i = 0; i < 300 && title.board()->shotInFlight(); ++i) { title.update(); }
    expect(!title.board()->shotInFlight(),"Cancelled New Game left a frozen flight");
    click(60,170);
    ngYes = title.newGameConfirmation()->yesBounds();
    title.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,ngYes.x+20,ngYes.y+16),true); title.update();
    expect(title.showingBoard(),"YES discarded the board before release");
    title.handleEvent(pointer(SDL_MOUSEBUTTONUP,ngYes.x+20,ngYes.y+16),true);
    title.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,480,430),true);
    title.handleEvent(pointer(SDL_MOUSEBUTTONUP,480,430),true);
    expect(title.showingBoard(),"YES discarded the board inside the callback");
    title.update();
    expect(!title.showingBoard() && !title.showingNewGameConfirmation() && !title.paused() && !title.quitRequested() &&
        title.menuPage() == IntroPage::Main && title.menuSelection() == 0,"YES did not return to the initial menu");
    title.update();
    expect(title.menuPage() == IntroPage::Main,"Old-board input advanced the menu after New Game");

    // Isolate a dangerous starting grid; never modify the original installation.
    TestDirectory newGameLossDirectory(parent);
    for (const auto* extension : {".jpg",".png",".gif",".txt",".xml"}) {
        for (const auto& name : resources.namesWithExtension(extension)) {
            const auto path = newGameLossDirectory.path/std::filesystem::u8path(name);
            std::filesystem::create_directories(path.parent_path());
            const auto bytes = resources.readText(name);
            std::ofstream output(path,std::ios::binary);
            output.write(bytes.data(),std::streamsize(bytes.size()));
            expect(bool(output),"Could not copy isolated New Game fixture");
        }
    }
    auto lossBytes = resources.readBinary("default.egg",32*1024*1024);
    const auto& lossSource = originalLevels.rounds.front();
    const auto lossGridOffset = lossSource.fileOffset+1+16+4+lossSource.title.size()+1+512;
    const auto setLossWord = [&](std::size_t offset, std::uint32_t value) {
        for (unsigned i = 0; i < 4; ++i) { lossBytes.at(offset+i) = std::uint8_t(value>>(i*8)); }
    };
    setLossWord(lossGridOffset,0); // originY = 0
    for (std::size_t i = 0; i < 1500; ++i) { setLossWord(lossGridOffset+4+i*4,i == 13 ? 1 : 0); }
    setLossWord(lossGridOffset+6004,0x41500000u); // lastRow = 13
    setLossWord(lossGridOffset+6008+12,0); // Fresh danger clock.
    expect(StompedLevels::parse(lossBytes,"loss-fixture").rounds.front().grid.lastRow == 13,
        "New Game loss fixture has the wrong serialized grid offset");
    {
        std::ofstream output(newGameLossDirectory.path/"default.egg",std::ios::binary);
        output.write(reinterpret_cast<const char*>(lossBytes.data()),std::streamsize(lossBytes.size()));
        expect(bool(output),"Could not write isolated New Game loss fixture");
    }
    // Keep an exact matching EGG beside the modified New Game fixture, and
    // exercise native Game Over through the real TitlePreview countdown path.
    auto importedLoss = NativeStompedSave::parse(resources.readBinary("slot4.sav",32*1024*1024));
    importedLoss.game.words[304] = importedLoss.game.words[305] = 1; importedLoss.game.words[306] = 0;
    importedLoss.game.words[320] = 254; importedLoss.grid.originY = 496; importedLoss.grid.serializedTail[29] = 1;
    importedLoss.grid.cells.fill(0); importedLoss.grid.attachments.clear();
    importedLoss.grid.serializedTail[12] = 70; importedLoss.grid.serializedTail[13] = 1; // 326 dangerous ticks.
    importedLoss.loaded.reset(); importedLoss.held.reset(); importedLoss.thrown.reset();
    {
        std::ofstream output(newGameLossDirectory.path/"imported.egg",std::ios::binary);
        output.write(reinterpret_cast<const char*>(importedLoss.embedded.data()),std::streamsize(importedLoss.embedded.size()));
        expect(bool(output),"Could not copy the native loss EGG");
    }
    for (unsigned remaining : {1u,350u,226u,176u}) {
        importedLoss.game.words[308] = remaining;
        const auto bytes = native_fixture::encode(importedLoss);
        std::ofstream output(newGameLossDirectory.path/("over"+std::to_string(remaining)+".sav"),std::ios::binary);
        output.write(reinterpret_cast<const char*>(bytes.data()),std::streamsize(bytes.size()));
        expect(bool(output),"Could not write the native Game Over fixture");
    }
    {
        // Controlled same-tick scene expiry at the imported Inchy pop boundary.
        auto boundary=importedLoss;boundary.game.words[308]=226;
        boundary.scene={native_fixture::scene(7,220,651)};boundary.scene[0].fields.words[24]=0;
        writeNewNativeStomped(newGameLossDirectory.path/"pop-reward.sav",boundary);
    }
    importedLoss.game.words[306] = 1; importedLoss.game.words[308] = 0;
    importedLoss.flights = {native_fixture::flight(3,0,250,550,0,-1)};
    importedLoss.scene = {native_fixture::scene(9,220,200)};
    for (int offset : {-480,-235,0,1}) {
        importedLoss.game.words[456] = std::uint32_t(offset);
        const auto bytes = native_fixture::encode(importedLoss);
        std::ofstream output(newGameLossDirectory.path/("panel"+std::to_string(offset)+".sav"),std::ios::binary);
        output.write(reinterpret_cast<const char*>(bytes.data()),std::streamsize(bytes.size()));
        expect(bool(output),"Could not write the native results fixture");
    }
    {
        auto cleanup = NativeStompedSave::parse(resources.readBinary("slot4.sav",32*1024*1024));
        cleanup.scene = {native_fixture::scene(7)}; cleanup.scene[0].fields.words[24] = 50;
        writeNewNativeStomped(newGameLossDirectory.path/"live-hatchling.sav",cleanup);
    }
    const ImageLoader newGameLossResources(newGameLossDirectory.path);
    {
        // Original 2.71 faults at 0x4035A4 when New Game destroys a live
        // hatchling after app+6636 was cleared. Port cleanup has no such callback.
        TitlePreview cleanup(renderer.get(),7,newGameLossResources,"properties/default.xml");
        cleanup.loadNativeSave("live-hatchling.sav");
        expect(cleanup.board() && cleanup.board()->debris().hatchlings.size() == 1,"Cleanup fixture lost its live hatchling");
        const auto click = [&](int x, int y) {
            cleanup.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,x,y),true);
            cleanup.handleEvent(pointer(SDL_MOUSEBUTTONUP,x,y),true); cleanup.update();
        };
        click(70,170); expect(cleanup.newGameConfirmation() != nullptr,"Live hatchling blocked New Game confirmation");
        const auto yes = cleanup.newGameConfirmation()->yesBounds(); click(yes.x+20,yes.y+16);
        expect(!cleanup.showingBoard() && cleanup.showingMenu(),"New Game did not safely retire the live hatchling board");
        for (unsigned tick = 0; tick < 3; ++tick) { cleanup.update(); }
        clearFrame(renderer.get()); cleanup.draw();
        std::cout << "Live native hatchling New Game cleanup regression passed\n";
    }
    {
        RecordedAudio speech;
        TitlePreview over(renderer.get(),7,newGameLossResources,"properties/default.xml"); over.setAudio(&speech);
        over.loadNativeSave("pop-reward.sav");speech.sounds.clear();
        expect(over.board()->debris().hatchlings.size()==1,"Pop/reward fixture lost its staged native hatchling");
        over.handleEvent(key(SDLK_ESCAPE),true);over.update();
        expect(speech.sounds.empty()&&over.gameOverPose().body==1,"Pause advanced the pop/reward boundary");
        over.handleEvent(key(SDLK_ESCAPE),true);over.update();
        expect(speech.sounds==std::vector<std::string>{"inchypop","reward"}&&over.gameOverPose().body==0,
            "Stomped Inchy pop did not precede same-tick scene reward");
        over.update();expect(speech.sounds.size()==2,"Pop/reward boundary repeated its sounds");
        speech.sounds.clear();over.loadNativeSave("over226.sav");
        expect(over.gameOverPose().body == 1,"Imported Inchy pop clock was reset");
        over.update();
        expect(over.gameOverPose().body == 0 && std::count(speech.sounds.begin(),speech.sounds.end(),"inchypop") == 1,
            "Imported Game Over did not pop on its saved tick 125");
        over.loadNativeSave("over176.sav");
        expect(over.gameOverPose().mouth == -1,"Imported Game Over started its mouth before tick 175");
        over.update(); expect(over.gameOverPose().mouth == 2,"Imported Game Over mouth did not resume at tick 175");
        over.handleEvent(key(SDLK_ESCAPE),true);
        for (unsigned tick = 0; tick < 40; ++tick) { over.update(); }
        expect(over.gameOverPose().mouth == 2,"Pause advanced the Game Over mouth");
        over.handleEvent(key(SDLK_ESCAPE),true);
        for (unsigned tick = 0; tick < 5; ++tick) { over.update(); }
        expect(over.gameOverPose().mouth == 1,"Game Over mouth did not resume from pause");
        over.draw(); expect(SDL_SaveBMP(surface.get(),(parent/"inchy-game-over-speaking.bmp").u8string().c_str()) == 0,SDL_GetError());
        const auto text = newGameLossResources.load("images/gameover");
        const auto body = newGameLossResources.load("images/inchy-large");
        const int textX = 400-int(text.width)/2, textY = 240-int(text.height)/2;
        std::vector<std::uint32_t> pixels(640*480);
        expect(SDL_RenderReadPixels(renderer.get(),nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),640*4) == 0,SDL_GetError());
        unsigned overlap = 0;
        for (int y = std::max(60,textY); y < std::min(218,textY+int(text.height)); ++y) {
            for (int x = std::max(190,textX); x < std::min(352,textX+int(text.width)); ++x) {
                const auto actorPixel = body.pixels[std::size_t(y-60)*body.width+x-190];
                const auto wordPixel = text.pixels[std::size_t(y-textY)*text.width+x-textX];
                if ((actorPixel>>24) == 255 && (wordPixel>>24) == 255 && (actorPixel&0xffffff) != (wordPixel&0xffffff)) {
                    ++overlap;
                    expect((pixels[y*640+x]&0xffffff) == (wordPixel&0xffffff),"Inchy covers the opaque Game Over lettering");
                }
            }
        }
        expect(overlap > 0,"Game Over fixture did not exercise the Inchy/text overlap");
    }
    for (unsigned remaining : {1u,350u}) {
        TitlePreview over(renderer.get(),7,newGameLossResources,"properties/default.xml");
        over.loadNativeSave("over"+std::to_string(remaining)+".sav");
        expect(over.showingBoard() && !over.endScreen(),"Native Game Over prematurely opened the results");
        for (unsigned tick = 1; tick < remaining; ++tick) { over.update(); }
        expect(!over.endScreen(),"Native Game Over restarted/skipped its saved result countdown");
        over.handleEvent(key(SDLK_ESCAPE),true);
        for (unsigned tick = 0; tick < 30; ++tick) { over.update(); }
        expect(!over.endScreen(),"Pause advanced the imported result countdown");
        over.handleEvent(key(SDLK_ESCAPE),true); over.update(); over.draw();
        expect(over.endScreen(),"Native Game Over lost its saved result deadline");
    }
    for (int offset : {-480,-235,0}) {
        TitlePreview panel(renderer.get(),7,newGameLossResources,"properties/default.xml");
        panel.loadNativeSave("panel"+std::to_string(offset)+".sav");
        expect(panel.endScreen() && panel.endScreen()->offset() == offset && panel.endScreen()->replayBounds().y == offset+370 &&
            panel.endScreen()->stats().score == importedLoss.game.words.at(568) &&
            panel.endScreen()->stats().time == importedLoss.game.words.at(460) && !panel.showingScoreName(),
            "Native result panel lost its position, stats, replay button or repeated name entry");
        const auto* board = panel.board(); const auto* results = panel.endScreen();
        bool rejected = false; try { panel.loadNativeSave("panel1.sav"); } catch (const std::exception&) { rejected = true; }
        expect(rejected && panel.board() == board && panel.endScreen() == results,"Bad native panel replaced the active game");
        const auto x = panel.board()->debris().stars.at(0).x;
        panel.handleEvent(key(SDLK_ESCAPE),true);
        for (unsigned tick = 0; tick < 30; ++tick) { panel.update(); }
        expect(panel.endScreen()->offset() == offset,"Pause advanced the restored result panel");
        panel.handleEvent(key(SDLK_ESCAPE),true); panel.update();
        expect(panel.endScreen()->offset() == int(double(offset)*0.89999998),"Native result panel restarted its slide");
        for (unsigned tick = 0; tick < 80; ++tick) { panel.update(); }
        expect(panel.endScreen()->offset() == 0 && panel.board()->flyingEggs() == 1 &&
            panel.board()->debris().stars.at(0).x == x && panel.board()->gameTime() == importedLoss.game.words.at(460) &&
            !panel.showingScoreName(),"Restored results advanced the board, dropped flights or repeated score entry");
        panel.draw();
        const auto button = panel.endScreen()->replayBounds();
        panel.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,button.x+20,button.y+20),true);
        panel.handleEvent(pointer(SDL_MOUSEBUTTONUP,button.x+20,button.y+20),true);
        expect(panel.endScreen(),"Restored Replay replaced the board inside its callback");
        panel.update();
        expect(!panel.endScreen() && panel.board()->enteringRound() && panel.board()->score() == 0 &&
            panel.stompedResource() == "imported.egg" && panel.difficulty() == 1,"Restored Replay lost its active set or difficulty");
    }
    TitlePreview newGameLoss(renderer.get(),7,newGameLossResources,"properties/default.xml");
    for (unsigned i = 0; i < 16 && !newGameLoss.ready(); ++i) { newGameLoss.update(); }
    const auto lossClick = [&](int x, int y) {
        newGameLoss.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,x,y),true);
        newGameLoss.handleEvent(pointer(SDL_MOUSEBUTTONUP,x,y),true); newGameLoss.update();
    };
    lossClick(320,450); lossClick(480,430); lossClick(400,210); lossClick(480,430); lossClick(480,430);
    expect(newGameLoss.showingBoard() && newGameLoss.board()->enteringRound(),"New Game loss fixture did not enter Stomped");
    lossClick(60,170);
    expect(newGameLoss.newGameConfirmation() && newGameLoss.board()->enteringRound(),"Round entrance bypassed New Game confirmation");
    newGameLoss.handleEvent(key(SDLK_ESCAPE),true); newGameLoss.update();
    for (unsigned i = 0; i < 2000 && newGameLoss.board()->pressure().phase() == StompedPressure::Phase::Playing; ++i) {
        newGameLoss.update();
    }
    expect(newGameLoss.board()->pressure().phase() == StompedPressure::Phase::Crushing,"Loss fixture did not reach crushing");
    lossClick(60,170);
    expect(newGameLoss.newGameConfirmation() && newGameLoss.showingBoard(),"Crushing bypassed confirmation before game+305");
    const float crushedY = newGameLoss.board()->grid().originY;
    for (unsigned i = 0; i < 100; ++i) { newGameLoss.update(); }
    expect(newGameLoss.board()->grid().originY == crushedY,"New Game did not freeze crushing");
    newGameLoss.handleEvent(key(SDLK_ESCAPE),true); newGameLoss.update();
    for (unsigned i = 0; i < 200 && newGameLoss.board()->pressure().phase() != StompedPressure::Phase::GameOver; ++i) {
        newGameLoss.update();
    }
    expect(newGameLoss.board()->pressure().phase() == StompedPressure::Phase::GameOver,"Crushing did not resume after cancellation");
    newGameLoss.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,60,170),true);
    newGameLoss.handleEvent(pointer(SDL_MOUSEBUTTONUP,60,170),true);
    expect(newGameLoss.showingBoard() && !newGameLoss.newGameConfirmation(),"Game Over discarded the board inside the callback");
    newGameLoss.update();
    expect(!newGameLoss.showingBoard() && !newGameLoss.showingNewGameConfirmation() && !newGameLoss.paused() &&
        newGameLoss.menuPage() == IntroPage::Main,"Finished Game Over did not bypass New Game confirmation");

    // Reuse the isolated resource copy to exercise .HS import in the rendered dialog.
    std::vector<std::uint8_t> importedScoreBytes(140,0);
    for (unsigned row = 0; row < 5; ++row) {
        importedScoreBytes[row*28+4] = 'B'; importedScoreBytes[row*28+5] = 'Y'; importedScoreBytes[row*28+6] = 'O';
        const auto value = 123456u-row;
        for (unsigned byte = 0; byte < 4; ++byte) { importedScoreBytes[row*28+24+byte] = std::uint8_t(value>>(byte*8)); }
    }
    {
        std::ofstream output(newGameLossDirectory.path/"STOMPED.HS",std::ios::binary);
        output.write(reinterpret_cast<const char*>(importedScoreBytes.data()),std::streamsize(importedScoreBytes.size()));
        expect(bool(output),"Could not write imported score fixture");
    }
    const ImageLoader importedScoreResources(newGameLossDirectory.path);
    const auto importedScoreProperties = Properties::parse(importedScoreResources.readText("properties/default.xml"));
    HighScoresDialog importedScores(renderer.get(),7,importedScoreResources,importedScoreProperties);
    expect(importedScores.scores().tables[0].entries[0].name == "BYO" &&
        importedScores.scores().tables[0].valueText(0) == "123456","High Scores dialog did not import the provided .HS file");
    importedScores.draw();
    expect(SDL_SaveBMP(surface.get(),(parent/"high-scores-imported.bmp").u8string().c_str()) == 0,SDL_GetError());
    expect(importedScoreResources.readBinary("stomped.hs",140) == importedScoreBytes,"High Scores drawing changed the imported file");

    // A real Game Over qualifies against an isolated low-score table without modifying gameplay state.
    auto lowScores = HighScoreTable::defaults(HighScoreMode::Stomped);
    for (unsigned row = 0; row < 5; ++row) { lowScores.entries[row].score = -10-int(row); }
    const auto lowScoreBytes = lowScores.serialize();
    {
        std::ofstream output(newGameLossDirectory.path/"STOMPED.HS",std::ios::binary);
        output.write(reinterpret_cast<const char*>(lowScoreBytes.data()),std::streamsize(lowScoreBytes.size()));
    }
    const ImageLoader scoreEntryResources(newGameLossDirectory.path);
    const auto scoreSaveDirectory = newGameLossDirectory.path/"port-scores";
    TitlePreview scoreEntry(renderer.get(),7,scoreEntryResources,"properties/default.xml",{}, {}, {},scoreSaveDirectory);
    RecordedAudio replayAudio; scoreEntry.setAudio(&replayAudio);
    for (unsigned i = 0; i < 16 && !scoreEntry.ready(); ++i) { scoreEntry.update(); }
    const auto scoreClick = [&](int x, int y) {
        scoreEntry.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,x,y),true);
        scoreEntry.handleEvent(pointer(SDL_MOUSEBUTTONUP,x,y),true); scoreEntry.update();
    };
    const auto scoreText = [&](const char* value, bool focused = true, Uint32 windowId = 7) {
        SDL_Event event{}; event.type = SDL_TEXTINPUT; event.text.windowID = windowId;
        SDL_strlcpy(event.text.text,value,sizeof(event.text.text)); scoreEntry.handleEvent(event,focused);
    };
    const auto selectScoreName = [&] { auto event = key(SDLK_a); event.key.keysym.mod = KMOD_CTRL; scoreEntry.handleEvent(event,true); };
    const auto startScoreGame = [&] {
        scoreClick(480,430); scoreClick(400,210); scoreClick(480,430); scoreClick(480,430);
        expect(scoreEntry.showingBoard(),"Score entry fixture did not start a board");
        for (unsigned i = 0; i < 2000 && scoreEntry.board()->pressure().phase() != StompedPressure::Phase::GameOver; ++i) { scoreEntry.update(); }
        expect(scoreEntry.board()->pressure().phase() == StompedPressure::Phase::GameOver,"Score entry fixture did not finish its game");
    };
    scoreClick(320,450); startScoreGame();
    for (unsigned i = 0; i < 349; ++i) { scoreEntry.update(); }
    expect(!scoreEntry.showingScoreName(),"Score name opened before the native 350-tick delay");
    scoreEntry.handleEvent(key(SDLK_p),true);
    for (unsigned i = 0; i < 100; ++i) { scoreEntry.update(); }
    expect(!scoreEntry.showingScoreName(),"Manual pause advanced the record countdown");
    scoreEntry.handleEvent(key(SDLK_p),true); scoreEntry.update();
    expect(scoreEntry.showingScoreName() && scoreEntry.paused(),"Qualifying Game Over did not open the name editor");
    const auto nameBounds = scoreEntry.scoreName()->bounds();
    expect(nameBounds.x == 211 && nameBounds.y == 225 && nameBounds.w == 375 && nameBounds.h == 200,
        "Score name dialog geometry differs from EXE");
    scoreEntry.handleEvent(key(SDLK_RETURN,7,1),true); scoreEntry.handleEvent(key(SDLK_RETURN,8),true); scoreEntry.update();
    expect(scoreEntry.showingScoreName(),"Repeated/foreign-window Enter accepted a record");
    scoreEntry.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,350,369),true); scoreEntry.handleEvent(SDL_Event{},false);
    scoreEntry.handleEvent(pointer(SDL_MOUSEBUTTONUP,350,369),true); scoreEntry.update();
    expect(scoreEntry.showingScoreName() && !std::filesystem::exists(scoreSaveDirectory),"Focus recovery replayed Okay");
    scoreEntry.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,231,265),true);
    scoreEntry.handleEvent(pointer(SDL_MOUSEMOTION,241,275),true);
    scoreEntry.handleEvent(pointer(SDL_MOUSEBUTTONUP,241,275),true);
    expect(scoreEntry.scoreName()->bounds().x == 221 && scoreEntry.scoreName()->editBounds().x == 268,
        "Score name drag left the text input rectangle behind");
    const auto frozenScoreTank = scoreEntry.board()->tank().idleTicks();
    for (unsigned i = 0; i < 500; ++i) { scoreEntry.update(); }
    expect(scoreEntry.board()->tank().idleTicks() == frozenScoreTank,"Name editor advanced gameplay");
    expect(scoreEntry.endScreen() && scoreEntry.endScreen()->offset() == -480,"Record prompt advanced the hidden results panel");
    scoreEntry.handleEvent(key(SDLK_ESCAPE),true); scoreEntry.update();
    scoreEntry.update();
    expect(scoreEntry.endScreen()->offset() == -431,"Results slide did not truncate the native 0.89999998 step");
    scoreEntry.draw();
    expect(SDL_SaveBMP(surface.get(),(parent/"stomped-results-entering.bmp").u8string().c_str()) == 0,SDL_GetError());
    scoreEntry.handleEvent(key(SDLK_p),true); const int heldEndY = scoreEntry.endScreen()->offset();
    for (unsigned i = 0; i < 100; ++i) { scoreEntry.update(); }
    expect(scoreEntry.endScreen()->offset() == heldEndY,"Manual pause advanced the results panel");
    scoreEntry.handleEvent(key(SDLK_p),true);
    for (unsigned i = 0; i < 400; ++i) { scoreEntry.update(); }
    expect(!scoreEntry.showingScoreName() && !scoreEntry.paused() && !std::filesystem::exists(scoreSaveDirectory),
        "Cancel saved a record, repeated the prompt or retained modal pause");
    scoreClick(60,170); startScoreGame();
    for (unsigned i = 0; i < 350; ++i) { scoreEntry.update(); }
    expect(scoreEntry.showingScoreName(),"A second game did not get its own score prompt");
    scoreText("Tak"); scoreEntry.handleEvent(key(SDLK_LEFT),true); scoreText("n");
    expect(scoreEntry.scoreName()->name() == "Tank","Score editor lost insertion at the caret");
    scoreEntry.handleEvent(key(SDLK_HOME),true); scoreEntry.handleEvent(key(SDLK_DELETE),true); scoreText("T");
    expect(scoreEntry.scoreName()->name() == "Tank","Score editor Home/Delete differs");
    scoreEntry.handleEvent(key(SDLK_HOME),true);
    auto shiftRight = key(SDLK_RIGHT); shiftRight.key.keysym.mod = KMOD_SHIFT;
    scoreEntry.handleEvent(shiftRight,true); scoreEntry.handleEvent(key(SDLK_BACKSPACE),true); scoreText("T");
    expect(scoreEntry.scoreName()->name() == "Tank","Score editor Shift selection/Backspace differs");
    selectScoreName(); scoreText("iiiiiiiiiiiiiiiiiiii"); scoreText("i");
    expect(scoreEntry.scoreName()->name().size() == 20,"Score editor did not enforce 20 characters");
    selectScoreName(); scoreText("MMMMMMMMMMMMMMMMMMMM");
    const auto entryFont = BitmapFont::load(resources,"data/whitefontsmall.txt");
    expect(scoreEntry.scoreName()->name().size() < 20 && entryFont.layout(scoreEntry.scoreName()->name()).width <= 115,
        "Score editor did not enforce the native pixel limit");
    selectScoreName(); scoreText("Tank");
    scoreText("Ignored",false); scoreText("Ignored",true,8); scoreText("\xd0\xa2",true);
    expect(scoreEntry.scoreName()->name() == "Tank","Name editor accepted unfocused/foreign-window/unsupported text");
    scoreEntry.draw();
    expect(SDL_SaveBMP(surface.get(),(parent/"score-name-entry.bmp").u8string().c_str()) == 0,SDL_GetError());
    std::filesystem::create_directories(scoreSaveDirectory/"stomped.hs.tmp");
    scoreEntry.handleEvent(key(SDLK_RETURN),true);
    expect(!std::filesystem::exists(scoreSaveDirectory/"stomped.hs"),"Record was written inside an input callback");
    scoreEntry.update();
    expect(scoreEntry.showingScoreName() && scoreEntry.scores().tables[0].entries[0].score == -10,
        "A failed score write committed memory or dismissed the editor");
    scoreEntry.draw();
    expect(SDL_SaveBMP(surface.get(),(parent/"score-name-save-error.bmp").u8string().c_str()) == 0,SDL_GetError());
    const auto savedTag = scoreEntry.board()->scoreTag();
    scoreEntry.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,350,369),true); scoreEntry.update();
    expect(scoreEntry.showingScoreName(),"Okay saved on press");
    scoreEntry.handleEvent(pointer(SDL_MOUSEBUTTONUP,350,369),true); scoreEntry.update();
    expect(!scoreEntry.showingScoreName() && !scoreEntry.paused() && scoreEntry.scores().tables[0].entries[0].score == 0 &&
        scoreEntry.scores().tables[0].entries[0].tag == savedTag,"Retry did not save the game result and session id");
    expect(scoreEntryResources.readBinary("stomped.hs",140) == lowScoreBytes,"Recording changed the provided .HS file");
    scoreClick(90,260); scoreClick(400,235);
    expect(scoreEntry.highScores() && scoreEntry.highScores()->scores().tables[0].entries[0].name == "Tank" &&
        scoreEntry.highScores()->scores().tables[0].entries[0].score == 0,"Options did not show the newly saved record");
    scoreEntry.handleEvent(key(SDLK_ESCAPE),true); scoreEntry.update(); scoreEntry.handleEvent(key(SDLK_ESCAPE),true); scoreEntry.update();
    for (unsigned i = 0; i < 400; ++i) { scoreEntry.update(); }
    expect(!scoreEntry.showingScoreName(),"A saved result reopened its name editor");
    expect(scoreEntry.endScreen() && scoreEntry.endScreen()->offset() == 0,"Results panel did not finish its native slide");
    const auto endStats = scoreEntry.endScreen()->stats();
    expect(endStats.score == 0 && endStats.rounds == 0 && endStats.babies == 0 && endStats.combo == 0 && endStats.time > 0,
        "Results snapshot did not capture the completed game");
    scoreEntry.draw();
    expect(SDL_SaveBMP(surface.get(),(parent/"stomped-results.bmp").u8string().c_str()) == 0,SDL_GetError());
    const auto oldEndTank = scoreEntry.board()->tank().idleTicks();
    const auto oldEndTime = scoreEntry.board()->gameTime();
    for (unsigned i = 0; i < 500; ++i) { scoreEntry.update(); }
    expect(scoreEntry.board()->tank().idleTicks() == oldEndTank && scoreEntry.board()->gameTime() == oldEndTime,
        "Results kept the gameplay characters or active clock running");
    auto replay = scoreEntry.endScreen()->replayBounds();
    expect(replay.x == 209 && replay.y == 370 && replay.w == 382 && replay.h == 65,"Replay button geometry differs");
    scoreEntry.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,replay.x+20,replay.y+20),true);
    scoreEntry.handleEvent(SDL_Event{},false);
    scoreEntry.handleEvent(pointer(SDL_MOUSEBUTTONUP,replay.x+20,replay.y+20),true); scoreEntry.update();
    expect(scoreEntry.endScreen(),"Focus recovery restarted the completed game");
    scoreClick(90,260);
    const int pausedEndY = scoreEntry.endScreen()->offset();
    for (unsigned i = 0; i < 100; ++i) { scoreEntry.update(); }
    scoreClick(replay.x+20,replay.y+20);
    expect(scoreEntry.showingOptions() && scoreEntry.endScreen()->offset() == pausedEndY,"Options passed Replay through");
    scoreEntry.handleEvent(key(SDLK_ESCAPE),true); scoreEntry.update();
    const auto savedRecordBeforeReplay = scoreEntry.scores().tables[0].serialize();
    // Break the next load without touching the old board; a failed Replay must remain retryable.
    { std::ofstream output(newGameLossDirectory.path/"default.egg",std::ios::binary); output << "broken"; }
    scoreClick(replay.x+20,replay.y+20);
    expect(scoreEntry.endScreen() && !scoreEntry.paused(),"A failed Replay discarded the results or left modal pause set");
    const auto jingleCount = std::count(replayAudio.musicCues.begin(),replayAudio.musicCues.end(),MusicCue::GameStart);
    { std::ofstream output(newGameLossDirectory.path/"default.egg",std::ios::binary);
      output.write(reinterpret_cast<const char*>(lossBytes.data()),std::streamsize(lossBytes.size())); }
    scoreEntry.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,replay.x+20,replay.y+20),true); scoreEntry.update();
    expect(scoreEntry.endScreen(),"Replay restarted on press");
    scoreEntry.handleEvent(pointer(SDL_MOUSEBUTTONUP,replay.x+20,replay.y+20),true);
    expect(scoreEntry.endScreen(),"Replay destroyed the old board inside its widget callback");
    scoreEntry.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,400,0),true);
    scoreEntry.handleEvent(pointer(SDL_MOUSEBUTTONUP,400,0),true); scoreEntry.update();
    expect(!scoreEntry.endScreen() && !scoreEntry.paused() && scoreEntry.showingBoard() && scoreEntry.board()->enteringRound() &&
        scoreEntry.boardRound() == 0 && scoreEntry.board()->roundNumber() == 1 && scoreEntry.board()->score() == 0 &&
        scoreEntry.board()->gameTime() == 0 && scoreEntry.board()->babiesHatched() == 0 && !scoreEntry.board()->shotInFlight() &&
        scoreEntry.scores().tables[0].serialize() == savedRecordBeforeReplay,
        "Replay did not reset the same starting game, leaked stale input, or lost the saved record");
    expect(replayAudio.musicCues.back() == MusicCue::StompedReady &&
        std::count(replayAudio.musicCues.begin(),replayAudio.musicCues.end(),MusicCue::GameStart) == jingleCount,
        "Replay repeated the new-game jingle");
    TitlePreview reloadedScores(renderer.get(),7,scoreEntryResources,"properties/default.xml",{}, {}, {},scoreSaveDirectory);
    expect(reloadedScores.scores().tables[0].entries[0].name == "Tank" && reloadedScores.scores().tables[0].entries[0].tag == savedTag &&
        loadLastScoreName(scoreSaveDirectory) == "Tank","Score and last name did not survive a fresh application instance");

    // A native EGG fixture on disk also exercises active bonuses, a hatchling and Tank speech.
    auto bonusSnapshotBytes = lossBytes;
    const auto setBonusWord = [&](std::size_t offset, std::uint32_t value) {
        for (unsigned i = 0; i < 4; ++i) { bonusSnapshotBytes.at(offset+i) = std::uint8_t(value>>(i*8)); }
    };
    setBonusWord(lossGridOffset,0x41c80000u); // originY = 25
    setBonusWord(lossGridOffset+6004,0x3f800000u); // lastRow = 1
    for (unsigned i = 0; i < 1500; ++i) { setBonusWord(lossGridOffset+4+i*4,0); }
    for (unsigned i : {400u,401u,500u,501u}) { setBonusWord(lossGridOffset+4+i*4,i == 401 ? 0x101 : 1); }
    setBonusWord(lossGridOffset+4,5); setBonusWord(lossGridOffset+4+600*4,2); setBonusWord(lossGridOffset+4+601*4,2);
    const auto sequenceOffset = lossGridOffset-512;
    std::fill_n(bonusSnapshotBytes.begin()+sequenceOffset,256,1);
    std::fill_n(bonusSnapshotBytes.begin()+sequenceOffset+256,256,0); bonusSnapshotBytes[sequenceOffset+256] = 1;
    { std::ofstream out(newGameLossDirectory.path/"default.egg",std::ios::binary);
      out.write(reinterpret_cast<const char*>(bonusSnapshotBytes.data()),std::streamsize(bonusSnapshotBytes.size())); }
    const ImageLoader bonusSnapshotResources(newGameLossDirectory.path);
    StompedBoardPreview bonusSnapshotBoard(renderer.get(),7,bonusSnapshotResources,StompedLevels::load(bonusSnapshotResources,"default.egg"),1,24690,
        StompedBoardPreview::Start::SettledSnapshot);
    RecordedAudio hatchAudio; bonusSnapshotBoard.setAudio(&hatchAudio);
    bonusSnapshotBoard.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,400,0),true);
    for (unsigned tick = 0; tick < 200 && bonusSnapshotBoard.shotInFlight(); ++tick) { bonusSnapshotBoard.update(); }
    expect(bonusSnapshotBoard.babiesHatched() == 1 && !bonusSnapshotBoard.bonuses().collections().empty() &&
        bonusSnapshotBoard.tank().pose() == Tank::Pose::Speaking,"Active snapshot fixture did not produce bonus, hatchling and Tank reaction");
    expect(std::count(hatchAudio.sounds.begin(),hatchAudio.sounds.end(),"mama1") == 1 &&
        std::count(hatchAudio.sounds.begin(),hatchAudio.sounds.end(),"popbonus") == 1 &&
        std::count(hatchAudio.sounds.begin(),hatchAudio.sounds.end(),"reward") == 0,"Hatch/pickup sounds were skipped or reward played at hatch time");
    auto activeRestored = restoreStomped(renderer.get(),7,bonusSnapshotResources,captureStomped(bonusSnapshotBoard,bonusSnapshotResources,"default.egg",1));
    RecordedAudio resumedHatchAudio; activeRestored->setAudio(&resumedHatchAudio);
    bonusSnapshotBoard.handleEvent(key(SDLK_ESCAPE),true);
    for (unsigned tick = 0; tick < 200; ++tick) { bonusSnapshotBoard.update(); }
    expect(std::count(hatchAudio.sounds.begin(),hatchAudio.sounds.end(),"reward") == 0,"Hatch reward advanced during pause");
    bonusSnapshotBoard.handleEvent(key(SDLK_ESCAPE),true);
    for (unsigned tick = 0; tick < 180; ++tick) {
        bonusSnapshotBoard.update(); activeRestored->update();
        expect(std::count(hatchAudio.sounds.begin(),hatchAudio.sounds.end(),"reward") ==
            (bonusSnapshotBoard.debris().hatchlings.empty() ? 1 : 0),"Reward did not follow hatchling off-screen removal exactly once");
        if (tick%10 == 0) {
            bonusSnapshotBoard.draw(); activeRestored->draw();
            expect(captureStomped(bonusSnapshotBoard,bonusSnapshotResources,"default.egg",1).state ==
                captureStomped(*activeRestored,bonusSnapshotResources,"default.egg",1).state,"Active object/bonus snapshot diverged");
        }
        if (tick == 30) {
            expect(activeRestored->bonuses().active(1),"Restored bonus did not activate after collection");
            activeRestored = restoreStomped(renderer.get(),7,bonusSnapshotResources,captureStomped(*activeRestored,bonusSnapshotResources,"default.egg",1));
            activeRestored->setAudio(&resumedHatchAudio);
        }
    }
    expect(bonusSnapshotBoard.debris().hatchlings.empty(),"Reward fixture did not reach hatchling removal");
    expect(bonusSnapshotBoard.pendingEggBonus() == 20 && activeRestored->pendingEggBonus() == 20,
        "Hatchling reward did not queue its native gameplay bonus");
    activeRestored = restoreStomped(renderer.get(),7,bonusSnapshotResources,captureStomped(*activeRestored,bonusSnapshotResources,"default.egg",1));
    expect(activeRestored->pendingEggBonus() == 20,"Reload dropped a reward after hatchling removal");
    expect(std::count(resumedHatchAudio.sounds.begin(),resumedHatchAudio.sounds.end(),"reward") == 1 &&
        std::count(resumedHatchAudio.sounds.begin(),resumedHatchAudio.sounds.end(),"mama1") == 0 &&
        std::count(resumedHatchAudio.sounds.begin(),resumedHatchAudio.sounds.end(),"popbonus") == 0,
        "Restored hatchling lost its later reward or replayed birth/pickup sounds");

    // Body loading happens before initial charges and again on geometry readiness.
    auto randomLevels = originalLevels;
    auto& randomRound = randomLevels.rounds[0];
    randomRound.grid = {};
    randomRound.grid.lastRow = 3; randomRound.grid.originY = 100;
    randomRound.grid.setEggTypeLimit(4);
    randomRound.grid.cells[0] = 20; randomRound.grid.cells[101] = 20;
    randomRound.grid.cells[202] = 2; randomRound.grid.cells[303] = 3;
    randomRound.grid.attachments = {{0,0},{1,1}};
    randomRound.eggSequence.fill(1); randomRound.extraSequence.fill(0);
    EggRandom expectedRandom(24690 >> 1,24690);
    auto expectedFirst = prepareStompedGrid(randomRound.grid,expectedRandom);
    StompedBoardPreview randomEntry(renderer.get(),7,resources,randomLevels,1,24690);
    expect(randomEntry.grid().cells == expectedFirst.grid.cells && randomEntry.dynamites().count() == 2 &&
        randomEntry.dynamites().at({0,0})->frame == expectedFirst.dynamites.at({0,0})->frame,
        "Initial grid preparation or attachment RNG order differs");
    Tank expectedTank;
    expectedTank.update([&] { return expectedRandom.nextVisual(); });
    auto expectedReload = prepareStompedGrid(randomRound.grid,expectedRandom);
    randomEntry.update();
    expect(randomEntry.grid().cells == expectedReload.grid.cells && randomEntry.loadedType() == 1 &&
        randomEntry.feeder().held()->egg.type == 1 && randomEntry.dynamites().at({0,0})->age == 0 &&
        randomEntry.dynamites().at({0,0})->frame == expectedReload.dynamites.at({0,0})->frame &&
        randomEntry.dynamites().at({1,1})->frame == expectedReload.dynamites.at({1,1})->frame,
        "Entry did not reconstruct attachments and random cells after Tank while retaining its charges");
    for (unsigned i = 0; i < 20; ++i) { randomEntry.update(); }
    const auto fixedDynamite = *randomEntry.dynamites().at({1,1});
    expect(fixedDynamite.age == 5,"Live attached dynamite did not extend during entry");
    randomEntry.handleEvent(key(SDLK_ESCAPE),true);
    for (unsigned i = 0; i < 100; ++i) { randomEntry.update(); }
    randomEntry.draw(); randomEntry.draw();
    expect(randomEntry.dynamites().at({1,1})->spark == fixedDynamite.spark &&
        randomEntry.dynamites().at({1,1})->x == fixedDynamite.x,
        "Pause or repeated drawing advanced the attached dynamite animation");

    // Geometry readiness gates input independently of the title and descent.
    auto firstLevels = originalLevels;
    auto& first = firstLevels.rounds[0];
    first.intervalParameter = 100;
    first.grid = {};
    first.grid.originY = 25; first.grid.lastRow = 10;
    first.grid.setEggTypeLimit(5);
    first.grid.cells[0] = 5; first.grid.cells[410] = 2;
    first.eggSequence.fill(20); first.extraSequence.fill(0);
    first.eggSequence[0] = 1; first.eggSequence[1] = 2;
    StompedBoardPreview firstEntry(renderer.get(),7,resources,firstLevels,1,24690);
    expect(firstEntry.enteringRound() && firstEntry.grid().originY == -379 && firstEntry.loadedType() == 1 &&
        firstEntry.feeder().held()->egg.type == 2 && !firstEntry.changingCharge(),
        "New game did not prepare the first charge/prefetch without a charge replacement");
    firstEntry.handleEvent(key(SDLK_ESCAPE),true);
    for (unsigned i = 0; i < 200; ++i) { firstEntry.update(); }
    expect(firstEntry.paused() && firstEntry.enteringRound() && firstEntry.grid().originY == -379 &&
        firstEntry.feeder().bodyOffset() == -5,"Pause did not freeze the initial entrance and carrier");
    firstEntry.handleEvent(key(SDLK_ESCAPE),true);
    firstEntry.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,400,0),true);
    expect(!firstEntry.shotInFlight(),"Entry accepted a shot before its initial geometry/reload update");
    firstEntry.update();
    expect(firstEntry.enteringRound() && firstEntry.grid().originY == -377 && firstEntry.loadedType() == 1,
        "First entry did not start its two-pixel descent on the geometry/reload tick");
    firstEntry.draw();
    expect(SDL_RenderFlush(renderer.get()) == 0,SDL_GetError());
    expect(SDL_SaveBMP(surface.get(),(parent / "stomped-first-round-unlocked.bmp").u8string().c_str()) == 0,SDL_GetError());
    firstEntry.handleEvent(pointer(SDL_MOUSEMOTION,500,0),true);
    const auto frozenPrediction = EggFlight::launch(250,EggFlight::aimAngle(250,350,0),1).predictLanding(firstEntry.grid(),firstEntry.boardWidth());
    expect(frozenPrediction.has_value(),"Stationary comparison trace did not reach the entry grid");
    firstEntry.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,500,0),true);
    expect(firstEntry.shotInFlight() && firstEntry.enteringRound(),"First shot waited for the 95-tick title phase");
    firstEntry.update();
    expect(firstEntry.grid().originY == -375 && firstEntry.shotInFlight(),"Early shot stopped the entrance descent");
    firstEntry.handleEvent(key(SDLK_ESCAPE),true);
    for (unsigned i = 0; i < 100; ++i) { firstEntry.update(); }
    expect(firstEntry.grid().originY == -375 && firstEntry.shotInFlight(),"Pause advanced the newly accepted entrance shot");
    firstEntry.handleEvent(key(SDLK_ESCAPE),true);
    for (unsigned i = 0; i < 90 && firstEntry.shotInFlight(); ++i) { firstEntry.update(); }
    expect(!firstEntry.shotInFlight() && firstEntry.enteringRound() && firstEntry.pressure().remaining() == 99 &&
        firstEntry.lastResolution().matched.empty() && firstEntry.round().grid.cells == first.grid.cells && firstEntry.mamaWarning().ticks() == 0,
        "Shot into the descending first field did not finish during the title phase or modified its source");
    bool differentLanding = false;
    for (int col = 0; col < StompedGrid::columns; ++col) {
        for (int row = 0; row < StompedGrid::rows; ++row) {
            if ((firstEntry.grid().cell(col,row)&255) == 1) {
                differentLanding = col != frozenPrediction->column || row != frozenPrediction->row;
            }
        }
    }
    expect(differentLanding,"Moving entrance unexpectedly landed in the frozen preview's cell");
    firstEntry.draw();
    expect(SDL_RenderFlush(renderer.get()) == 0,SDL_GetError());
    expect(SDL_SaveBMP(surface.get(),(parent / "stomped-first-round-early-impact.bmp").u8string().c_str()) == 0,SDL_GetError());
    for (unsigned i = 0; i < 200 && firstEntry.enteringRound(); ++i) { firstEntry.update(); }
    expect(!firstEntry.enteringRound() && firstEntry.pressure().remaining() == 99,
        "Title completion reset the early projectile's completed-shot counter");

    // A triple can resolve during entry, while the win branch waits for play.
    auto earlyWinLevels = firstLevels;
    auto& earlyWinRound = earlyWinLevels.rounds[0];
    earlyWinRound.grid.cells.fill(0);
    earlyWinRound.grid.cells[0] = 18;
    earlyWinRound.grid.cells[409] = 1 | (1u<<9);
    earlyWinRound.grid.cells[410] = 1;
    StompedBoardPreview earlyWin(renderer.get(),7,resources,earlyWinLevels,1,24690);
    earlyWin.update();
    earlyWin.handleEvent(pointer(SDL_MOUSEMOTION,400,0),true);
    earlyWin.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,400,0),true);
    for (unsigned i = 0; i < 90 && earlyWin.shotInFlight(); ++i) { earlyWin.update(); }
    expect(!earlyWin.shotInFlight() && earlyWin.enteringRound() && !earlyWin.clearingRound() &&
        earlyWin.lastResolution().matched.size() == 3 && earlyWin.score() == 10 && earlyWin.pressure().remaining() == 99 &&
        earlyWin.shellFragments() == 12 && earlyWin.debris().yolks.size() == 3,
        "Early triple did not score/spawn effects during entry, or entered Cleared before the title phase ended");
    earlyWin.draw();
    expect(SDL_RenderFlush(renderer.get()) == 0,SDL_GetError());
    expect(SDL_SaveBMP(surface.get(),(parent / "stomped-first-round-early-match.bmp").u8string().c_str()) == 0,SDL_GetError());
    for (unsigned i = 0; i < 30 && earlyWin.bonuses().effects().empty(); ++i) { earlyWin.update(); }
    expect(earlyWin.enteringRound() && earlyWin.bonuses().effects().size() == 1 &&
        earlyWin.bonuses().effects()[0].remaining == 6000 && !earlyWin.bonuses().active(),
        "Early matching pickup did not finish its scene flight with its active clock frozen during entry");
    for (unsigned i = 0; i < 100 && earlyWin.enteringRound(); ++i) { earlyWin.update(); }
    expect(!earlyWin.clearingRound() && earlyWin.score() == 10,"Entry skipped directly into the victory branch");
    earlyWin.update();
    expect(earlyWin.clearingRound() && earlyWin.score() == 10,"First playing tick did not observe the early winning triple");

    // Exercise actual EGG queue -> SDL input -> flight -> modified grid -> drawing.
    auto easy = settledBoard(renderer.get(),7,resources,originalLevels,1);
    expect(easy.loadedType() == 1,"Easy's first scripted egg was not loaded");
    expect(easy.dynamites().count() == 5,"Easy did not load its five serialized dynamites");
    const auto initialEggs = easy.visibleEggs();
    easy.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,400,60),false);
    expect(!easy.shotInFlight(),"Unfocused board accepted a shot");
    auto foreign = pointer(SDL_MOUSEBUTTONDOWN,400,60);
    foreign.button.windowID = 8;
    easy.handleEvent(foreign,true);
    easy.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,60,100),true);
    expect(!easy.shotInFlight(),"Foreign-window or sidebar input launched an egg");
    easy.handleEvent(pointer(SDL_MOUSEMOTION,400,60),true);
    easy.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,400,60),true);
    expect(easy.shotInFlight() && easy.loadedType() == 0,"Mouse press did not consume the loaded egg");
    expect(easy.slingshotMotion().following() && easy.slingshotMotion().recoil().second == 20,
        "SDL shot did not initialize the release link and inverse launch recoil");
    for (unsigned i = 0; i < 10; ++i) { easy.update(); }
    expect(easy.slingshotMotion().following(),"Release tracking changed during Update instead of the original Draw branch");
    easy.draw();
    expect(!easy.slingshotMotion().following(),"First below-388 drawing did not release the stretched bands");
    expect(SDL_SaveBMP(surface.get(),(parent / "stomped-shot-flight.bmp").u8string().c_str()) == 0,SDL_GetError());
    const auto thrownAtPause = easy.feeder().thrown();
    const auto recoilAtPause = easy.slingshotMotion().recoil();
    easy.handleEvent(key(SDLK_p),true);
    for (unsigned i = 0; i < 500; ++i) { easy.update(); }
    expect(easy.shotInFlight() && easy.feeder().thrown() && thrownAtPause &&
        easy.feeder().thrown()->x == thrownAtPause->x && easy.feeder().thrown()->y == thrownAtPause->y &&
        easy.slingshotMotion().recoil() == recoilAtPause && easy.score() == 0,
        "Paused projectile/carrier/recoil advanced or resolved a shot");
    easy.handleEvent(key(SDLK_p),true);
    for (unsigned i = 0; i < 200 && easy.shotInFlight(); ++i) { easy.update(); }
    expect(!easy.shotInFlight() && easy.visibleEggs() == initialEggs - 2 &&
        easy.lastResolution().matched.size() == 3 && easy.lastResolution().detached.empty(),
        "Original Easy shot did not remove the bottom red triple and advance the serialized queue");
    expect(easy.score() == 10,"Original straight Easy triple did not score ten points");
    expect(easy.tank().pose() == Tank::Pose::Blink,"Ordinary triple did not trigger Tank's short reaction");
    expect(easy.scorePopups().size() == 1 && easy.scorePopups()[0].text == "+10" && easy.scorePopups()[0].remaining == 149,
        "Original triple did not create its first-tick score popup");
    expect(easy.shellFragments() == 12 && easy.explosions() == 1 && easy.dynamites().count() == 4,"Ordinary triple did not produce its shell pieces and attached dynamite explosion");
    expect(easy.debris().yolks.size() == 3 && easy.debris().whites.size() >= 6 && easy.debris().whites.size() <= 33 &&
        easy.debris().stars.empty(),"Ordinary triple omitted yolks/splashes or emitted multiplier particles");
    const auto popupAtPause = easy.scorePopups()[0];
    const auto yolkYAtPause = easy.debris().yolks[0].y;
    easy.handleEvent(key(SDLK_ESCAPE),true);
    for (unsigned i = 0; i < 300; ++i) { easy.update(); }
    expect(easy.scorePopups()[0].remaining == popupAtPause.remaining && easy.scorePopups()[0].y == popupAtPause.y &&
        easy.debris().yolks[0].y == yolkYAtPause,"Pause advanced score popups or debris physics");
    easy.handleEvent(key(SDLK_ESCAPE),true);
    expect(easy.round().grid.cells == originalLevels.rounds[0].grid.cells,
        "Flight modified the preserved source round");
    easy.draw();
    expect(SDL_SaveBMP(surface.get(),(parent / "stomped-shot-landed.bmp").u8string().c_str()) == 0,SDL_GetError());

    // Original assets and geometry: right diagonal hand, release before and after the drawing boundary.
    auto slingBoard = settledBoard(renderer.get(),7,resources,originalLevels,1,24690);
    slingBoard.handleEvent(pointer(SDL_MOUSEMOTION,640-1,190),true);
    expect(slingBoard.slingshotMotion().handFrame() <= 2,"Rightward aiming did not select the original hand strip");
    slingBoard.draw();
    expect(SDL_SaveBMP(surface.get(),(parent / "stomped-sling-aim.bmp").u8string().c_str()) == 0,SDL_GetError());
    slingBoard.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,639,190),true);
    for (unsigned i = 0; i < 3; ++i) { slingBoard.update(); }
    slingBoard.draw();
    expect(slingBoard.slingshotMotion().following(),"Released bands stopped following the diagonal egg too soon");
    expect(SDL_SaveBMP(surface.get(),(parent / "stomped-sling-release.bmp").u8string().c_str()) == 0,SDL_GetError());
    for (unsigned i = 0; i < 12; ++i) { slingBoard.update(); }
    slingBoard.draw();
    expect(!slingBoard.slingshotMotion().following(),"Diagonal release link survived its below-388 drawing");

    // Two shallow shots coexist: charging is driven by the carrier, not the first impact.
    auto concurrentLevels = originalLevels;
    auto& concurrentRound = concurrentLevels.rounds[0];
    concurrentRound.intervalParameter = 100;
    concurrentRound.grid = {};
    concurrentRound.grid.originY = 25;
    concurrentRound.grid.setEggTypeLimit(5);
    concurrentRound.grid.cells[0] = 5;
    concurrentRound.eggSequence.fill(20);
    for (unsigned i = 0; i < 4; ++i) { concurrentRound.eggSequence[i] = std::uint8_t(i+1); }
    concurrentRound.extraSequence.fill(0);
    auto concurrent = settledBoard(renderer.get(),7,resources,std::move(concurrentLevels),1,24690);
    expect(concurrent.loadedType() == 1 && concurrent.feeder().held()->egg.type == 2,
        "Initial settled field did not contain both its first charge and prefetched second egg");
    concurrent.handleEvent(pointer(SDL_MOUSEMOTION,639,422),true);
    concurrent.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,639,422),true);
    for (unsigned i = 0; i < 8; ++i) { concurrent.update(); }
    expect(concurrent.flyingEggs() == 1 && concurrent.feeder().thrown() && !concurrent.hasLoadedEgg(),
        "Shot did not begin an independent carrier throw");
    concurrent.draw();
    expect(SDL_SaveBMP(surface.get(),(parent / "stomped-carrier-throw.bmp").u8string().c_str()) == 0,SDL_GetError());
    for (unsigned i = 8; i < 28; ++i) { concurrent.update(); }
    expect(!concurrent.hasLoadedEgg() && concurrent.feeder().held()->egg.type == 3,
        "Carrier handed off before crossing the threshold or missed its new prefetched egg");
    concurrent.update();
    expect(concurrent.hasLoadedEgg() && concurrent.loadedType() == 2 && concurrent.flyingEggs() == 1,
        "29th-tick charging waited for the older projectile to finish");
    concurrent.handleEvent(pointer(SDL_MOUSEMOTION,151,422),true);
    concurrent.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,151,422),true);
    expect(concurrent.flyingEggs() == 2 && !concurrent.hasLoadedEgg(),"Second SDL shot replaced or blocked the older flight");
    concurrent.update(); concurrent.update();
    expect(concurrent.flyingEggs() == 2 && concurrent.pressure().remaining() == 100 && concurrent.score() == 0,
        "Concurrent flight prematurely completed a shot or affected score/pressure");
    concurrent.draw();
    expect(SDL_SaveBMP(surface.get(),(parent / "stomped-concurrent-flights.bmp").u8string().c_str()) == 0,SDL_GetError());
    for (unsigned i = 0; i < 1300 && concurrent.flyingEggs() == 2; ++i) { concurrent.update(); }
    expect(concurrent.flyingEggs() == 1 && concurrent.pressure().remaining() == 99 && concurrent.slingshotMotion().following(),
        "Older impact deleted the newer projectile/release link or skipped its pressure callback");
    for (unsigned i = 0; i < 3000 && concurrent.shotInFlight(); ++i) { concurrent.update(); }
    expect(!concurrent.shotInFlight() && concurrent.pressure().remaining() == 98 && concurrent.visibleEggs() == 3 &&
        concurrent.score() == 0,"Two concurrent attachments did not resolve independently against the evolving grid");

    // Controlled layout, original textures: matching a bridge detaches two unlike eggs.
    auto bridgeLevels = originalLevels;
    auto& bridgeGrid = bridgeLevels.rounds[0].grid;
    bridgeGrid = {};
    bridgeGrid.originY = 25;
    bridgeGrid.lastRow = 3;
    bridgeGrid.cells[400] = 18;
    bridgeGrid.cells[401] = bridgeGrid.cells[402] = 1;
    bridgeGrid.cells[502] = bridgeGrid.cells[503] = 2;
    auto bridge = settledBoard(renderer.get(),7,resources,std::move(bridgeLevels),1);
    bridge.handleEvent(pointer(SDL_MOUSEMOTION,400,60),true);
    bridge.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,400,60),true);
    for (unsigned i = 0; i < 200 && bridge.shotInFlight(); ++i) { bridge.update(); }
    expect(bridge.lastResolution().matched.size() == 3 && bridge.lastResolution().detached.size() == 2 &&
        bridge.visibleEggs() == 1 && bridge.fallingEggs() == 2 && bridge.grid().cell(4,0) == 18,
        "Bridge match did not preserve the ceiling egg and detach the unsupported pair");
    expect(bridge.score() == 30,"Bridge score did not multiply three matches by two detached eggs before Easy scaling");
    for (unsigned i = 0; i < 20; ++i) { bridge.update(); }
    bridge.draw();
    expect(SDL_SaveBMP(surface.get(),(parent / "stomped-detached-eggs.bmp").u8string().c_str()) == 0,SDL_GetError());
    for (unsigned i = 0; i < 200; ++i) { bridge.update(); }
    expect(bridge.fallingEggs() == 0,"Detached eggs remained alive after falling offscreen");
    auto hard = settledBoard(renderer.get(),7,resources,originalLevels,3,24690);
    expect(hard.loadedType() == 3,"Hard did not resolve its first random egg from the fixed game seed");
    expect(hard.feeder().held().has_value(),"Hard did not prefetch the carrier's next egg");
    const unsigned hardNext = hard.feeder().held()->egg.type;
    hard.handleEvent(pointer(SDL_MOUSEMOTION,400,60),true);
    hard.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,400,60),true);
    for (unsigned i = 0; i < 200 && hard.shotInFlight(); ++i) { hard.update(); }
    for (unsigned i = 0; i < 100 && !hard.hasLoadedEgg(); ++i) { hard.update(); }
    expect(!hard.shotInFlight() && hard.hasLoadedEgg() && hard.loadedType() == hardNext,
        "Hard did not receive the color prefetched before the first shot");
    hard.draw();
    expect(SDL_SaveBMP(surface.get(),(parent / "stomped-hard-random.bmp").u8string().c_str()) == 0,SDL_GetError());

    // Original Easy: bank the first red egg into the upper pair; the entire chain detaches.
    auto cleared = settledBoard(renderer.get(),7,resources,originalLevels,1,24690);
    RecordedAudio clearAudio; cleared.setAudio(&clearAudio);
    cleared.handleEvent(pointer(SDL_MOUSEMOTION,151,0),true);
    cleared.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,151,0),true);
    for (unsigned i = 0; i < 200 && cleared.shotInFlight(); ++i) { cleared.update(); }
    expect(!cleared.clearingRound(),"Completion used a post-projectile count instead of the original cached count");
    cleared.draw();
    expect(SDL_SaveBMP(surface.get(),(parent / "stomped-dynamites-falling.bmp").u8string().c_str()) == 0,SDL_GetError());
    cleared.update();
    for (const char* sound : {"rubbershot","egglands","breakegg","explosion","chime"}) {
        expect(std::find(clearAudio.sounds.begin(),clearAudio.sounds.end(),sound) != clearAudio.sounds.end(),"Winning shot omitted a sound event");
    }
    expect(cleared.clearingRound() && cleared.loadedType() == 4 && cleared.visibleEggs() == 0 &&
        cleared.lastResolution().matched.size() == 3 && cleared.lastResolution().detached.size() == 8,
        "Original Easy bank shot did not clear the round");
    expect(cleared.dynamites().count() == 0 && cleared.fallingDynamites() == 4 && cleared.explosions() == 1,
        "Bank shot did not explode one dynamite and drop the other four");
    expect(cleared.score() == 120,"Easy bank shot did not award 120 points for three matches and eight detached eggs");
    cleared.handleEvent(pointer(SDL_MOUSEMOTION,400,0),true);
    expect(cleared.slingshotMotion().handFrame() == 4,"Cleared discarded cursor movement and retained the previous diagonal aim");
    const auto clearYAtPause = cleared.grid().originY;
    cleared.handleEvent(key(SDLK_ESCAPE),true);
    for (unsigned i = 0; i < 700; ++i) { cleared.update(); }
    expect(cleared.clearingRound() && cleared.roundIndex() == 0 && cleared.score() == 120 &&
        cleared.grid().originY == clearYAtPause && cleared.mamaWarning().ticks() == 2,
        "Pause advanced Cleared, its award clock or the next round");
    cleared.handleEvent(key(SDLK_ESCAPE),true);
    cleared.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,400,60),true);
    expect(!cleared.shotInFlight(),"Clearing round accepted another shot");
    for (unsigned i = 0; i < 100; ++i) { cleared.update(); }
    cleared.draw();
    expect(SDL_SaveBMP(surface.get(),(parent / "stomped-round-cleared.bmp").u8string().c_str()) == 0,SDL_GetError());
    for (unsigned i = 100; i < 249; ++i) { cleared.update(); }
    expect(cleared.score() == 120,"Round clear bonus arrived before settlement tick 200");
    cleared.update(); // Clearing update 250 -> settlement tick 200.
    expect(cleared.score() == 620,"Round clear bonus did not add 500 points on settlement tick 200");
    expect(cleared.scorePopups().size() == 1 && cleared.scorePopups()[0].text == "+500" &&
        cleared.scorePopups()[0].remaining == 275 && cleared.scorePopups()[0].speed == 0,
        "First completion popup did not start after scene updates with its stationary 275-tick lifetime");
    cleared.handleEvent(key(SDLK_p),true);
    for (unsigned i = 0; i < 300; ++i) { cleared.update(); }
    expect(cleared.scorePopups()[0].remaining == 275 && cleared.roundIndex() == 0 && cleared.score() == 620,
        "Paused completion award expired, advanced the round or added its bonus twice");
    cleared.handleEvent(key(SDLK_p),true);
    cleared.draw();
    expect(SDL_SaveBMP(surface.get(),(parent / "stomped-clear-score.bmp").u8string().c_str()) == 0,SDL_GetError());
    for (unsigned i = 250; i < 449; ++i) { cleared.update(); }
    expect(cleared.clearingRound() && cleared.roundIndex() == 0 && cleared.scorePopups().size() == 1 &&
        cleared.scorePopups()[0].remaining == 76,"Round or first completion popup advanced before the settlement gate");
    cleared.update();
    expect(!cleared.clearingRound() && cleared.roundIndex() == 1 && cleared.roundNumber() == 2 &&
        cleared.grid().cells == originalLevels.rounds[1].grid.cells && cleared.enteringRound() && cleared.changingCharge() &&
        cleared.loadedType() == 4 && cleared.loadedBonus() == 0 && cleared.grid().originY < -20,
        "Round advance did not retain the old charge and start Zig Zag above the field");
    expect(cleared.scorePopups().size() == 1 && cleared.scorePopups()[0].remaining == 75,
        "First completion popup did not retain the source's extra 75 ticks across round advance");
    expect(cleared.mamaWarning().ticks() == 2,"Next round reset the retained Mama warning clock");
    cleared.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,400,0),true);
    expect(!cleared.shotInFlight(),"Incoming round accepted a shot while geometry/charge were blocked");
    cleared.draw();
    expect(SDL_SaveBMP(surface.get(),(parent / "stomped-round-arrival-start.bmp").u8string().c_str()) == 0,SDL_GetError());
    for (unsigned i = 0; i < 51; ++i) { cleared.update(); }
    expect(cleared.scorePopups().size() == 1 && cleared.scorePopups()[0].remaining == 24,
        "First completion popup was tied to the old Cleared's 51-tick fade instead of its own source lifetime");
    cleared.draw();
    expect(SDL_SaveBMP(surface.get(),(parent / "stomped-clear-faded-score.bmp").u8string().c_str()) == 0,SDL_GetError());
    for (unsigned i = 51; i < 55; ++i) { cleared.update(); }
    expect(cleared.loadedBonus() == 0 && cleared.changingCharge(),"Old charge was replaced before tick 56");
    const auto swapYAtPause = cleared.grid().originY;
    cleared.handleEvent(key(SDLK_SPACE),true);
    for (unsigned i = 0; i < 200; ++i) { cleared.update(); }
    expect(cleared.changingCharge() && cleared.loadedBonus() == 0 && cleared.grid().originY == swapYAtPause,
        "Pause advanced the incoming field or replaced its charge before resuming");
    cleared.handleEvent(key(SDLK_SPACE),true);
    cleared.handleEvent(pointer(SDL_MOUSEMOTION,639,190),true);
    const auto changingHand = cleared.slingshotMotion().handFrame();
    expect(changingHand <= 2,"Charge replacement discarded cursor movement");
    cleared.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,639,190),true);
    expect(!cleared.shotInFlight(),"Allowing aim during replacement also allowed a premature shot");
    cleared.update();
    expect(cleared.loadedBonus() == 1 && cleared.changingCharge(),"New charge did not replace the old one at tick 56");
    cleared.draw();
    expect(SDL_SaveBMP(surface.get(),(parent / "stomped-round-arrival-middle.bmp").u8string().c_str()) == 0,SDL_GetError());
    settleRound(cleared);
    expect(cleared.slingshotMotion().handFrame() == changingHand,"New charge required a fresh mouse event to recover its aim");
    expect(cleared.loadedType() == 4 && cleared.loadedBonus() == 1,"Settled Zig Zag lost its first bonus charge");
    expect(cleared.score() == 620,"Round transition changed the accumulated score");
    cleared.draw();
    expect(SDL_SaveBMP(surface.get(),(parent / "stomped-next-round.bmp").u8string().c_str()) == 0,SDL_GetError());
    const auto scoreAtlas = resources.load("images/scorefont");
    expect(SDL_RenderReadPixels(renderer.get(),nullptr,SDL_PIXELFORMAT_ARGB8888,
        boardPixels.data(),640*sizeof(std::uint32_t)) == 0,SDL_GetError());
    unsigned checkedScorePixels = 0;
    const std::string expectedScore = "620";
    for (unsigned i = 0; i < expectedScore.size(); ++i) {
        for (int y = 0; y < 39; ++y) {
            for (int x = 0; x < 15; ++x) { // Adjacent glyphs overlap the last two columns.
                const auto pixel = scoreAtlas.pixels[std::size_t(y*187+(expectedScore[i]-'0')*17+x)];
                if ((pixel>>24) == 255) {
                    expect(boardPixels[std::size_t((62+y)*640+79+15*i+x)] == pixel,
                        "ScoreFont digit selection, advance or right alignment differs");
                    ++checkedScorePixels;
                }
            }
        }
    }
    expect(checkedScorePixels > 20,"No opaque multi-digit score pixels were verified");

    // Two straight yellow shots in the original Zig Zag collect its scripted lightbulb.
    expect(!cleared.aimHint(),"Lightbulb hint appeared before collecting the bonus");
    cleared.handleEvent(pointer(SDL_MOUSEMOTION,400,0),true);
    cleared.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,400,0),true);
    for (unsigned i = 0; i < 200 && cleared.shotInFlight(); ++i) { cleared.update(); }
    bool storedLightbulb = false;
    for (const auto cell : cleared.grid().cells) { storedLightbulb |= (cell & 0x1effu) == 0x204; }
    expect(storedLightbulb && !cleared.bonuses().active(),
        "First yellow shot lost its bonus on insertion or activated it without a match");
    expect(cleared.score() == 620,"Non-matching first yellow shot awarded points");
    for (unsigned i = 0; i < 100 && !cleared.hasLoadedEgg(); ++i) { cleared.update(); }
    expect(cleared.loadedType() == 4,"Carrier did not deliver the second scripted yellow egg");
    cleared.handleEvent(pointer(SDL_MOUSEMOTION,400,0),true);
    cleared.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,400,0),true);
    for (unsigned i = 0; i < 200 && cleared.shotInFlight(); ++i) { cleared.update(); }
    expect(cleared.lastResolution().matched.size() == 3 && cleared.bonuses().collections().size() == 1 &&
        cleared.bonuses().effects().empty(),"Original Zig Zag triple did not create its collection icon");
    expect(cleared.score() == 630,"Original Zig Zag yellow triple did not add ten points");
    expect(cleared.bonuses().collections()[0].ticks == 19,"New collection did not receive its scene update");
    for (unsigned i = 0; i < 18; ++i) { cleared.update(); }
    expect(!cleared.bonuses().active() && cleared.bonuses().effects().empty(),"Lightbulb activated before its icon arrived");
    cleared.update();
    expect(!cleared.bonuses().active() && cleared.bonuses().effects().size() == 1,
        "Lightbulb did not arrive on the twentieth scene update");
    cleared.update();
    const auto hint = cleared.aimHint();
    expect(cleared.bonuses().active() && hint && cleared.loadedType() == 3,
        "Collected lightbulb did not enable the next egg's landing marker");
    expect(cleared.aimGuide().extension() == -1 && cleared.aimGuide().red() == 254 && cleared.aimGuide().cyan() == 1,
        "Guide did not start its length and color transition on the first active-bonus update");
    const auto beforeHint = cleared.grid().cells;
    cleared.draw();
    expect(cleared.grid().cells == beforeHint,"Drawing the lightbulb hint changed the game grid");
    expect(SDL_RenderFlush(renderer.get()) == 0,SDL_GetError());
    expect(SDL_SaveBMP(surface.get(),(parent / "stomped-lightbulb-hint.bmp").u8string().c_str()) == 0,SDL_GetError());
    for (unsigned i = 1; i < 600; ++i) { cleared.update(); }
    expect(cleared.aimGuide().extension() == -600 && !cleared.aimGuide().red() && cleared.aimGuide().cyan() == 255 &&
        cleared.grid().cells == beforeHint,"Guide did not reach its full cyan state without changing the board");
    const auto lightbulbAtPause = cleared.bonuses().effects()[0].remaining;
    cleared.handleEvent(key(SDLK_ESCAPE),true);
    for (unsigned i = 0; i < 300; ++i) { cleared.update(); }
    expect(cleared.bonuses().effects()[0].remaining == lightbulbAtPause && cleared.aimGuide().extension() == -600,
        "Pause consumed the timed bonus or advanced the aiming guide");
    cleared.handleEvent(key(SDLK_ESCAPE),true);
    cleared.draw();
    expect(SDL_RenderFlush(renderer.get()) == 0,SDL_GetError());
    expect(SDL_SaveBMP(surface.get(),(parent / "stomped-lightbulb-full.bmp").u8string().c_str()) == 0,SDL_GetError());
    cleared.handleEvent(pointer(SDL_MOUSEMOTION,639,400),true);
    expect(cleared.aimHint().has_value(),"Reflected cyan guide lost its landing marker");
    cleared.draw();
    expect(cleared.grid().cells == beforeHint,"Rendering a reflected strip changed the live grid");
    expect(SDL_RenderFlush(renderer.get()) == 0,SDL_GetError());
    expect(SDL_SaveBMP(surface.get(),(parent / "stomped-lightbulb-ricochet.bmp").u8string().c_str()) == 0,SDL_GetError());
    cleared.handleEvent(pointer(SDL_MOUSEMOTION,400,421),true);
    expect(!cleared.aimHint(),"Guide did not switch back to the short arrow above the separate 422 boundary");
    cleared.handleEvent(pointer(SDL_MOUSEMOTION,400,450),true);
    expect(!cleared.aimHint(),"Landing marker ignored the original pointer-Y gate");
    cleared.handleEvent(pointer(SDL_MOUSEMOTION,400,0),true);
    cleared.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,400,0),true);
    expect(!cleared.hasLoadedEgg() && cleared.aimHint().has_value(),"Guide incorrectly waited for a loaded egg during the carrier throw");
    for (unsigned i = 0; i < 200 && cleared.shotInFlight(); ++i) { cleared.update(); }
    if (cleared.lastResolution().matched.empty()) {
        expect((cleared.grid().cell(hint->column,hint->row)&255) == 3,"Actual green shot missed the predicted cell");
    } else {
        const auto actual = cleared.lastResolution().matched.front().position;
        expect(actual.column == hint->column && actual.row == hint->row,"Actual green match missed the predicted cell");
    }

    // One-record set verifies wrap, ordinary first-egg reload, queue rewind and input recovery.
    auto oneRound = originalLevels;
    oneRound.rounds.resize(1);
    oneRound.header.difficultyEntries = {0,0,0};
    auto wrapped = settledBoard(renderer.get(),7,resources,std::move(oneRound),1,24690);
    wrapped.handleEvent(pointer(SDL_MOUSEMOTION,151,0),true);
    wrapped.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,151,0),true);
    for (unsigned i = 0; i < 200 && wrapped.shotInFlight(); ++i) { wrapped.update(); }
    wrapped.update();
    for (unsigned i = 0; i < 450; ++i) { wrapped.update(); }
    settleRound(wrapped);
    expect(!wrapped.clearingRound() && wrapped.roundIndex() == 0 && wrapped.roundNumber() == 2 &&
        wrapped.loadedType() == 1 && wrapped.roundInterval() == 8 &&
        wrapped.grid().cells == originalLevels.rounds[0].grid.cells,
        "One-record wrap did not reload its original layout, queue and cycle interval");
    wrapped.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,400,60),true);
    expect(wrapped.shotInFlight(),"Input remained blocked after the next round loaded");

    // A bad later record must leave the cleared current record intact and allow New Game.
    auto badNext = originalLevels;
    badNext.rounds[1].targetWidth = 0;
    auto blocked = settledBoard(renderer.get(),7,resources,std::move(badNext),1,24690);
    blocked.handleEvent(pointer(SDL_MOUSEMOTION,151,0),true);
    blocked.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,151,0),true);
    for (unsigned i = 0; i < 200 && blocked.shotInFlight(); ++i) { blocked.update(); }
    blocked.update();
    for (unsigned i = 0; i < 500; ++i) { blocked.update(); }
    expect(blocked.clearingRound() && blocked.roundIndex() == 0 && !blocked.shotInFlight(),
        "Invalid later record partially replaced the current round");
    blocked.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,60,170),true);
    blocked.handleEvent(pointer(SDL_MOUSEBUTTONUP,60,170),true);
    expect(blocked.takeNewGameRequest(),"New Game is blocked during a failed round transition");

    // Temporary hatch marks appear without firing or a nearly full Mama Meter.
    auto ambientLevels = originalLevels;
    auto& ambientRound = ambientLevels.rounds[0];
    ambientRound.parameter = 1; ambientRound.intervalParameter = 100;
    ambientRound.grid = {}; ambientRound.grid.originY = 25; ambientRound.grid.lastRow = 8;
    ambientRound.grid.setEggTypeLimit(5); ambientRound.grid.serializedTail[23] = 1;
    for (int col = 0; col < 10; ++col) {
        for (int row = 0; row <= 8; ++row) { ambientRound.grid.cells[std::size_t(col*100+row)] = 2; }
    }
    ambientRound.eggSequence.fill(1); ambientRound.extraSequence.fill(0);
    auto ambient = settledBoard(renderer.get(),7,resources,ambientLevels,1,24690);
    auto undrawn = settledBoard(renderer.get(),7,resources,ambientLevels,1,24690);
    for (unsigned tick = 0; tick < 500; ++tick) {
        ambient.update(); undrawn.update();
        if (tick%7 == 0) { ambient.draw(); }
    }
    expect(!ambient.hatchMarks().objects().empty() && ambient.pressure().meter() == 0 && ambient.score() == 0,
        "Ambient hatch marking did not occur independently of the meter and shots");
    expect(ambient.grid().cells == undrawn.grid().cells && ambient.hatchMarks().objects().size() == undrawn.hatchMarks().objects().size(),
        "Draw-time shaking consumed the gameplay random stream");
    const auto markedAtPause = ambient.grid().cells;
    const auto lifetimeAtPause = ambient.hatchMarks().objects()[0].remaining;
    ambient.handleEvent(key(SDLK_ESCAPE),true);
    for (unsigned i = 0; i < 500; ++i) { ambient.update(); }
    expect(ambient.grid().cells == markedAtPause && ambient.hatchMarks().objects()[0].remaining == lifetimeAtPause,
        "Pause advanced the hatch creation or expiry clock");
    ambient.draw();
    expect(SDL_SaveBMP(surface.get(),(parent / "stomped-ambient-hatch-marks.bmp").u8string().c_str()) == 0,SDL_GetError());

    // Draw translates the egg, bonus, dynamite and spark together, including while paused.
    auto shakeLevels = originalLevels;
    auto& shakeRound = shakeLevels.rounds[0];
    shakeRound.grid = {}; shakeRound.grid.originY = 100; shakeRound.grid.lastRow = 2;
    shakeRound.grid.setEggTypeLimit(5); shakeRound.grid.cells[402] = 0x301;
    shakeRound.grid.cells[602] = 2; shakeRound.grid.attachments = {{4,2}};
    shakeRound.eggSequence.fill(1); shakeRound.extraSequence.fill(0);
    auto shakingBoard = settledBoard(renderer.get(),7,resources,shakeLevels,1,24690);
    for (unsigned i = 0; i < 20; ++i) { shakingBoard.update(); }
    shakingBoard.handleEvent(key(SDLK_ESCAPE),true);
    EggShake expectedShake(24690);
    const auto d = *shakingBoard.dynamites().at({4,2});
    const auto dxy = GridDynamites::world(d,shakingBoard.grid(),shakingBoard.boardWidth());
    const auto bonusAtlas = resources.load("images/bonus(egg)sheet");
    const auto dAtlas = resources.load("images/dynamitesheet");
    const auto sparkAtlas = resources.load("images/sparksheet");
    std::unique_ptr<SDL_Surface,decltype(&SDL_FreeSurface)> referenceSurface(
        SDL_CreateRGBSurfaceWithFormat(0,640,480,32,SDL_PIXELFORMAT_ARGB8888),SDL_FreeSurface);
    expect(bool(referenceSurface),SDL_GetError());
    std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)> referenceRenderer(
        SDL_CreateSoftwareRenderer(referenceSurface.get()),SDL_DestroyRenderer);
    expect(bool(referenceRenderer),SDL_GetError());
    UiImage referenceEgg(referenceRenderer.get(),eggAtlas), referenceBonus(referenceRenderer.get(),bonusAtlas);
    UiImage referenceDynamite(referenceRenderer.get(),dAtlas), referenceSpark(referenceRenderer.get(),sparkAtlas);
    UiImage referenceBackground(referenceRenderer.get(),resources.load("images/jungleback"));
    std::vector<std::uint32_t> referencePixels(640*480);
    for (unsigned frame = 0; frame < 3; ++frame) {
        const auto shift = expectedShake.nextOffset();
        shakingBoard.draw();
        expect(SDL_RenderReadPixels(renderer.get(),nullptr,SDL_PIXELFORMAT_ARGB8888,
            boardPixels.data(),640*sizeof(std::uint32_t)) == 0,SDL_GetError());
        const int cx = 150+250-shakingBoard.boardWidth()/2+4*33+16+shift.first;
        const int cy = 166+shift.second;
        const int dx = 150+dxy.first+shift.first-24, dy = dxy.second+shift.second-24;
        const int sx = 150+int(double(dxy.first)+double(d.vx)*29)+shift.first-5;
        const int sy = int(double(dxy.second)+double(d.vy)*29)+shift.second-5;
        // Composite the original atlases at independently specified native positions.
        // Bonus/Spark masks have no fully opaque pixels, so compare the full blend.
        SdlUiGraphics reference(referenceRenderer.get());
        referenceBackground.draw(reference,150,0);
        reference.DrawImage(referenceDynamite.texture(),{int(d.frame)*48,0,48,48},dx,dy);
        reference.DrawImage(referenceSpark.texture(),{int(d.spark)*11,0,11,11},sx,sy);
        reference.DrawImage(referenceEgg.texture(),{0,0,35,39},cx-17,cy-19);
        reference.DrawImage(referenceBonus.texture(),{0,0,26,29},cx-13,cy-14);
        expect(SDL_RenderReadPixels(referenceRenderer.get(),nullptr,SDL_PIXELFORMAT_ARGB8888,
            referencePixels.data(),640*sizeof(std::uint32_t)) == 0,SDL_GetError());
        for (int y = std::min({cy-19,dy,sy}); y < std::max({cy+20,dy+48,sy+11}); ++y) {
            for (int x = std::min({cx-17,dx,sx}); x < std::max({cx+18,dx+48,sx+11}); ++x) {
                expect(boardPixels[std::size_t(y*640+x)] == referencePixels[std::size_t(y*640+x)],
                    "Egg, bonus, dynamite or spark did not share the native CRT offset and drawing order");
            }
        }
        const int stillX = 150+250-shakingBoard.boardWidth()/2+6*33+16;
        expect(boardPixels[std::size_t(166*640+stillX)] == eggAtlas.pixels[19*eggAtlas.width+35+17],
            "A marked egg shifted its unmarked neighbor");
        expect(shakingBoard.grid().cells == shakeRound.grid.cells && shakingBoard.dynamites().at({4,2})->x == d.x &&
            shakingBoard.dynamites().at({4,2})->spark == d.spark,"Drawing changed physics or the paused spark clock");
        const auto name = "stomped-egg-shake-"+std::to_string(frame)+".bmp";
        expect(SDL_SaveBMP(surface.get(),(parent / name).u8string().c_str()) == 0,SDL_GetError());
    }

    // A baby-marked red egg hatches instead of producing a yolk, with its own award before the group.
    auto babyLevels = originalLevels;
    auto& babyRound = babyLevels.rounds[0];
    babyRound.intervalParameter = 100;
    babyRound.grid = {};
    babyRound.grid.originY = 25;
    babyRound.grid.lastRow = 1;
    babyRound.grid.setEggTypeLimit(5);
    babyRound.grid.cells[0] = 5;
    babyRound.grid.cells[400] = 1;
    babyRound.grid.cells[401] = 0x101;
    babyRound.grid.cells[600] = babyRound.grid.cells[601] = 2;
    babyRound.eggSequence.fill(20);
    babyRound.eggSequence[0] = 1;
    babyRound.eggSequence[1] = 2;
    babyRound.extraSequence.fill(0);
    auto babyBoard = settledBoard(renderer.get(),7,resources,std::move(babyLevels),1,24690);
    babyBoard.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,400,0),true);
    for (unsigned i = 0; i < 200 && babyBoard.shotInFlight(); ++i) { babyBoard.update(); }
    expect(babyBoard.score() == 130 && babyBoard.babiesHatched() == 1 && babyBoard.debris().hatchlings.size() == 1 && babyBoard.debris().yolks.size() == 2,
        "Baby triple did not award 120+10 or replace exactly one yolk with a hatchling");
    expect(babyBoard.scorePopups().size() == 2 && babyBoard.scorePopups()[0].text == "+120" &&
        babyBoard.scorePopups()[1].text == "+10" && std::abs(babyBoard.scorePopups()[0].y-48.7f) < 0.0001f,
        "Baby/group popup order, font centering or first upward step differs");
    expect(babyBoard.debris().hatchlings[0].y == 64 && babyBoard.debris().hatchlings[0].hold == 49,
        "Hatchling did not spawn at the original six-pixel cell offset");
    babyBoard.draw();
    expect(SDL_SaveBMP(surface.get(),(parent / "stomped-hatchling.bmp").u8string().c_str()) == 0,SDL_GetError());
    for (unsigned i = 0; i < 49; ++i) { babyBoard.update(); }
    expect(babyBoard.debris().hatchlings[0].y == 64 && babyBoard.debris().hatchlings[0].hold == 0,
        "Hatchling hold ended early in SDL updates");
    babyBoard.update(); babyBoard.update();
    expect(babyBoard.debris().hatchlings[0].y > 64,"Hatchling did not fall after its hold");
    for (unsigned i = 0; i < 20; ++i) { babyBoard.update(); }
    babyBoard.draw();
    expect(SDL_SaveBMP(surface.get(),(parent / "stomped-hatchling-fall.bmp").u8string().c_str()) == 0,SDL_GetError());
    for (unsigned i = 0; i < 250; ++i) { babyBoard.update(); }
    expect(babyBoard.debris().hatchlings.empty() && babyBoard.scorePopups().empty() && babyBoard.score() == 130,
        "Hatchling or popup survived its lifetime or changed the score");

    // Bombs use the same flight, but no insertion: break a special egg, then detach its lower branch.
    auto bombLevels = originalLevels;
    auto& bombRound = bombLevels.rounds[0];
    bombRound.intervalParameter = 3;
    bombRound.grid = {};
    bombRound.grid.originY = 25;
    bombRound.grid.lastRow = 4;
    bombRound.grid.setEggTypeLimit(5);
    bombRound.grid.cells[0] = 5; // Keep ordinary eggs on the board after the blast.
    bombRound.grid.cells[400] = 18u | (2u<<9);
    bombRound.grid.cells[501] = 19;
    bombRound.grid.cells[602] = 3;
    bombRound.grid.cells[603] = 2;
    bombRound.grid.cells[604] = 2u | (9u<<9);
    bombRound.eggSequence.fill(20);
    bombRound.eggSequence[0] = 0;
    bombRound.eggSequence[1] = 1;
    bombRound.extraSequence.fill(0);
    bombRound.extraSequence[0] = 8; // A bonus on the bomb itself is not collected by insertion.
    testOccupiedBombTargets(renderer.get(),resources,bombLevels);
    auto bombBoard = settledBoard(renderer.get(),7,resources,bombLevels,1,24690);
    expect(bombBoard.hasLoadedEgg() && bombBoard.loadedType() == 0,"Scripted type zero did not charge a bomb");
    bombBoard.draw();
    expect(SDL_SaveBMP(surface.get(),(parent / "stomped-bomb-loaded.bmp").u8string().c_str()) == 0,SDL_GetError());
    bombBoard.handleEvent(pointer(SDL_MOUSEMOTION,400,0),true);
    bombBoard.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,400,0),true);
    expect(bombBoard.shotInFlight() && !bombBoard.hasLoadedEgg(),"Bomb did not launch through SDL input");
    for (unsigned i = 0; i < 10; ++i) { bombBoard.update(); }
    bombBoard.draw();
    expect(SDL_SaveBMP(surface.get(),(parent / "stomped-bomb-flight.bmp").u8string().c_str()) == 0,SDL_GetError());
    for (unsigned i = 0; i < 200 && bombBoard.shotInFlight(); ++i) { bombBoard.update(); }
    expect(bombBoard.lastResolution().bombHits == 3 && bombBoard.lastResolution().matched.size() == 3 &&
        bombBoard.lastResolution().detached.size() == 2 && bombBoard.grid().cell(4,1) == 0 &&
        (bombBoard.grid().cell(4,0)&255) == 0 && (bombBoard.grid().cell(6,4)&255) == 0 && bombBoard.grid().lastRow == 4,
        "SDL bomb inserted itself, missed the special egg or failed to detach without trimming");
    expect(bombBoard.score() == 150 && bombBoard.fallingEggs() == 2 && bombBoard.pressure().remaining() == 2 &&
        bombBoard.hasLoadedEgg() && bombBoard.loadedType() == 1,"Bomb score, pressure or immediate diagnostic reload differs");
    expect(bombBoard.bonuses().collections().size() == 1 && bombBoard.bonuses().collections()[0].type == 2,
        "Bomb collected its own bonus or the falling egg's bonus instead of only the destroyed egg's pickup");
    expect(bombBoard.explosions() == 4 && bombBoard.shellFragments() == 12,
        "Bomb did not create its central explosion, three cell explosions and twelve shell fragments");
    expect(bombBoard.tank().pose() == Tank::Pose::Speaking && bombBoard.tank().wordFrame() == 3,
        "Bomb did not trigger Tank's forced speech sequence");
    expect(bombBoard.debris().yolks.size() == 3 && bombBoard.debris().whites.size() >= 6 && bombBoard.debris().whites.size() <= 33,
        "Bomb did not create yolks/splashes for its three destroyed cells");
    bombBoard.draw();
    expect(SDL_SaveBMP(surface.get(),(parent / "stomped-bomb-result.bmp").u8string().c_str()) == 0,SDL_GetError());
    for (unsigned i = 0; i < 20; ++i) { bombBoard.update(); }
    expect(bombBoard.bonuses().mask() == 2 && bombBoard.score() == 150,"Destroyed egg's pickup did not activate after the bomb");
    expect(bombBoard.explosions() == 4 && bombBoard.shellFragments() == 12,"Destruction effects expired before their animation");
    bombBoard.draw();
    expect(SDL_SaveBMP(surface.get(),(parent / "stomped-bomb-effects.bmp").u8string().c_str()) == 0,SDL_GetError());
    for (unsigned i = 0; i < 200; ++i) { bombBoard.update(); }
    expect(bombBoard.explosions() == 0 && bombBoard.shellFragments() == 0 && bombBoard.score() == 150,
        "Destruction effects survived their lifetime or changed gameplay score");
    expect(bombBoard.debris().yolks.empty() && bombBoard.debris().whites.empty() && bombBoard.debris().stars.empty(),
        "Debris survived its off-screen removal boundary");

    auto emptyBombLevels = bombLevels;
    for (const unsigned index : {400u,501u,602u,603u,604u}) { emptyBombLevels.rounds[0].grid.cells[index] = 0; }
    emptyBombLevels.rounds[0].grid.lastRow = 0;
    auto emptyBomb = settledBoard(renderer.get(),7,resources,std::move(emptyBombLevels),1,24690);
    emptyBomb.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,400,0),true);
    for (unsigned i = 0; i < 200 && emptyBomb.shotInFlight(); ++i) { emptyBomb.update(); }
    expect(emptyBomb.score() == 0 && emptyBomb.lastResolution().bombHits == 0 && emptyBomb.visibleEggs() == 1 &&
        emptyBomb.pressure().remaining() == 2 && emptyBomb.hasLoadedEgg(),"Empty bomb awarded points, inserted a cell or skipped pressure/reload");
    expect(emptyBomb.explosions() == 1 && emptyBomb.shellFragments() == 0,"Empty bomb omitted its central explosion");

    bombLevels.rounds[0].grid.cells[0] = 0;
    bombLevels.rounds[1].eggSequence.fill(20);
    bombLevels.rounds[1].eggSequence[0] = 0;
    bombLevels.rounds[1].extraSequence.fill(0);
    auto winningBomb = settledBoard(renderer.get(),7,resources,std::move(bombLevels),1,24690);
    winningBomb.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,400,0),true);
    for (unsigned i = 0; i < 200 && winningBomb.shotInFlight(); ++i) { winningBomb.update(); }
    winningBomb.update();
    expect(winningBomb.clearingRound() && winningBomb.score() == 150,"Bomb did not trigger the ordinary next-tick win branch");
    for (unsigned i = 0; i < 100; ++i) { winningBomb.update(); }
    expect(winningBomb.explosions() == 0 && winningBomb.shellFragments() == 0 && winningBomb.clearingRound(),
        "Winning phase froze the explosion or shell lifetimes");
    expect(winningBomb.debris().yolks.empty() && winningBomb.debris().whites.empty(),"Cleared froze the debris lifetimes");
    for (unsigned i = 0; i < 500 && winningBomb.roundIndex() == 0; ++i) { winningBomb.update(); }
    settleRound(winningBomb);
    expect(winningBomb.roundIndex() == 1 && winningBomb.hasLoadedEgg() && winningBomb.loadedType() == 0 &&
        winningBomb.score() == 650,"Bomb win did not preserve score, award completion or charge the next round's bomb");

    // Controlled layouts with original atlases: collect each effect, then resolve a second group.
    for (unsigned bonusType = 2; bonusType <= 10; ++bonusType) {
        auto bonusLevels = originalLevels;
        auto& bonusRound = bonusLevels.rounds[0];
        bonusRound.intervalParameter = 100;
        bonusRound.grid = {};
        bonusRound.grid.originY = 25;
        bonusRound.grid.lastRow = 1;
        bonusRound.grid.setEggTypeLimit(5);
        bonusRound.grid.cells[0] = 5;
        bonusRound.grid.cells[400] = bonusRound.grid.cells[401] = 1;
        bonusRound.grid.cells[600] = bonusRound.grid.cells[601] = 2;
        bonusRound.eggSequence.fill(20);
        bonusRound.eggSequence[0] = 1;
        bonusRound.eggSequence[1] = 2;
        bonusRound.eggSequence[2] = 3;
        bonusRound.extraSequence.fill(0);
        bonusRound.extraSequence[0] = std::uint8_t(bonusType);
        auto bonusBoard = settledBoard(renderer.get(),7,resources,std::move(bonusLevels),1,24690);
        RecordedAudio bonusAudio; bonusBoard.setAudio(&bonusAudio);
        expect(bonusBoard.loadedBonus() == bonusType,"Supported timed bonus queue entry did not load");
        bonusBoard.handleEvent(pointer(SDL_MOUSEMOTION,400,0),true);
        bonusBoard.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,400,0),true);
        for (unsigned i = 0; i < 200 && bonusBoard.shotInFlight(); ++i) { bonusBoard.update(); }
        expect(bonusBoard.score() == 10 && bonusBoard.bonuses().collections().size() == 1 &&
            bonusBoard.bonuses().collections()[0].type == bonusType && bonusBoard.bonuses().mask() == 0,
            "Timed bonus affected its collecting match or lost its icon type");
        expect(std::count(bonusAudio.sounds.begin(),bonusAudio.sounds.end(),"popbonus") == 1 &&
            std::count(bonusAudio.sounds.begin(),bonusAudio.sounds.end(),"scoremultiplier") == 0,"Pickup sound or delayed point sound timing differs");
        for (unsigned i = 0; i < 19; ++i) { bonusBoard.update(); }
        expect(bonusBoard.score() == 10 && bonusBoard.bonuses().mask() == 0,
            "Bonus acted on arrival instead of the next active update");
        if (bonusType >= 8) {
            bonusBoard.draw();
            const auto pickupName = "stomped-point-pickup-"+std::to_string(bonusType)+".bmp";
            expect(SDL_SaveBMP(surface.get(),(parent / pickupName).u8string().c_str()) == 0,SDL_GetError());
        }
        bonusBoard.update();
        constexpr unsigned pointAwards[] = {20,50,70};
        expect(std::count(bonusAudio.sounds.begin(),bonusAudio.sounds.end(),"scoremultiplier") == (bonusType >= 8 ? 1 : 0),
            "Point-bonus sound did not coincide with its scoring update");
        const unsigned pickupAward = bonusType >= 8 ? pointAwards[bonusType-8] : 0;
        expect(bonusBoard.score() == 10+pickupAward,"Point pickup used the wrong award or difficulty rounding");
        const unsigned expectedMask = bonusType < 8 ? 1u<<(bonusType-1) : 0;
        expect(bonusBoard.bonuses().mask() == expectedMask && !bonusBoard.aimHint(),
            "Arrived bonus did not set its own flag or incorrectly enabled AimX");
        expect(bonusBoard.debris().stars.size() == (bonusType >= 8 ? 40u : 0u),
            "Point pickup did not emit exactly forty stars at its first active update");
        if (bonusType == 6 || bonusType == 7) {
            const auto cells = bonusBoard.grid().cells;
            for (unsigned i = 0; i < 15; ++i) { bonusBoard.update(); }
            expect(bonusBoard.grid().cells == cells && bonusBoard.grid().originY == 25 &&
                bonusBoard.bonuses().active(bonusType),"Width bonus altered Stomped grid geometry");
            bonusBoard.draw();
            const auto widthName = "stomped-width-"+std::to_string(bonusType)+".bmp";
            expect(SDL_SaveBMP(surface.get(),(parent / widthName).u8string().c_str()) == 0,SDL_GetError());
        }
        bonusBoard.handleEvent(pointer(SDL_MOUSEMOTION,461,0),true);
        bonusBoard.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,461,0),true);
        for (unsigned i = 0; i < 200 && bonusBoard.shotInFlight(); ++i) { bonusBoard.update(); }
        expect(bonusBoard.lastResolution().matched.size() == 3 && bonusBoard.score() == 10+pickupAward+(bonusType <= 4 ? 10*bonusType : 10),
            "Timed bonus produced the wrong score for the next SDL-driven blue triple");
        if (bonusType <= 4) {
            expect(bonusBoard.debris().stars.size() == 120,"Multiplier did not emit forty stars per destroyed egg");
            bool found = false;
            for (const auto& popup : bonusBoard.scorePopups()) {
                if (popup.text == "+10x"+std::to_string(bonusType)) { found = true; }
            }
            expect(found,"Multiplier score popup showed the final total instead of its original factors");
            for (unsigned i = 0; i < 20; ++i) { bonusBoard.update(); }
            bonusBoard.draw();
            const auto particlesName = "stomped-multiplier-particles-"+std::to_string(bonusType)+".bmp";
            expect(SDL_SaveBMP(surface.get(),(parent / particlesName).u8string().c_str()) == 0,SDL_GetError());
        }
        if (bonusType == 5) {
            expect(bonusBoard.grid().originY < 25 && !bonusBoard.pressure().lost(),
                "Collected raise did not move the SDL field upward");
            for (unsigned i = 0; i < 15 && !bonusBoard.bonuses().effects()[0].visible; ++i) { bonusBoard.update(); }
        }
        bonusBoard.draw();
        const auto captureName = bonusType == 5 ? std::string("stomped-raise.bmp") :
            (bonusType <= 4 ? "stomped-multiplier-" : "stomped-bonus-")+std::to_string(bonusType)+".bmp";
        expect(SDL_SaveBMP(surface.get(),(parent / captureName).u8string().c_str()) == 0,SDL_GetError());
        for (unsigned i = 0; i < 3001; ++i) { bonusBoard.update(); }
        expect(bonusBoard.bonuses().mask() == 0,"Timed bonus remained active after its original duration");
        if (bonusType == 5) {
            expect(std::abs(bonusBoard.grid().originY+7.5f) < 0.001f && bonusBoard.score() == 20,
                "Raise did not stop after 400 movement steps or incorrectly multiplied score");
            const float finalY = bonusBoard.grid().originY;
            bonusBoard.update();
            expect(bonusBoard.grid().originY == finalY,"Expired raise kept moving the SDL field");
        }
    }

    // The fired egg is collected first: point-before-x2 and x2-before-point differ this tick.
    for (bool multiplierFirst : {true,false}) {
        auto orderedLevels = originalLevels;
        auto& orderedRound = orderedLevels.rounds[0];
        orderedRound.intervalParameter = 100;
        orderedRound.grid = {};
        orderedRound.grid.originY = 25;
        orderedRound.grid.lastRow = 1;
        orderedRound.grid.setEggTypeLimit(5);
        orderedRound.grid.cells[0] = 5;
        orderedRound.grid.cells[400] = 1u | ((multiplierFirst ? 8u : 2u)<<9);
        orderedRound.grid.cells[401] = 1;
        orderedRound.grid.cells[600] = orderedRound.grid.cells[601] = 2;
        orderedRound.eggSequence.fill(20);
        orderedRound.eggSequence[0] = 1;
        orderedRound.eggSequence[1] = 2;
        orderedRound.extraSequence.fill(0);
        orderedRound.extraSequence[0] = multiplierFirst ? 2 : 8;
        auto ordered = settledBoard(renderer.get(),7,resources,std::move(orderedLevels),1,24690);
        ordered.handleEvent(pointer(SDL_MOUSEMOTION,400,0),true);
        ordered.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,400,0),true);
        for (unsigned i = 0; i < 200 && ordered.shotInFlight(); ++i) { ordered.update(); }
        expect(ordered.score() == 10 && ordered.bonuses().collections().size() == 2,
            "Mixed bonus triple did not collect both pickups before their awards");
        for (unsigned i = 0; i < 20; ++i) { ordered.update(); }
        expect(ordered.bonuses().mask() == 2 && ordered.score() == (multiplierFirst ? 50 : 30),
            "SDL mixed pickups ignored partial multiplier flags or the original collection order");
        ordered.update();
        expect(ordered.score() == (multiplierFirst ? 50 : 30),"SDL point pickup was awarded twice");
    }

    // Keep an unsafe column attached while a separate red triple grants the raise effect.
    auto raiseLevels = originalLevels;
    auto& raiseRound = raiseLevels.rounds[0];
    raiseRound.intervalParameter = 100;
    raiseRound.grid = {};
    raiseRound.grid.originY = 39;
    raiseRound.grid.lastRow = 12;
    raiseRound.grid.setEggTypeLimit(3);
    for (unsigned row = 0; row <= 12; ++row) { raiseRound.grid.cells[row] = 2; }
    raiseRound.grid.cells[400] = raiseRound.grid.cells[401] = 1;
    raiseRound.eggSequence.fill(20);
    raiseRound.eggSequence[0] = 1;
    raiseRound.eggSequence[1] = 3;
    raiseRound.extraSequence.fill(0);
    raiseRound.extraSequence[0] = 5;
    auto raisedWarning = settledBoard(renderer.get(),7,resources,std::move(raiseLevels),1,24690);
    raisedWarning.handleEvent(pointer(SDL_MOUSEMOTION,400,0),true);
    raisedWarning.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,400,0),true);
    for (unsigned i = 0; i < 200 && raisedWarning.shotInFlight(); ++i) { raisedWarning.update(); }
    for (unsigned i = 0; i < 350; ++i) { raisedWarning.update(); }
    expect(raisedWarning.bonuses().active(5) && raisedWarning.pressure().dangerTicks() > 325 &&
        !raisedWarning.pressure().lost() && raisedWarning.grid().originY < 39,
        "Active SDL raise failed to protect an unsafe grid beyond the normal loss deadline");
    for (unsigned i = 0; i < 100; ++i) { raisedWarning.update(); }
    expect(!raisedWarning.bonuses().active(5) && raisedWarning.pressure().lost() && !raisedWarning.clearingRound(),
        "Expired SDL raise permanently suppressed loss on a grid that remained unsafe");

    // The warning follows remaining shots, separately from the slowly easing meter.
    auto warningLevels = originalLevels;
    auto& warningRound = warningLevels.rounds[0];
    warningRound.intervalParameter = 5;
    warningRound.grid = {};
    warningRound.grid.originY = 25; warningRound.grid.setEggTypeLimit(5);
    warningRound.grid.cells[0] = 5;
    warningRound.eggSequence.fill(20); warningRound.extraSequence.fill(0);
    for (unsigned i = 0; i < 5; ++i) { warningRound.eggSequence[i] = std::uint8_t(i+1); }
    auto warningBoard = settledBoard(renderer.get(),7,resources,warningLevels,1,24690);
    const auto finishWarningShot = [&] {
        for (unsigned i = 0; i < 100 && !warningBoard.hasLoadedEgg(); ++i) { warningBoard.update(); }
        warningBoard.handleEvent(pointer(SDL_MOUSEMOTION,400,0),true);
        warningBoard.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,400,0),true);
        expect(warningBoard.shotInFlight(),"Warning fixture could not launch its next scripted shot");
        for (unsigned i = 0; i < 300 && warningBoard.shotInFlight(); ++i) { warningBoard.update(); }
        expect(!warningBoard.shotInFlight() && !warningBoard.clearingRound(),"Warning fixture shot did not complete normally");
    };
    warningBoard.update();
    finishWarningShot();
    expect(warningBoard.pressure().remaining() == 4 && !warningBoard.mamaWarning().alpha(4),"Four-shot interval showed a warning");
    finishWarningShot();
    expect(warningBoard.pressure().remaining() == 3 && warningBoard.mamaWarning().ticks() == 1 &&
        warningBoard.mamaWarning().alpha(3) == 2,"Shot completion did not advance the newly enabled warning on the same tick");
    warningBoard.update();
    expect(warningBoard.mamaWarning().alpha(3) == 255,"Warning did not reach its pulse maximum");
    warningBoard.draw();
    expect(SDL_RenderReadPixels(renderer.get(),nullptr,SDL_PIXELFORMAT_ARGB8888,
        boardPixels.data(),640*sizeof(std::uint32_t)) == 0,SDL_GetError());
    const auto glow = resources.load("images/thermoglow");
    unsigned glowPixels = 0;
    for (int y = 0; y < glow.height; ++y) {
        for (int x = 0; x < glow.width; ++x) {
            const auto pixel = glow.pixels[std::size_t(y*glow.width+x)];
            if ((pixel>>24) != 255) { continue; }
            const int px = 150+250+warningBoard.boardWidth()/2+7-45+x;
            expect((boardPixels[std::size_t((364+y)*640+px)]&0xffffff) == (pixel&0xffffff),
                "Thermoglow did not use its original masked pixels, position or foreground layer");
            ++glowPixels;
        }
    }
    expect(glowPixels > 0,"No opaque Thermoglow pixels verified");
    expect(SDL_SaveBMP(surface.get(),(parent / "stomped-mama-warning-full.bmp").u8string().c_str()) == 0,SDL_GetError());
    for (unsigned i = 0; i < 62; ++i) { warningBoard.update(); }
    expect(warningBoard.mamaWarning().ticks() == 63 && warningBoard.mamaWarning().alpha(3) == 128,"Warning did not fade to its midpoint");
    warningBoard.handleEvent(key(SDLK_ESCAPE),true);
    for (unsigned i = 0; i < 300; ++i) { warningBoard.update(); }
    expect(warningBoard.mamaWarning().ticks() == 63,"Pause advanced the warning pulse");
    warningBoard.draw();
    expect(SDL_RenderFlush(renderer.get()) == 0,SDL_GetError());
    expect(SDL_SaveBMP(surface.get(),(parent / "stomped-mama-warning-paused.bmp").u8string().c_str()) == 0,SDL_GetError());
    warningBoard.handleEvent(key(SDLK_ESCAPE),true);
    for (unsigned i = 0; i < 62; ++i) { warningBoard.update(); }
    expect(warningBoard.mamaWarning().alpha(3) == 2,"Warning did not finish its fade after resuming");
    warningBoard.draw();
    expect(SDL_RenderFlush(renderer.get()) == 0,SDL_GetError());
    expect(SDL_SaveBMP(surface.get(),(parent / "stomped-mama-warning-dim.bmp").u8string().c_str()) == 0,SDL_GetError());
    warningBoard.update();
    expect(warningBoard.mamaWarning().alpha(3) == 255,"Warning did not repeat after 125 active updates");
    finishWarningShot();
    expect(warningBoard.pressure().remaining() == 2 && warningBoard.mamaWarning().alpha(2),"Two-shot warning disappeared");
    finishWarningShot();
    expect(warningBoard.pressure().remaining() == 1 && warningBoard.mamaWarning().alpha(1),"Last-shot warning disappeared");
    finishWarningShot();
    expect(warningBoard.pressure().remaining() == 5 && warningBoard.pressure().meter() > 0 &&
        warningBoard.mamaWarning().ticks() == 2 && !warningBoard.mamaWarning().alpha(5),
        "Refilled interval retained glow because the meter had not yet drained");

    // Controlled pressure fixture: three distinct attachments, then the original 2-pixel descent.
    auto pressureLevels = originalLevels;
    auto& pressureRound = pressureLevels.rounds[0];
    pressureRound.intervalParameter = 3;
    pressureRound.grid = {};
    pressureRound.grid.originY = 25;
    pressureRound.grid.setEggTypeLimit(5);
    pressureRound.grid.cells[0] = 5;
    pressureRound.eggSequence.fill(20);
    pressureRound.extraSequence.fill(0);
    pressureRound.eggSequence[0] = 1;
    pressureRound.eggSequence[1] = 2;
    pressureRound.eggSequence[2] = 3;
    auto pressureBoard = settledBoard(renderer.get(),7,resources,pressureLevels,1,24690);
    pressureBoard.handleEvent(pointer(SDL_MOUSEMOTION,400,0),true);
    for (unsigned shot = 0; shot < 3; ++shot) {
        const int before = pressureBoard.pressure().remaining();
        pressureBoard.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,400,0),true);
        expect(pressureBoard.pressure().remaining() == before,"Pressure decremented on press instead of completed flight");
        for (unsigned i = 0; i < 200 && pressureBoard.shotInFlight(); ++i) { pressureBoard.update(); }
        expect(pressureBoard.pressure().remaining() == (shot == 2 ? 3 : 2-int(shot)),
            "Completed SDL shot did not advance the pressure countdown");
    }
    expect(pressureBoard.grid().originY == 27,"Threshold attachment did not start its two-pixel movement this tick");
    for (unsigned i = 0; i < 17; ++i) { pressureBoard.update(); }
    expect(pressureBoard.grid().originY == 59 && !pressureBoard.pressure().lost(),"SDL pressure fixture did not settle 34 pixels lower");
    pressureBoard.draw();
    expect(SDL_SaveBMP(surface.get(),(parent / "stomped-pressure.bmp").u8string().c_str()) == 0,SDL_GetError());

    // The warning permits a rescuing shot; clearing the low triple resets the cached danger next tick.
    auto rescueLevels = pressureLevels;
    auto& rescueGrid = rescueLevels.rounds[0].grid;
    rescueGrid.cells.fill(0);
    rescueGrid.cells[0] = 2;
    rescueGrid.cells[409] = rescueGrid.cells[410] = 1;
    rescueGrid.originY = 39;
    rescueGrid.lastRow = 10;
    auto rescue = settledBoard(renderer.get(),7,resources,rescueLevels,1,24690);
    const auto calmSteggy = resources.load("images/steggy");
    const auto scaredSteggy = resources.load("images/steggyterror");
    const auto expectSteggy = [&](const StompedBoardPreview& board, bool scared) {
        // Check a fully opaque pixel that distinguishes the original sprites.
        // Restrict it to the upper body, below the separate alert icon.
        for (int y = 10; y < 70; ++y) {
            for (int x = 0; x < 99; ++x) {
                const auto calm = calmSteggy.pixels[std::size_t(y*99+x)];
                const auto terror = scaredSteggy.pixels[std::size_t(y*99+x)];
                if ((calm >> 24) != 255 || (terror >> 24) != 255 || calm == terror) { continue; }
                const auto shake = board.fieldDrawOffset();
                SDL_Rect pixel{150+250+board.horizontalOffset()-176+x+shake.x,int(board.feeder().bodyOffset()+372.0)+y+shake.y,1,1};
                Uint32 actual = 0;
                expect(SDL_RenderReadPixels(renderer.get(),&pixel,SDL_PIXELFORMAT_ARGB8888,&actual,4) == 0,SDL_GetError());
                expect((actual & 0xffffff) == ((scared ? terror : calm) & 0xffffff),
                    "Steggy body did not select the original calm/terror sprite from grid danger");
                return;
            }
        }
        throw std::runtime_error("Original Steggy sprites have no opaque distinguishing sample");
    };
    rescue.draw(); expectSteggy(rescue,false);
    rescue.update();
    expect(rescue.pressure().dangerTicks() == 1 && rescue.feeder().alertVisible(),"Danger did not use the running actor alert phase");
    rescue.draw(); expectSteggy(rescue,true);
    expect(SDL_SaveBMP(surface.get(),(parent / "stomped-steggy-alert.bmp").u8string().c_str()) == 0,SDL_GetError());
    for (unsigned i = 1; i < 6; ++i) { rescue.update(); }
    expect(!rescue.feeder().alertVisible(),"Actor alert did not switch off independently of the 26-tick grid flash");
    rescue.draw(); expectSteggy(rescue,true);
    expect(SDL_SaveBMP(surface.get(),(parent / "stomped-steggy-terror.bmp").u8string().c_str()) == 0,SDL_GetError());
    for (unsigned i = 6; i < 20; ++i) { rescue.update(); }
    rescue.handleEvent(pointer(SDL_MOUSEMOTION,400,0),true);
    rescue.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,400,0),true);
    expect(rescue.shotInFlight(),"Warning state blocked a rescuing shot");
    for (unsigned i = 0; i < 200 && rescue.shotInFlight(); ++i) { rescue.update(); }
    rescue.update();
    expect(!rescue.pressure().lost() && rescue.pressure().dangerTicks() == 0 && rescue.grid().lastRow == 0,
        "Rescuing match did not clear the unsafe bottom and reset danger");
    rescue.draw(); expectSteggy(rescue,false);
    expect(rescue.fieldDrawOffset().x == 0 && rescue.fieldDrawOffset().y == 0,
        "Rescuing match did not stop danger shake");
    expect(SDL_SaveBMP(surface.get(),(parent / "stomped-steggy-rescued.bmp").u8string().c_str()) == 0,SDL_GetError());

    // With no rescue, the 326th unsafe tick begins crushing and ultimately fades Game Over.
    rescueLevels.rounds[0].grid.attachments = {{4,10}};
    rescueLevels.rounds[0].grid.cells[410] = 0x301; // Baby + bonus: crushing discards both.
    rescueLevels.rounds[0].grid.cells[509] = 0x1202;
    auto lost = settledBoard(renderer.get(),7,resources,std::move(rescueLevels),1,24690);
    for (unsigned i = 0; i < 325; ++i) { lost.update(); }
    expect(!lost.pressure().lost() && lost.pressure().dangerTicks() == 325,"SDL loss deadline fired too early");
    const auto lossWarningClock = lost.mamaWarning().ticks();
    lost.handleEvent(key(SDLK_ESCAPE),true);
    for (unsigned i = 0; i < 1000; ++i) { lost.update(); }
    expect(!lost.pressure().lost() && lost.pressure().dangerTicks() == 325 && lost.mamaWarning().ticks() == lossWarningClock,
        "Paused warning advanced to defeat");
    lost.handleEvent(key(SDLK_ESCAPE),true);
    lost.update();
    expect(lost.pressure().phase() == StompedPressure::Phase::Crushing,"SDL loss deadline did not begin crushing");
    expect(lost.mamaWarning().ticks() == lossWarningClock,"Crushing advanced the warning clock");
    lost.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,400,0),true);
    expect(!lost.shotInFlight(),"Loss state accepted another shot");
    expect(lost.dynamites().count() == 1 && lost.fallingDynamites() == 0,
        "Dynamite fell before the first destructive grid update");
    const auto dynamiteDrop = GridDynamites::world(*lost.dynamites().at({4,10}),lost.grid(),lost.boardWidth());
    const int firstCrushY = int(lost.grid().originY)+9*33+16;
    lost.update();
    expect(lost.dynamites().count() == 0 && lost.fallingDynamites() == 1 && lost.explosions() == 0,
        "Crushing did not drop its dynamite without an explosion");
    expect(lost.shellFragments() == 12 && lost.debris().yolks.size() == 3 && lost.debris().hatchlings.empty() &&
        lost.debris().whites.size() >= 6 && lost.debris().whites.size() <= 33 && lost.debris().stars.empty(),
        "Crushing did not emit four shells/yolk/splashes per egg or incorrectly hatched a baby");
    expect(lost.score() == 0 && lost.scorePopups().empty() && lost.bonuses().collections().empty() &&
        lost.grid().cell(4,10) == 0x200 && lost.grid().cell(5,9) == 0x1200,
        "Crushing awarded points, collected bonuses or erased preserved serialized bits");
    expect(lost.debris().yolks[0].y == firstCrushY && lost.debris().yolks[0].vy > 0 &&
        lost.debris().yolks[1].x-lost.debris().yolks[0].x == 33 &&
        lost.debris().yolks[2].y == firstCrushY+33,
        "Crush row/column creation order, center or birth update differs");
    expect(lost.debris().yolks[0].drawOrder < lost.debris().whites[0].drawOrder &&
        lost.debris().whites[0].drawOrder < lost.shellEffects()[0].drawOrder &&
        lost.shellEffects()[3].drawOrder < lost.debris().yolks[1].drawOrder &&
        lost.shellEffects()[7].drawOrder < lost.debris().yolks[2].drawOrder &&
        lost.shellEffects()[11].drawOrder < lost.fallingDynamiteEffects()[0].drawOrder,
        "Crush particle creation was grouped by type instead of preserving the native scene list");
    expect(lost.fallingDynamiteEffects()[0].y == dynamiteDrop.second &&
        lost.fallingDynamiteEffects()[0].vy == lost.fallingDynamiteEffects()[0].gravity,
        "Crushed dynamite did not receive exactly one stationary birth update");
    lost.draw();
    expect(SDL_SaveBMP(surface.get(),(parent / "stomped-crushing-first.bmp").u8string().c_str()) == 0,SDL_GetError());
    const auto pausedCrushY = lost.shellEffects()[0].y;
    const auto pausedYolkY = lost.debris().yolks[0].y;
    lost.handleEvent(key(SDLK_ESCAPE),true);
    for (unsigned i = 0; i < 500; ++i) { lost.update(); }
    expect(lost.fallingDynamites() == 1 && lost.shellEffects()[0].y == pausedCrushY &&
        lost.debris().yolks[0].y == pausedYolkY,"Pause advanced crushing particles or a falling dynamite");
    lost.handleEvent(key(SDLK_ESCAPE),true);
    for (unsigned i = 1; i < 160; ++i) {
        lost.update();
        if (i == 9) {
            lost.draw();
            expect(SDL_SaveBMP(surface.get(),(parent / "stomped-crushing-overlay.bmp").u8string().c_str()) == 0,SDL_GetError());
        }
    }
    expect(lost.fallingDynamites() == 0 && lost.shellFragments() == 0 && lost.debris().yolks.empty() &&
        lost.debris().whites.empty(),"Crushing particles survived after leaving the scene");
    expect(lost.pressure().phase() == StompedPressure::Phase::GameOver && lost.pressure().gameOverAlpha() == 255 &&
        !lost.clearingRound() && lost.roundIndex() == 0 && lost.score() == 0 && !lost.mamaWarning().alpha(lost.pressure().remaining()),
        "GameOver fade, round lock or non-scoring destruction differs");
    lost.draw();
    expect(SDL_SaveBMP(surface.get(),(parent / "stomped-game-over.bmp").u8string().c_str()) == 0,SDL_GetError());
    lost.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,60,170),true);
    lost.handleEvent(pointer(SDL_MOUSEBUTTONUP,60,170),true);
    expect(lost.takeNewGameRequest(),"Game Over blocked New Game");

    // A small geometry change unlocks input before the announcement finishes.
    auto shortArrivalLevels = originalLevels;
    auto& shortRound = shortArrivalLevels.rounds[1];
    shortRound.targetWidth = originalLevels.rounds[0].targetWidth+2;
    shortRound.horizontalOffset = 1;
    shortRound.grid = {};
    shortRound.grid.originY = 25; shortRound.grid.lastRow = 1;
    shortRound.grid.setEggTypeLimit(5);
    shortRound.grid.cells[400] = 5; shortRound.grid.cells[401] = 2;
    shortRound.eggSequence.fill(20); shortRound.extraSequence.fill(0);
    shortRound.eggSequence[0] = 4;
    auto shortArrival = settledBoard(renderer.get(),7,resources,shortArrivalLevels,1,24690);
    shortArrival.handleEvent(pointer(SDL_MOUSEMOTION,151,0),true);
    shortArrival.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,151,0),true);
    for (unsigned i = 0; i < 800 && shortArrival.roundIndex() == 0; ++i) { shortArrival.update(); }
    expect(shortArrival.enteringRound() && !shortArrival.changingCharge(),"Short geometry transition did not reuse the identical charge");
    shortArrival.handleEvent(pointer(SDL_MOUSEMOTION,401,0),true);
    for (unsigned i = 0; i < 50; ++i) { shortArrival.update(); }
    shortArrival.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,401,0),true);
    expect(!shortArrival.shotInFlight(),"Short geometry transition unlocked before its settling tail");
    shortArrival.update(); // Two moving ticks + 49 settling ticks.
    expect(shortArrival.enteringRound() && shortArrival.boardWidth() == shortRound.targetWidth &&
        shortArrival.grid().originY == -80,"Geometry/reload gate did not finish before the title hold");
    shortArrival.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,401,0),true);
    expect(shortArrival.shotInFlight() && shortArrival.enteringRound(),"Ready geometry remained blocked by the title clock");
    const auto incomingCells = shortArrival.round().grid.cells;
    for (unsigned i = 0; i < 43 && shortArrival.shotInFlight(); ++i) { shortArrival.update(); }
    expect(!shortArrival.shotInFlight() && shortArrival.enteringRound() &&
        shortArrival.pressure().remaining() == shortArrival.roundInterval()-1 &&
        shortArrival.round().grid.cells == incomingCells,"Early shot on the next round froze, lost its pressure callback or changed source data");
    shortArrival.draw();
    expect(SDL_RenderFlush(renderer.get()) == 0,SDL_GetError());
    expect(SDL_SaveBMP(surface.get(),(parent / "stomped-round-arrival-early-impact.bmp").u8string().c_str()) == 0,SDL_GetError());

    // A longer geometry transition outlasts the title and still gates input.
    auto arrivalLevels = originalLevels;
    auto& arrivalRound = arrivalLevels.rounds[1];
    arrivalRound.targetWidth = 372;
    arrivalRound.horizontalOffset = 22;
    arrivalRound.eggSequence[0] = 4;
    arrivalRound.extraSequence[0] = 0;
    const unsigned geometryTicks = unsigned(arrivalRound.targetWidth-arrivalLevels.rounds[0].targetWidth);
    auto arrivalBoard = settledBoard(renderer.get(),7,resources,std::move(arrivalLevels),1,24690);
    arrivalBoard.handleEvent(pointer(SDL_MOUSEMOTION,151,0),true);
    arrivalBoard.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,151,0),true);
    for (unsigned i = 0; i < 200 && arrivalBoard.shotInFlight(); ++i) { arrivalBoard.update(); }
    arrivalBoard.update();
    for (unsigned i = 0; i < 500 && arrivalBoard.roundIndex() == 0; ++i) { arrivalBoard.update(); }
    expect(arrivalBoard.enteringRound() && !arrivalBoard.changingCharge() && arrivalBoard.loadedType() == 4,
        "Identical incoming type/bonus did not reuse the existing charge");
    arrivalBoard.handleEvent(pointer(SDL_MOUSEMOTION,400,420),true);
    expect(arrivalBoard.aimAngle() == 0,"Stationary-pointer fixture did not start at the old sling center");
    const auto oldHand = arrivalBoard.slingshotMotion().handFrame();
    for (unsigned i = 0; i < geometryTicks-1; ++i) { arrivalBoard.update(); }
    expect(arrivalBoard.aimAngle() == EggFlight::aimAngle(272,250,420) &&
        arrivalBoard.slingshotMotion().handFrame() != oldHand,"Moving sling center required a new mouse event to aim");
    expect(arrivalBoard.boardWidth() == 371 && arrivalBoard.horizontalOffset() == 22 && arrivalBoard.enteringRound(),
        "SDL arrival geometry did not approach width/offset one pixel per tick");
    arrivalBoard.update();
    expect(arrivalBoard.boardWidth() == 372 && arrivalBoard.enteringRound(),"Geometry settling tail was omitted");
    arrivalBoard.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,422,0),true);
    expect(!arrivalBoard.shotInFlight(),"Settling geometry accepted a shot");
    for (unsigned i = 0; i < 48; ++i) { arrivalBoard.update(); }
    expect(arrivalBoard.enteringRound(),"Geometry unlocked before its 49-tick tail ended");
    arrivalBoard.update();
    expect(!arrivalBoard.enteringRound() && arrivalBoard.grid().originY < 0 && arrivalBoard.boardWidth() == 372,
        "Arrival incorrectly waited for the whole grid descent before unlocking input");
    arrivalBoard.draw();
    expect(SDL_SaveBMP(surface.get(),(parent / "stomped-round-arrival-geometry.bmp").u8string().c_str()) == 0,SDL_GetError());
    arrivalBoard.handleEvent(pointer(SDL_MOUSEMOTION,422,0),true);
    arrivalBoard.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,422,0),true);
    expect(arrivalBoard.flyingEggs() == 1,"Input did not resume at the native geometry gate");

    // Copy only the assets needed by this flow into an isolated fixture directory.
    // Synthetic EGG files contain preview headers, not playable level bodies.
    TestDirectory customDirectory(parent);
    const auto writeResource = [&](const std::string& name, const std::string& bytes) {
        const auto path = customDirectory.path / std::filesystem::u8path(name);
        std::filesystem::create_directories(path.parent_path());
        std::ofstream output(path, std::ios::binary);
        output.write(bytes.data(), std::streamsize(bytes.size()));
        expect(bool(output), "Could not write isolated menu fixture");
    };
    for (const auto* name : {"properties/default.xml", "images/title.jpg", "images/greenbar.jpg",
        "images/sidebar.jpg", "images/introscreen.jpg", "images/sidebarbuttons.gif",
        "images/welcomescreen.gif", "images/_welcomescreen.gif", "images/wizardgraphics.jpg",
        "images/inchy-large.gif", "images/_inchy-large.gif", "images/inchy-large-mouth.gif",
        "images/inchysmallsheet.gif", "images/inchysmallmouthsheet.gif", "images/inchysmallblink.gif",
        "images/combotext.gif", "images/textballoons.gif",
        "images/_wizardgraphics.jpg", "images/whitefont.png", "images/whitefontsmall.png",
        "images/wizardfont.gif", "images/_wizardfont.gif", "images/tinyfont.gif", "images/_tinyfont.gif",
        "images/scorefont.gif", "images/_scorefont.gif", "images/announcefont.gif", "images/_announcefont.gif",
        "data/whitefont.txt", "data/whitefontsmall.txt", "data/wizardfont.txt", "data/tinyfont.txt",
        "data/announcefont.txt", "default.egg"}) {
        writeResource(name, resources.readText(name));
    }
    const auto writeSet = [&](const char* path, const std::string& name, unsigned mask, std::uint32_t color) {
        std::string bytes;
        const auto append = [&](std::uint32_t value) {
            for (unsigned shift = 0; shift < 32; shift += 8) { bytes.push_back(char((value >> shift) & 255)); }
        };
        append(std::uint32_t(name.size() + 1));
        bytes += name;
        bytes.push_back('\0');
        for (unsigned i = 0; i < 3; ++i) { append(mask & (1u << i) ? 0u : 0xffffffffu); }
        for (unsigned i = 0; i < 108 * 106; ++i) { append(color); }
        writeResource(path, bytes);
    };
    writeSet("stomped/easy.egg", "EASY TEST", 1, 0xff225588u);
    writeSet("stomped/hard.egg", "HARD TEST", 4, 0xff884422u);
    const ImageLoader customResources(customDirectory.path);
    TitlePreview custom(renderer.get(), 7, customResources, "properties/default.xml");
    for (unsigned step = 0; step < 16 && !custom.ready(); ++step) { custom.update(); }
    expect(custom.ready() && custom.stompedCount() == 3, "Custom sets were not discovered by the menu");
    const auto customClick = [&](int x, int y) {
        custom.handleEvent(pointer(SDL_MOUSEBUTTONDOWN, x, y), true);
        custom.handleEvent(pointer(SDL_MOUSEBUTTONUP, x, y), true);
        custom.update();
    };
    const auto customCapture = [&](const char* name) {
        custom.draw();
        expect(SDL_SaveBMP(surface.get(), (parent / name).u8string().c_str()) == 0, SDL_GetError());
    };
    customClick(320,450); customClick(480,430); customClick(400,210); customClick(480,430);
    expect(custom.menuPage() == IntroPage::StompedSets, "Multiple sets did not open the picker");
    customCapture("stomped-sets-preview.bmp");
    customClick(345,270);
    expect(custom.stompedSet() == 2 && custom.stompedResource() == "stomped/hard.egg",
        "Picker selected the wrong resource");
    customClick(480,430);
    expect(custom.menuPage() == IntroPage::Difficulty && custom.difficulty() == 3,
        "Custom difficulty mask was not applied to the menu");
    customCapture("stomped-limited-preview.bmp");
    customClick(400,190);
    expect(custom.difficulty() == 3, "Disabled Easy choice accepts input");
    customClick(480,430); // Deliberately header-only fixture; body loading must fail safely.
    expect(!custom.showingBoard() && custom.menuPage() == IntroPage::Difficulty,
        "A header-only custom set entered the board viewer");
    customClick(370,430);
    expect(custom.menuPage() == IntroPage::StompedSets && custom.stompedSet() == 2,
        "Back lost the custom set selection");
    std::filesystem::remove(customDirectory.path / "default.egg");
    std::filesystem::remove(customDirectory.path / "stomped/easy.egg");
    std::filesystem::remove(customDirectory.path / "stomped/hard.egg");
    const ImageLoader emptyResources(customDirectory.path);
    TitlePreview empty(renderer.get(), 7, emptyResources, "properties/default.xml");
    for (unsigned step = 0; step < 16 && !empty.ready(); ++step) { empty.update(); }
    const auto emptyClick = [&](int x, int y) {
        empty.handleEvent(pointer(SDL_MOUSEBUTTONDOWN, x, y), true);
        empty.handleEvent(pointer(SDL_MOUSEBUTTONUP, x, y), true);
        empty.update();
    };
    emptyClick(320,450); emptyClick(480,430); emptyClick(400,210); emptyClick(480,430);
    expect(empty.menuPage() == IntroPage::StompedSets && empty.stompedCount() == 0,
        "Missing sets do not open the empty catalog page");
    empty.draw();
    expect(SDL_SaveBMP(surface.get(), (parent / "stomped-empty-preview.bmp").u8string().c_str()) == 0,
        SDL_GetError());
    emptyClick(480,430);
    expect(empty.menuPage() == IntroPage::StompedSets, "Empty catalog's Next control is active");
    emptyClick(370,430); emptyClick(370,430); emptyClick(400,270); emptyClick(480,430);
    expect(empty.menuPage() == IntroPage::SavedGames && empty.saves().entries.empty() && empty.selectedSave() == -1,
        "Missing saves did not open the empty Continue page");
    emptyClick(480,430); empty.draw();
    expect(!empty.showingBoard() && empty.menuPage() == IntroPage::SavedGames,"Empty Continue accepted Let's Play");
    expect(SDL_SaveBMP(surface.get(),(parent/"saved-games-empty-preview.bmp").u8string().c_str()) == 0,SDL_GetError());

    // Header-only SAVs are enough for the picker; none may be published as gameplay.
    std::string header = "Stomped Puzzle"; header.resize(20,0); header += "Fixture"; header.resize(40,0);
    header.resize(NativeSaveHeader::byteSize,0);
    for (unsigned i = 0; i < 8; ++i) { writeResource("slot"+std::to_string(i)+".sav",i == 0 ? "bad" : header); }
    const auto badPortFile = customDirectory.path/"bad-port.dsv";
    { std::ofstream out(badPortFile,std::ios::binary); out << "bad"; }
    const ImageLoader damagedResources(customDirectory.path);
    TitlePreview damagedBrowser(renderer.get(),7,damagedResources,"properties/default.xml",{}, {}, {}, {},badPortFile);
    for (unsigned i = 0; i < 16 && !damagedBrowser.ready(); ++i) { damagedBrowser.update(); }
    const auto damagedClick = [&](int x, int y) {
        damagedBrowser.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,x,y),true);
        damagedBrowser.handleEvent(pointer(SDL_MOUSEBUTTONUP,x,y),true); damagedBrowser.update();
    };
    damagedClick(320,450); damagedClick(400,270); damagedClick(480,430);
    expect(damagedBrowser.saves().entries.size() == 9 && damagedBrowser.selectedSave() == 8,
        "Eight originals and the port entry were not kept separate");
    damagedBrowser.draw();
    expect(SDL_SaveBMP(surface.get(),(parent/"saved-games-nine-preview.bmp").u8string().c_str()) == 0,SDL_GetError());
    for (const int index : {0,2,7,8}) {
        damagedClick(380+(index%3)*90,175+(index/3)*90); damagedClick(480,430);
        expect(!damagedBrowser.showingBoard() && damagedBrowser.selectedSave() == index && damagedBrowser.menuPage() == IntroPage::SavedGames,
            "A bad header/body/port file loaded a fallback or discarded the selected slot");
    }
    damagedClick(370,430);
    expect(damagedBrowser.menuPage() == IntroPage::Main,"A failed load prevented Back");
    click(75,430);
    const auto finalYes = title.exitConfirmation()->yesBounds();
    title.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,finalYes.x+20,finalYes.y+16),true);
    title.update();
    expect(!title.quitRequested(),"Yes quit before release");
    title.handleEvent(pointer(SDL_MOUSEBUTTONUP,finalYes.x+20,finalYes.y+16),true);
    expect(!title.quitRequested(),"Yes quit inside the button callback");
    title.update();
    expect(title.quitRequested(),"Yes did not request the application shutdown in Update");
    title.handleEvent(key(SDLK_ESCAPE),true); title.update();
    expect(title.quitRequested(),"Confirmed shutdown was not sticky");
    std::cout << "Original title drawing captured to " << imagePath.u8string() << '\n';
}
} // namespace

int main(int argc, char** argv)
{
    SDL_SetMainReady();
    if (SDL_Init(0) != 0) { std::cerr << SDL_GetError() << '\n'; return 1; }
    int result = 1;
    try {
        const bool phaseOnly = argc == 5 && std::string(argv[4]) == "--phase-export-only";
        const bool fieldOnly = argc == 5 && std::string(argv[4]) == "--field-draw-only";
        const bool optionsOnly = argc == 5 && std::string(argv[4]) == "--options-only";
        const bool recoilOnly = argc == 5 && std::string(argv[4]) == "--recoil-only";
        const bool replayOnly = argc == 5 && std::string(argv[4]) == "--replay-only";
        const bool tankOnly = argc == 5 && std::string(argv[4]) == "--tank-audio-only";
        const bool skipPhaseTraces = argc == 5 && std::string(argv[4]) == "--skip-phase-traces";
        expect(argc == 3 || argc == 4 || phaseOnly || fieldOnly || optionsOnly || recoilOnly || replayOnly || tankOnly || skipPhaseTraces, "Expected fixture source, temporary directory and optional original data");
        if (phaseOnly || skipPhaseTraces) { writePhaseTraces = false; }
        if (phaseOnly || fieldOnly || optionsOnly || recoilOnly || replayOnly || tankOnly) {
            // Focused draw or phase checks, without the broad app scenarios
            // and expensive regeneration of phase reference CSVs.
            writePhaseTraces = false;
            std::unique_ptr<SDL_Surface,decltype(&SDL_FreeSurface)> surface(SDL_CreateRGBSurfaceWithFormat(0,640,480,32,SDL_PIXELFORMAT_ARGB8888),SDL_FreeSurface);
            expect(bool(surface),SDL_GetError());
            std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)> renderer(SDL_CreateSoftwareRenderer(surface.get()),SDL_DestroyRenderer);
            expect(bool(renderer),SDL_GetError());
            const ImageLoader resources(std::filesystem::u8path(argv[3]));
            if (replayOnly) { testReplayRecoil(renderer.get(),resources,std::filesystem::u8path(argv[2])); }
            else if(tankOnly) { testTankVoices(renderer.get(),resources,StompedLevels::load(resources,"default.egg")); }
            else if (optionsOnly) { testExtendedOptions(renderer.get(),resources,std::filesystem::u8path(argv[2])); }
            else for (const auto* name : {"slot2.sav","slot4.sav"}) {
                const auto save = NativeStompedSave::parse(resources.readBinary(name,32*1024*1024));
                if (recoilOnly) { testNativeTerminalExport(renderer.get(),resources,save,std::filesystem::u8path(argv[2])); continue; }
                if (fieldOnly) { testFieldShake(renderer.get(),resources,save,std::filesystem::u8path(argv[2])); continue; }
                testNativeTransitions(renderer.get(),resources,save,std::filesystem::u8path(argv[2]));
                testNativeImpulseAndAlert(renderer.get(),resources,save,std::filesystem::u8path(argv[2]));
                testNativeChargeFlashAndLoss(renderer.get(),resources,save,std::filesystem::u8path(argv[2]));
                testNativeTerminalExport(renderer.get(),resources,save,std::filesystem::u8path(argv[2]));
            }
        } else {
            testInput();
            testDrawing(std::filesystem::u8path(argv[1]), std::filesystem::u8path(argv[2]));
        }
        if (argc >= 4 && !phaseOnly && !fieldOnly && !optionsOnly && !recoilOnly && !replayOnly && !tankOnly) {
            originalTitleCapture(std::filesystem::u8path(argv[3]), std::filesystem::u8path(argv[2]));
        }
        std::cout << (fieldOnly ? "Field draw, translation, pixels, RNG and reload checks passed\n" : phaseOnly ? "Native phase export, time/input gates, pixels and continuation checks passed\n" :
            "UI input, hyperlink layout and SDL drawing checks passed\n");
        result = 0;
    } catch (const std::exception& error) { std::cerr << error.what() << '\n'; }
    SDL_Quit();
    return result;
}
