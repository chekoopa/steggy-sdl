#include "fossil_view.h"
#include <iostream>
#include <memory>
#include <stdexcept>

namespace {
void expect(bool value,const char* message) { if (!value) { throw std::runtime_error(message); } }
using Pixels=std::vector<std::uint32_t>;
void outlineFixture()
{
    Image source{25,25,Pixels(625,0)}; source.pixels[12*25+12]=0xffffffffu;
    const auto outline=makeFossilFragmentOutline(source,{255,192,192,255});
    const auto at=[&](int distance) { return outline.pixels[std::size_t(12*25+12+distance)]; };
    expect(at(1)==0xffffc0c0u && at(0)==0xe0ffc0c0u && at(2)==0xe0ffc0c0u,
        "Native fossil outline edge or copied-pass inward expansion differs");
    expect((at(8)>>24)==38 && (at(9)>>24)==7 && at(10)==0,
        "Native eight-pass integer outline falloff differs");
    expect(outline.pixels[std::size_t(13*25+13)]==at(2),"Outline used diagonal adjacency instead of four neighbors");
}
}
int main(int argc,char** argv)
{
    try {
        expect(argc==3,"Expected data directory and output directory"); outlineFixture();
        SDL_SetMainReady(); expect(SDL_Init(0)==0,SDL_GetError());
        struct Quit { ~Quit() { SDL_Quit(); } } quit;
        std::unique_ptr<SDL_Surface,decltype(&SDL_FreeSurface)> surface(
            SDL_CreateRGBSurfaceWithFormat(0,640,480,32,SDL_PIXELFORMAT_ARGB8888),SDL_FreeSurface);
        expect(bool(surface),SDL_GetError());
        std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)> renderer(SDL_CreateSoftwareRenderer(surface.get()),SDL_DestroyRenderer);
        expect(bool(renderer),SDL_GetError());
        const ImageLoader resources(std::filesystem::u8path(argv[1]));
        const auto output=std::filesystem::u8path(argv[2]); std::filesystem::create_directories(output);
        const SDL_Rect incoming{7,9,626,463};
        for (const auto mode:{FossilMode::Strategic,FossilMode::Panic}) {
            const auto config=initialFossilRound(mode);
            const auto images=loadFossilFragmentImages(resources,config);
            FossilRuntime game(config,images.footprint,12345,true);
            FossilView view(renderer.get(),resources,config);
            const auto capture=[&](const char* name) {
                SDL_RenderSetClipRect(renderer.get(),nullptr); SDL_SetRenderDrawColor(renderer.get(),24,28,32,255); SDL_RenderClear(renderer.get());
                SDL_RenderSetClipRect(renderer.get(),&incoming);
                const auto random=game.randomPreview(); const auto ticks=game.ticks();
                const auto cells=game.field().grid.cells; const auto y=game.field().grid.originY;
                view.draw(game,250,0);
                expect(random==game.randomPreview() && ticks==game.ticks() && cells==game.field().grid.cells && y==game.field().grid.originY,
                    "Idle Fossil Draw advanced RNG, simulation or grid geometry");
                SDL_Rect clip{}; SDL_RenderGetClipRect(renderer.get(),&clip);
                expect(SDL_RenderIsClipEnabled(renderer.get()) && clip.x==incoming.x && clip.y==incoming.y && clip.w==incoming.w && clip.h==incoming.h,
                    "Fossil full Draw did not restore caller clip");
                Pixels pixels(640*480);
                expect(SDL_RenderReadPixels(renderer.get(),nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),640*4)==0,SDL_GetError());
                if (name) {
                    auto* image=SDL_CreateRGBSurfaceWithFormatFrom(pixels.data(),640,480,32,640*4,SDL_PIXELFORMAT_ARGB8888);
                    expect(image!=nullptr,SDL_GetError()); const int result=SDL_SaveBMP(image,(output/name).u8string().c_str());
                    SDL_FreeSurface(image); expect(result==0,SDL_GetError());
                }
                return pixels;
            };
            const auto arrival=capture(mode==FossilMode::Strategic ? "fossil-full-strategic-entry.bmp" : "fossil-full-panic-entry.bmp");
            for (unsigned tick=0;tick<200;++tick) { game.update(); view.update(false); }
            expect(game.ready() && int(game.field().grid.originY)==0,"Fossil full view did not retain the native common entrance");
            const auto settled=capture(mode==FossilMode::Strategic ? "fossil-full-strategic-ready.bmp" : "fossil-full-panic-ready.bmp");
            expect(arrival!=settled && settled==capture(nullptr),"Fossil full Draw is not repeatable or entrance did not move pixels");
            auto& word=game.editField().grid.cells[std::size_t(config.fragmentCell.column*100+config.fragmentCell.row)];
            const auto previous=word; word&=0xffffff00u;
            const auto absent=capture(nullptr); unsigned changed=0;
            for (std::size_t i=0;i<settled.size();++i) { if (settled[i]!=absent[i]) { ++changed; } }
            expect(changed>3000,"Selected fossil and its pulsing native outline are absent from the full field");
            auto& reserved=game.editField().grid.cells[0]; const auto original=reserved;
            expect((reserved&255)==0,"Fossil PIPE test corner is occupied"); reserved=51;
            expect(absent==capture(nullptr),"Native type51 footprint was rendered as an ordinary egg");
            reserved=original; word=previous;
            view.setMuseumButtonPose(true,false); const auto hover=capture(nullptr);
            expect(hover!=settled,"Museum hover did not use its native atlas pair");
            view.setMuseumButtonPose(true,true); expect(capture(nullptr)!=hover,"Museum pressed image did not move by one pixel");
            view.setMuseumButtonPose(false,false);
            game.setPaused(true); const auto tick=game.ticks(); game.update(); expect(game.ticks()==tick,"Fossil pause advanced simulation");
            expect(capture(mode==FossilMode::Strategic ? "fossil-full-strategic-paused.bmp" : "fossil-full-panic-paused.bmp")!=settled,
                "Fossil full field omitted pause presentation");
            game.setMuseumActive(true); const auto hidden=capture(nullptr);
            expect(hidden[240*640+300]==0xff181c20u,"Fossil full game drew under the Museum-owned scene");
            unsigned sidebar=0;
            for(int y=390;y<414;++y) { for(int x=98;x<123;++x) {
                sidebar+=hidden[std::size_t(y*640+x)]!=0xff181c20u;
            } }
            expect(sidebar>100,"Museum-owned field incorrectly removed the separate Sidebar Museum button");
        }
        std::cout << "Fossil full actors, clock, selected fragment/outline, Museum button, entrance, pause and passive clipped Draw passed\n";
        return 0;
    } catch (const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
}
