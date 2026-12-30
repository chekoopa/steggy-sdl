#include "fossil_field_view.h"
#include "grid_entrance.h"
#include <iostream>
#include <memory>
#include <stdexcept>

namespace {
void expect(bool v, const char* message) { if (!v) { throw std::runtime_error(message); } }
using Pixels=std::vector<std::uint32_t>;
bool sameAttachment(const GridDynamite& a,const GridDynamite& b)
{
    return a.cell.column==b.cell.column && a.cell.row==b.cell.row && a.x==b.x && a.y==b.y &&
        a.vx==b.vx && a.vy==b.vy && a.age==b.age && a.spark==b.spark && a.frame==b.frame && a.alive==b.alive;
}
}
int main(int argc,char** argv)
{
    try {
        expect(argc==3,"Expected original data directory and output directory");
        SDL_SetMainReady(); expect(SDL_Init(0)==0,SDL_GetError());
        struct Quit { ~Quit() { SDL_Quit(); } } quit;
        std::unique_ptr<SDL_Surface,decltype(&SDL_FreeSurface)> surface(
            SDL_CreateRGBSurfaceWithFormat(0,640,480,32,SDL_PIXELFORMAT_ARGB8888),SDL_FreeSurface);
        expect(bool(surface),SDL_GetError());
        std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)> renderer(SDL_CreateSoftwareRenderer(surface.get()),SDL_DestroyRenderer);
        expect(bool(renderer),SDL_GetError());
        const ImageLoader resources(std::filesystem::u8path(argv[1]));
        const auto output=std::filesystem::u8path(argv[2]); std::filesystem::create_directories(output);
        const SDL_Rect incoming{13,11,614,451};
        auto read=[&] {
            Pixels p(640*480); expect(SDL_RenderReadPixels(renderer.get(),nullptr,SDL_PIXELFORMAT_ARGB8888,p.data(),640*4)==0,SDL_GetError()); return p;
        };
        auto clear=[&] {
            SDL_RenderSetClipRect(renderer.get(),nullptr); SDL_SetRenderDrawColor(renderer.get(),24,28,32,255); SDL_RenderClear(renderer.get());
            SDL_RenderSetClipRect(renderer.get(),&incoming);
        };
        auto save=[&](const char* name,const Pixels& pixels) {
            auto* image=SDL_CreateRGBSurfaceWithFormatFrom(const_cast<std::uint32_t*>(pixels.data()),640,480,32,640*4,SDL_PIXELFORMAT_ARGB8888);
            expect(image!=nullptr,SDL_GetError()); const int result=SDL_SaveBMP(image,(output/name).u8string().c_str()); SDL_FreeSurface(image); expect(result==0,SDL_GetError());
        };
        for (const auto mode:{FossilMode::Strategic,FossilMode::Panic}) {
            const auto cfg=initialFossilRound(mode);
            const auto fragment=loadFossilFragmentImages(resources,cfg);
            EggRandom random(12345,12345);
            auto field=makeFossilRound(cfg,fragment.footprint,[&] { return random.nextVisual(); });
            FossilFieldView view(renderer.get(),resources,cfg);
            bool ready=false; unsigned ticks=0;
            const auto capture=[&](const FossilField& current) {
                clear();
                const auto before=current; auto control=random;
                const auto clock=ticks;
                view.draw(current,150,0);
                expect(current.grid.cells==before.grid.cells && current.grid.originY==before.grid.originY &&
                    current.grid.lastRow==before.grid.lastRow && current.grid.serializedTail==before.grid.serializedTail &&
                    current.dynamites.count()==before.dynamites.count() && ticks==clock,
                    "Fossil field Draw changed cells, field geometry, attachments or entrance clock");
                for (int col=0; col<15; ++col) { for (int row=0; row<100; ++row) {
                    const auto* a=current.dynamites.at({col,row}); const auto* b=before.dynamites.at({col,row});
                    expect(bool(a)==bool(b) && (!a || sameAttachment(*a,*b)),"Fossil Draw advanced dynamite/spark animation");
                } }
                auto actual=random;
                expect(actual.range(20)==control.range(20) && actual.fallback()==control.fallback(),"Fossil Draw advanced either RNG");
                SDL_Rect clip{}; SDL_RenderGetClipRect(renderer.get(),&clip);
                expect(SDL_RenderIsClipEnabled(renderer.get()) && clip.x==incoming.x && clip.y==incoming.y && clip.w==incoming.w && clip.h==incoming.h,
                    "Fossil Draw did not restore caller clip");
                return read();
            };
            const auto arrival=capture(field);
            expect(arrival==capture(field),"Fossil initial field Draw is not passive/repeatable");
            save(mode==FossilMode::Strategic ? "fossil-strategic-arrival.bmp" : "fossil-panic-arrival.bmp",arrival);
            while (!ready && ticks<500) { ready=updateGridEntrance(field.grid,0,ready); ++ticks; }
            expect(ready && ticks>1 && ticks<500 && int(field.grid.originY)==0,"Fossil field did not settle by native common entrance");
            const auto settled=capture(field);
            expect(settled!=arrival,"Fossil entrance did not move field pixels");
            save(mode==FossilMode::Strategic ? "fossil-strategic-settled.bmp" : "fossil-panic-settled.bmp",settled);
            auto hidden=field;
            hidden.grid.cells[std::size_t(cfg.fragmentCell.column*100+cfg.fragmentCell.row)]&=0xffffff00u;
            const auto blank=capture(hidden);
            expect(blank!=settled,"Native type50 anchor did not make selected fragment visible");
            UiImage selected(renderer.get(),fragment.selected);
            auto manual=[&](EggCellPosition cell) {
                const auto anchor=fossilFragmentGridAnchor(field.grid,cell,cfg.width);
                const auto xy=fragment.topLeft(anchor.first,anchor.second);
                SdlUiGraphics graphics(renderer.get(),150,0); graphics.ClipRect(0,0,490,480); selected.draw(graphics,xy.first,xy.second);
            };
            manual(cfg.fragmentCell);
            expect(read()==settled,"Fossil selected image pixels/order/alpha/offset differ from native grid anchor composition");
            // Metadata's initial cell is not a permanent sprite position: only
            // the actual type50 cell encountered by Grid::Draw supplies it.
            auto moved=hidden;
            const EggCellPosition other{7,6}; moved.grid.lastRow=6;
            moved.grid.cells[std::size_t(other.column*100+other.row)]=50;
            const auto relocated=capture(moved);
            capture(hidden); manual(other);
            expect(read()==relocated && relocated!=settled,"Fossil sprite did not follow its actual type50 cell");
            auto body=hidden;
            body.grid.cells[std::size_t(cfg.fragmentCell.column*100+cfg.fragmentCell.row)]=51;
            expect(capture(body)==blank,"Reserved type51 footprint was rendered as an egg or fragment");
            unsigned visibleSelected=0;
            const auto xy=fragment.topLeft(fossilFragmentGridAnchor(field.grid,cfg.fragmentCell,cfg.width).first,
                fossilFragmentGridAnchor(field.grid,cfg.fragmentCell,cfg.width).second);
            for (int y=0; y<fragment.selected.height; ++y) { for (int x=0; x<fragment.selected.width; ++x) {
                const int sx=150+xy.first+x, sy=xy.second+y;
                if (sx>=incoming.x && sx<incoming.x+incoming.w && sy>=incoming.y && sy<incoming.y+incoming.h &&
                    (fragment.selected.pixels[std::size_t(y*fragment.selected.width+x)]>>24)>10 &&
                    settled[std::size_t(sy*640+sx)]!=blank[std::size_t(sy*640+sx)]) { ++visibleSelected; }
            } }
            expect(visibleSelected>3000,"Real selected fossil part did not contribute its expected visible pixels");
        }
        std::cout << "Fossil first-field real masks, native entrance, grid anchors, passive drawing and clips passed\n"; return 0;
    } catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
