#include "endless_view.h"
#include "whirley.h"
#include <cmath>
#include <iostream>
#include <memory>
#include <stdexcept>

namespace {
void expect(bool v, const char* message) { if (!v) { throw std::runtime_error(message); } }
using Pixels = std::vector<std::uint32_t>;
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
        game.editField().grid.originY = -100; game.editField().descent.setRate(0); game.editMotion().setReady(true);
        game.setGates({}); game.shots().reset(std::nullopt,std::nullopt); expect(game.click().accepted,"Native empty click did not start Whirley's clock");
        game.editKroney().setDuration(0.05f);
        unsigned ticks = 0;
        while (game.whirleys().empty() && ticks++ < 250) { game.update(); }
        expect(ticks < 250 && game.whirleys().size() == 1,"Real Kroney elapsed event did not spawn Whirley");
        game.editKroney().setDuration(100000);
        while (game.whirleys().front().y() > 380 && ticks++ < 350) { game.update(); }
        expect(ticks < 350 && game.whirleys().front().y() < 400,"Real Whirley did not arrive in the visible field");
        EndlessView view(renderer.get(),resources);
        const SDL_Rect incoming{10,15,620,450};
        const auto capture = [&](EndlessRuntime& runtime) {
            SDL_RenderSetClipRect(renderer.get(),nullptr); SDL_SetRenderDrawColor(renderer.get(),24,28,32,255); SDL_RenderClear(renderer.get());
            SDL_RenderSetClipRect(renderer.get(),&incoming);
            const auto rng = runtime.randomPreview(); const auto tick = runtime.ticks(); const auto cells = runtime.field().grid.cells;
            const auto birds = runtime.whirleys();
            view.draw(runtime,250,450);
            expect(runtime.randomPreview() == rng && runtime.ticks() == tick && runtime.field().grid.cells == cells && runtime.whirleys().size() == birds.size(),"Whirley Draw changed simulation or RNG");
            for (std::size_t i = 0; i < birds.size(); ++i) { const auto& w = runtime.whirleys()[i];
                expect(w.x() == birds[i].x() && w.y() == birds[i].y() && w.frame() == birds[i].frame() && w.phase() == birds[i].phase(),"Whirley Draw updated animation"); }
            SDL_Rect after{}; SDL_RenderGetClipRect(renderer.get(),&after);
            expect(SDL_RenderIsClipEnabled(renderer.get()) && after.x == incoming.x && after.y == incoming.y && after.w == incoming.w && after.h == incoming.h,"Whirley Draw changed caller clip");
            Pixels pixels(640*480); expect(SDL_RenderReadPixels(renderer.get(),nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),640*4) == 0,SDL_GetError()); return pixels;
        };
        const auto save = [&](const char* name, const Pixels& pixels) {
            auto* image = SDL_CreateRGBSurfaceWithFormatFrom(const_cast<std::uint32_t*>(pixels.data()),640,480,32,640*4,SDL_PIXELFORMAT_ARGB8888);
            expect(image != nullptr,SDL_GetError()); const int result = SDL_SaveBMP(image,(output/name).u8string().c_str()); SDL_FreeSurface(image); expect(result == 0,SDL_GetError());
        };
        save("whirley-runtime-arrival.bmp",capture(game));
        // Fixed random draws make both direction banks testable through the
        // actual constructor/update model, rather than fabricated pose fields.
        UiImage sheet(renderer.get(),resources.load("images/whirleysheet")), eggs(renderer.get(),resources.load("images/eggsheet"));
        constexpr SDL_Point offsets[] = {{0,0},{-1,1},{-2,2},{-3,2},{-4,2},{-3,2},{-3,1},{-3,1},{-3,0},{-3,0},{-2,0},{-1,0}};
        for (bool left : {false,true}) {
            unsigned draws = 0;
            const auto next = [&]() -> std::uint32_t { ++draws; return draws == 2 ? 10 : draws == 3 ? (left ? 0 : 1) : 0; };
            auto bird = Whirley::spawn(250,153,1,4,next);
            for (int tick = 0; tick < 35; ++tick) { bird.update(250,153); }
            expect((bird.vx() < 0) == left && bird.phase() == Whirley::Phase::Flying,"Direction fixture did not reach native flying state");
            for (bool shot : {false,true}) {
                if (shot) {
                    const auto bounds = bird.collisionBounds();
                    expect(bird.probe((bounds.left+bounds.right)/2,(bounds.top+bounds.bottom)/2) == 8,"Whirley fixture could not be shot");
                    expect(bird.update(250,153).shot && bird.phase() == Whirley::Phase::Shot,"Shot phase did not remove the carried egg");
                }
                // Modifying a non-const test copy through its read-only view
                // keeps production runtime mutation APIs narrow.
                auto scene = game; const_cast<std::vector<Whirley>&>(scene.whirleys()) = {bird};
                const auto actual = capture(scene);
                auto baseline = scene; const_cast<std::vector<Whirley>&>(baseline.whirleys()).clear(); const auto blank = capture(baseline);
                { SdlUiGraphics field(renderer.get(),150,0); field.ClipRect(0,0,490,480);
                    const int frame = int(bird.frame()); const auto offset = offsets[frame];
                    if (!shot) {
                        const float x = float(left ? double(bird.x())+offset.x+8 : double(bird.x())-8-offset.x);
                        const float y = float(double(bird.y())+offset.y+38);
                        field.DrawImage(eggs.texture(),{int(bird.eggType()-1)*35,0,35,39},int(x)-17,int(y)-19);
                    }
                    const int index = frame+(left ? 0 : 12);
                    field.DrawImage(sheet.texture(),{index%6*60,index/6*60,60,60},int(bird.x())-30,int(bird.y())-30);
                }
                Pixels expected(640*480); expect(SDL_RenderReadPixels(renderer.get(),nullptr,SDL_PIXELFORMAT_ARGB8888,expected.data(),640*4) == 0,SDL_GetError());
                expect(actual == expected && actual != blank,"Whirley body/egg crop, center, bank or shot visibility differs");
                save(left ? (shot ? "whirley-left-shot.bmp" : "whirley-left-carry.bmp") : (shot ? "whirley-right-shot.bmp" : "whirley-right-carry.bmp"),actual);
            }
        }
        // Native Kroney warning resources are exercised from real clock
        // transitions, with no manufactured remaining/frame fields.
        auto warning = game; const_cast<std::vector<Whirley>&>(warning.whirleys()).clear();
        Kroney clock(10);
        for (int tick = 0; tick < 400; ++tick) { clock.update(false); }
        clock.setDuration(3.5f);
        while (clock.phase() == Kroney::Phase::Flip) { clock.update(false); }
        for (int tick = 0; tick < 100; ++tick) { clock.update(true); }
        expect(clock.ringingPose() && !clock.alertVisible(),"Warning fixture did not isolate the native 2.25..3 interval");
        warning.editKroney() = clock;
        const auto alarmPixels = capture(warning); save("whirley-kroney-warning.bmp",alarmPixels);
        const auto alarm = resources.load("images/whirleyalarm");
        const int rightEdge = warning.field().center+warning.field().width/2;
        const int alarmLeft = 150+rightEdge-59-50, alarmTop = int(float(double(clock.bodyY())-54.0))-50;
        unsigned seen = 0, eligible = 0;
        for (int y = 0; y < alarm.height; ++y) { for (int x = 0; x < alarm.width; ++x) {
            const auto color = alarm.pixels[y*alarm.width+x]; const int sx = alarmLeft+x, sy = alarmTop+y;
            if ((color>>24) < 254 || sx < 150 || sx >= 630 || sy < 15 || sy >= 465) { continue; }
            ++eligible;
            const auto actual = alarmPixels[sy*640+sx]; bool near = true;
            for (int shift : {0,8,16}) { if (std::abs(int((actual>>shift)&255)-int((color>>shift)&255)) > 2) { near = false; } }
            if (near) { ++seen; }
        } }
        // The real alarm mask has only 61 nearly opaque pixels. Require all
        // eligible pixels to match instead of inventing a larger coverage count.
        expect(eligible > 0 && seen == eligible,"Native Whirley warning image was not visible at Kroney's warning center");
        while (!clock.alertVisible()) { clock.update(true); }
        expect(!clock.ringingPose(),"Alert text fixture still contains ringing overlay");
        Pixels firstAlert;
        for (bool alternate : {false,true}) {
            clock.setAlternateAlarm43(alternate); warning.editKroney() = clock;
            const auto actual = capture(warning);
            if (!alternate) { firstAlert = actual; }
            else { expect(actual != firstAlert,"Alternate native alarm did not change its word sprite"); }
            save(alternate ? "whirley-kroney-alternate-alert.bmp" : "whirley-kroney-alert.bmp",actual);
        }
        SDL_RenderSetClipRect(renderer.get(),nullptr);
        std::cout << "Whirley real Kroney spawn, direction banks, carry/shot sprites, exact composition and passive clipped Draw passed\n"; return 0;
    } catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
