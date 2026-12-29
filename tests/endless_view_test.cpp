#include "endless_view.h"
#include <iostream>
#include <memory>
#include <stdexcept>

namespace {
void expect(bool v, const char* message) { if (!v) { throw std::runtime_error(message); } }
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
        ImageLoader resources(std::filesystem::u8path(argv[1]));
        const auto output = std::filesystem::u8path(argv[2]); std::filesystem::create_directories(output);
        EndlessRuntime game; EndlessView view(renderer.get(),resources);
        const SDL_Rect incoming{10,15,620,450};
        const auto capture = [&](const char* name) {
            SDL_RenderSetClipRect(renderer.get(),nullptr); SDL_SetRenderDrawColor(renderer.get(),24,28,32,255); SDL_RenderClear(renderer.get());
            SDL_RenderSetClipRect(renderer.get(),&incoming);
            const auto before = game.randomPreview(); const auto ticks = game.ticks(); const auto cells = game.field().grid.cells;
            view.draw(game,250,0);
            expect(game.randomPreview() == before && game.ticks() == ticks && game.field().grid.cells == cells,"Draw advanced simulation or app MT");
            SDL_Rect after{}; SDL_RenderGetClipRect(renderer.get(),&after);
            expect(SDL_RenderIsClipEnabled(renderer.get()) && after.x == incoming.x && after.y == incoming.y &&
                after.w == incoming.w && after.h == incoming.h,"Endless Draw changed caller clip");
            std::vector<std::uint32_t> pixels(640*480);
            expect(SDL_RenderReadPixels(renderer.get(),nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),640*4) == 0,SDL_GetError());
            auto* image = SDL_CreateRGBSurfaceWithFormatFrom(pixels.data(),640,480,32,640*4,SDL_PIXELFORMAT_ARGB8888);
            expect(image != nullptr,SDL_GetError());
            const int result = SDL_SaveBMP(image,(output/name).u8string().c_str()); SDL_FreeSurface(image); expect(result == 0,SDL_GetError());
            SDL_RenderSetClipRect(renderer.get(),nullptr);
            return pixels;
        };
        const auto initial = capture("endless-entry.bmp");
        for (int tick = 0; tick < 200; ++tick) { game.update(); view.update(false); }
        const auto settled = capture("endless-ready.bmp"); unsigned changed = 0;
        for (int y = 0; y < 480; ++y) { for (int x = 0; x < 640; ++x) {
            if (x < 150) { expect(initial[y*640+x] == settled[y*640+x],"Endless field moved the sidebar"); }
            if (initial[y*640+x] != settled[y*640+x]) { ++changed; }
        } }
        expect(changed > 10000,"Entrance/Kroney did not visibly reach the field");
        game.aim(250,0); expect(bool(game.click().flightId),"Preview could not launch shot");
        for (int tick = 0; tick < 5; ++tick) { game.update(); view.update(false); }
        expect(!game.shots().flights().empty(),"Shot vanished before draw check"); capture("endless-shot.bmp");
        bool impact = false;
        for (int tick = 0; tick < 80; ++tick) { game.update(); view.update(false); impact = impact || !game.impacts().empty(); }
        expect(impact,"Rendered shot did not hit the actual field"); capture("endless-impact.bmp");
        game.setPaused(true); const auto tick = game.ticks(); game.update(); expect(game.ticks() == tick,"Paused preview advanced"); capture("endless-paused.bmp");
        std::cout << "Endless scene SDL layers, clip, sidebar, simulation/Draw separation, real shot and pause passed\n";
        return 0;
    } catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
