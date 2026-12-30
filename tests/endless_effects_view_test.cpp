#include "endless_view.h"
#include <iostream>
#include <memory>
#include <stdexcept>

namespace {
void expect(bool v, const char* message) { if (!v) { throw std::runtime_error(message); } }
using Pixels = std::vector<std::uint32_t>;
void clearEffects(EndlessRuntime& game)
{
    // Controlled copies of a live impact supply a visual overlap regression.
    // These are non-const test objects; production getters remain read-only.
    const_cast<EggDebris&>(game.debris()) = {};
    const_cast<std::vector<EggExplosion>&>(game.explosions()).clear();
    const_cast<std::vector<EggShellFragment>&>(game.shells()).clear();
    const_cast<std::vector<FallingDynamite>&>(game.fallingDynamites()).clear();
    const_cast<std::vector<FallingEgg>&>(game.fallingEggs()).clear();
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
        EndlessRuntime game(1,12345,true); game.clearScriptedGrid();
        game.editMotion().setReady(true); game.editField().grid.originY = -11;
        game.editField().descent.setRate(0); game.setGates({});
        for (int row = 0; row <= 4; ++row) { for (int col = 3; col <= 5; ++col) { game.placeScriptedEgg({col,row},3); } }
        game.setScriptedHatch({4,3},100000000);
        game.shots().reset(QueuedEgg{3,0},QueuedEgg{2,0}); game.aim(250,40);
        expect(bool(game.click().flightId),"Marked demonstration did not fire");
        unsigned tick = 0;
        for (; tick < 200 && game.debris().hatchlings.empty(); ++tick) { game.update(); }
        expect(tick > 10 && tick < 200 && game.debris().hatchlings.size() == 1 && !game.debris().whites.empty(),
            "Real marked match did not produce native baby/white effects");
        for (int i = 0; i < 8; ++i) { game.update(); }
        expect(game.debris().hatchlings.size() == 1,"Baby disappeared before the held sprite check");
        EndlessView view(renderer.get(),resources);
        const SDL_Rect incoming{10,15,620,450};
        const auto capture = [&](EndlessRuntime& runtime) {
            SDL_RenderSetClipRect(renderer.get(),nullptr); SDL_SetRenderDrawColor(renderer.get(),24,28,32,255); SDL_RenderClear(renderer.get());
            SDL_RenderSetClipRect(renderer.get(),&incoming);
            const auto rng = runtime.randomPreview(); const auto ticks = runtime.ticks();
            const auto cells = runtime.field().grid.cells; const auto baby = runtime.debris().hatchlings;
            const auto shellCount = runtime.shells().size(), whiteCount = runtime.debris().whites.size();
            view.draw(runtime,250,40);
            expect(runtime.randomPreview() == rng && runtime.ticks() == ticks && runtime.field().grid.cells == cells &&
                runtime.shells().size() == shellCount && runtime.debris().whites.size() == whiteCount,"Effect Draw consumed RNG or simulation state");
            expect(runtime.debris().hatchlings.size() == baby.size(),"Effect Draw removed baby");
            for (std::size_t i = 0; i < baby.size(); ++i) { const auto& p = runtime.debris().hatchlings[i];
                expect(p.x == baby[i].x && p.y == baby[i].y && p.frame == baby[i].frame && p.hold == baby[i].hold &&
                    p.vy == baby[i].vy,"Effect Draw updated baby animation/physics"); }
            SDL_Rect after{}; SDL_RenderGetClipRect(renderer.get(),&after);
            expect(SDL_RenderIsClipEnabled(renderer.get()) && after.x == incoming.x && after.y == incoming.y &&
                after.w == incoming.w && after.h == incoming.h,"Effect Draw changed caller clip");
            Pixels pixels(640*480);
            expect(SDL_RenderReadPixels(renderer.get(),nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),640*4) == 0,SDL_GetError());
            return pixels;
        };
        const auto pixels = capture(game);
        auto* saved = SDL_CreateRGBSurfaceWithFormatFrom(const_cast<std::uint32_t*>(pixels.data()),640,480,32,640*4,SDL_PIXELFORMAT_ARGB8888);
        expect(saved != nullptr,SDL_GetError());
        const int result = SDL_SaveBMP(saved,(output/"endless-hatched-baby.bmp").u8string().c_str()); SDL_FreeSurface(saved); expect(result == 0,SDL_GetError());
        const auto atlas = resources.load("images/babysheet"); const auto& actualBaby = game.debris().hatchlings.front();
        unsigned visible = 0;
        for (int y = 0; y < 64; ++y) { for (int x = 0; x < 64; ++x) {
            const auto color = atlas.pixels[y*atlas.width+int(actualBaby.frame)*64+x];
            const int sx = 150+int(actualBaby.x)-32+x, sy = int(actualBaby.y)-32+y;
            if ((color>>24) == 255 && sx >= 150 && sx < 630 && sy >= 15 && sy < 465 && pixels[sy*640+sx] == color) { ++visible; }
        } }
        expect(visible > 100,"Native baby frame was not visible after the real impact");
        auto controlled = game; clearEffects(controlled);
        auto baby = actualBaby; baby.x = 250; baby.y = 220;
        auto white = game.debris().whites.front();
        // Put white's center over an opaque interior pixel of the current baby frame.
        bool located = false;
        for (int y = 10; y < 54 && !located; ++y) { for (int x = 10; x < 54; ++x) {
            if ((atlas.pixels[y*atlas.width+int(baby.frame)*64+x]>>24) == 255) {
                white.x = float(int(baby.x)-32+x); white.y = float(int(baby.y)-32+y); located = true; break;
            }
        } }
        expect(located,"Baby atlas has no opaque overlap interior");
        UiImage babyImage(renderer.get(),atlas), whiteImage(renderer.get(),resources.load("images/eggwhite"));
        Pixels first;
        for (bool babyFirst : {true,false}) {
            auto& debris = const_cast<EggDebris&>(controlled.debris());
            baby.drawOrder = babyFirst ? 1 : 2; white.drawOrder = babyFirst ? 2 : 1;
            debris.hatchlings = {baby}; debris.whites = {white};
            const auto got = capture(controlled);
            auto baseline = controlled; clearEffects(baseline); capture(baseline);
            {
                SdlUiGraphics field(renderer.get(),150,0);
                const auto drawBaby = [&] { field.DrawImage(babyImage.texture(),{int(baby.frame)*64,0,64,64},int(baby.x)-32,int(baby.y)-32); };
                const auto drawWhite = [&] { whiteImage.draw(field,int(white.x)-5,int(white.y)-5); };
                if (babyFirst) { drawBaby(); drawWhite(); } else { drawWhite(); drawBaby(); }
            }
            Pixels expected(640*480); expect(SDL_RenderReadPixels(renderer.get(),nullptr,SDL_PIXELFORMAT_ARGB8888,expected.data(),640*4) == 0,SDL_GetError());
            expect(got == expected,"Mixed baby/white insertion order differs from native scene list");
            if (babyFirst) { first = got; } else { expect(got != first,"Overlap test did not visibly distinguish insertion orders"); }
        }
        SDL_RenderSetClipRect(renderer.get(),nullptr);
        std::cout << "Endless real marked hit, visible baby frame, mixed particle order, caller clip and passive Draw passed\n";
        return 0;
    } catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
