#include "endless_view.h"
#include <iostream>
#include <memory>
#include <stdexcept>

namespace {
void expect(bool v, const char* message) { if (!v) { throw std::runtime_error(message); } }
using Pixels = std::vector<std::uint32_t>;
void prepare(EndlessRuntime& game)
{
    game.clearScriptedGrid(); game.editMotion().setReady(true);
    game.editField().grid.originY = -11; game.editField().descent.setRate(0);
    game.editField().hatchPeriodTicks = 5000000;
    game.editKroney().setDuration(100000); game.setGates({});
    for (int row = 0; row <= 12; ++row) { game.placeScriptedEgg({2,row},1); }
    game.shots().reset(std::nullopt,std::nullopt);
    const auto request = game.click();
    expect(request.accepted && !request.flightId,"Empty accepted click did not start native danger clock");
}
}
int main(int argc, char** argv)
{
    try {
        expect(argc == 3,"Expected data directory and output directory");
        SDL_SetMainReady(); expect(SDL_Init(0) == 0,SDL_GetError());
        struct Quit { ~Quit() { SDL_Quit(); } } quit;
        std::unique_ptr<SDL_Surface,decltype(&SDL_FreeSurface)> surface(SDL_CreateRGBSurfaceWithFormat(0,640,480,32,SDL_PIXELFORMAT_ARGB8888),SDL_FreeSurface);
        expect(bool(surface),SDL_GetError());
        std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)> renderer(SDL_CreateSoftwareRenderer(surface.get()),SDL_DestroyRenderer);
        expect(bool(renderer),SDL_GetError());
        const ImageLoader resources(std::filesystem::u8path(argv[1]));
        const auto output = std::filesystem::u8path(argv[2]); std::filesystem::create_directories(output);
        EndlessRuntime tutor(1,12345,true), regular(1,12345,false); prepare(tutor); prepare(regular);
        expect(tutor.isTutorial() && !regular.isTutorial(),"Caption comparison lost its distinct native Tutorial flag");
        EndlessView tutorView(renderer.get(),resources), regularView(renderer.get(),resources);
        const SDL_Rect incoming{10,15,620,450};
        const auto capture = [&](EndlessView& view, EndlessRuntime& game) {
            SDL_RenderSetClipRect(renderer.get(),nullptr); SDL_SetRenderDrawColor(renderer.get(),24,28,32,255); SDL_RenderClear(renderer.get());
            SDL_RenderSetClipRect(renderer.get(),&incoming);
            const auto rng = game.randomPreview(); const auto ticks = game.ticks(), time = game.gameTime();
            const auto cells = game.field().grid.cells; const auto alpha = game.motion().gameOverAlpha();
            view.draw(game,250,0);
            expect(game.randomPreview() == rng && game.ticks() == ticks && game.gameTime() == time &&
                game.field().grid.cells == cells && game.motion().gameOverAlpha() == alpha,"Danger/loss Draw changed Update state or RNG");
            SDL_Rect after{}; SDL_RenderGetClipRect(renderer.get(),&after);
            expect(SDL_RenderIsClipEnabled(renderer.get()) && after.x == incoming.x && after.y == incoming.y &&
                after.w == incoming.w && after.h == incoming.h,"Danger/loss Draw changed caller clip");
            Pixels pixels(640*480); expect(SDL_RenderReadPixels(renderer.get(),nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),640*4) == 0,SDL_GetError());
            return pixels;
        };
        const auto save = [&](const char* name, const Pixels& pixels) {
            auto* image = SDL_CreateRGBSurfaceWithFormatFrom(const_cast<std::uint32_t*>(pixels.data()),640,480,32,640*4,SDL_PIXELFORMAT_ARGB8888);
            expect(image != nullptr,SDL_GetError()); const int result = SDL_SaveBMP(image,(output/name).u8string().c_str()); SDL_FreeSurface(image); expect(result == 0,SDL_GetError());
        };
        tutor.update(); regular.update();
        expect(tutor.dangerTicks() == 1 && tutor.flash(),"Natural danger did not begin its flash phase");
        const auto hidden = capture(tutorView,tutor); save("tutorial-danger-flash.bmp",hidden);
        // Tutor47 points at this exact existing sidebar widget. It is drawn
        // normally even though the native Tutorial callback deliberately does
        // not save. Match the no-mask lookup used by Stomped's constructor.
        {
            SDL_RenderSetClipRect(renderer.get(),nullptr); SDL_SetRenderDrawColor(renderer.get(),24,28,32,255); SDL_RenderClear(renderer.get());
            SDL_RenderSetClipRect(renderer.get(),&incoming);
            SdlUiGraphics screen(renderer.get());
            UiImage sidebar(renderer.get(),resources.load("images/sidebar")); sidebar.draw(screen,0,0);
            UiImage disk(renderer.get(),resources.load("images/pausebuttons",false));
            screen.DrawImage(disk.texture(),{100,0,25,24},32,285);
            Pixels reference(640*480); expect(SDL_RenderReadPixels(renderer.get(),nullptr,SDL_PIXELFORMAT_ARGB8888,reference.data(),640*4) == 0,SDL_GetError());
            for (int y = 285; y < 309; ++y) { for (int x = 32; x < 57; ++x) {
                expect(hidden[y*640+x] == reference[y*640+x],"Tutorial Save icon differs from the original sidebar crop/composition");
            } }
        }
        const auto cells = tutor.field().grid.cells;
        for (int tick = 0; tick < 25; ++tick) { tutor.update(); regular.update(); }
        expect(!tutor.flash() && tutor.field().grid.cells == cells,"Visibility fixture changed puzzle or failed to toggle flash");
        const auto visible = capture(tutorView,tutor); save("tutorial-danger-visible.bmp",visible);
        // Native warning cutoff hides row12 (centerY385), whereas row11 is
        // exactly352. This area lies to the right of Steggy's body and outside
        // the sling/Tank; the fixed rope covers only part of its lower edge.
        unsigned changed = 0;
        for (int y = 367; y < 385; ++y) { for (int x = 330; x < 345; ++x) {
            if (hidden[y*640+x] != visible[y*640+x]) { ++changed; }
        } }
        expect(changed > 20,"Actual danger flash did not hide the low egg at the warning cutoff");
        unsigned updates = 0;
        while (tutor.motion().gameOverAlpha() <= 60 && updates++ < 700) { tutor.update(); regular.update(); }
        expect(updates < 700 && tutor.motion().phase() == EndlessMotion::Phase::GameOver && tutor.motion().gameOverAlpha() > 50,
            "Natural danger/crushing did not reach Tutor45's real alpha predicate");
        expect(regular.motion().phase() == tutor.motion().phase() && regular.motion().gameOverAlpha() == tutor.motion().gameOverAlpha() &&
            regular.field().grid.cells == tutor.field().grid.cells && regular.field().grid.originY == tutor.field().grid.originY,
            "Normalized comparison worlds diverged before GameOver");
        // Normalize the explicit native per-Draw recoil clock, without ticking
        // either simulation, so caption coordinates are fixed for comparison.
        for (int draw = 0; draw < 8; ++draw) { tutor.takeDrawRecoil(); regular.takeDrawRecoil(); }
        const auto tutorialPixels = capture(tutorView,tutor); save("tutorial-loss-no-caption.bmp",tutorialPixels);
        const auto ordinaryPixels = capture(regularView,regular); save("endless-loss-caption.bmp",ordinaryPixels);
        capture(tutorView,tutor);
        UiImage caption(renderer.get(),resources.load("images/gameover"));
        InchyIntroView nativeInchy(renderer.get(),resources);
        { SdlUiGraphics field(renderer.get(),150,0); field.ClipRect(0,0,490,480);
            // Ordinary Endless now owns the native game+324 controller.
            // Tutor suppresses it; the outer GameOver label follows it.
            nativeInchy.draw(field,40,60,InchyIntroKind::GameOver,regular.gameOverTicks());
            const int x = 250-caption.bounds().w/2, y = 240-caption.bounds().h/2;
            const auto alpha = Uint8(tutor.motion().gameOverAlpha());
            caption.drawRegion(field,caption.bounds(),x+3,y+3,{0,0,0,alpha}); caption.drawRegion(field,caption.bounds(),x,y,{255,255,255,alpha});
        }
        Pixels expected(640*480); expect(SDL_RenderReadPixels(renderer.get(),nullptr,SDL_PIXELFORMAT_ARGB8888,expected.data(),640*4) == 0,SDL_GetError());
        unsigned captionPixels = 0;
        for (int y = 175; y < 305; ++y) { for (int x = 200; x < 620; ++x) {
            expect(ordinaryPixels[y*640+x] == expected[y*640+x],"Endless caption geometry/composition or Tutorial suppression differs");
            if (ordinaryPixels[y*640+x] != tutorialPixels[y*640+x]) { ++captionPixels; }
        } }
        expect(captionPixels > 100,"Caption suppression comparison had insufficient visible coverage");
        SDL_RenderSetClipRect(renderer.get(),nullptr);
        std::cout << "Tutorial actual danger flash, natural crushing/alpha, native caption suppression and passive clipped Draw passed\n"; return 0;
    } catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
