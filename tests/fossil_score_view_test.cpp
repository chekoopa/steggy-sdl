#include "fossil_view.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace {
using Pixels=std::vector<std::uint32_t>;
void expect(bool v,const char* text) { if(!v) { throw std::runtime_error(text); } }
bool sameRandom(EggRandom a,EggRandom b) { for(unsigned i=0;i<64;++i) { if(a.range(20)!=b.range(20)||a.fallback()!=b.fallback()) { return false; } }return true; }
struct Fixture {
    SDL_Renderer* renderer;const ImageLoader& resources;std::filesystem::path output;BitmapFont font;TextRenderer text;CommonFieldView common;FossilView view;
    Fixture(SDL_Renderer* r,const ImageLoader& data,std::filesystem::path out):renderer(r),resources(data),output(std::move(out)),font(BitmapFont::load(data,"data/AnnounceFont.txt")),text(r,font),common(r,data),view(r,data) {}
    void clear() { SDL_RenderSetClipRect(renderer,nullptr);SDL_SetRenderDrawColor(renderer,24,28,32,255);SDL_RenderClear(renderer); }
    Pixels pixels(const std::string& name={}) {
        Pixels result(640*480);expect(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,result.data(),640*4)==0,SDL_GetError());
        if(!name.empty()) { auto* image=SDL_CreateRGBSurfaceWithFormatFrom(result.data(),640,480,32,640*4,SDL_PIXELFORMAT_ARGB8888);expect(image!=nullptr,SDL_GetError());
            const auto code=SDL_SaveBMP(image,(output/name).u8string().c_str());SDL_FreeSurface(image);expect(code==0,SDL_GetError()); }return result;
    }
    void popup(const ScorePopup& p,int dx=0,int dy=0) {
        const auto label=font.layout(p.text);text.draw(label,int(double(p.x)+3.0)+150+dx,int(double(p.y)+3.0)+dy,{0,0,0,255});
        text.draw(label,int(p.x)+150+dx,int(p.y)+dy,p.yellow?SDL_Color{255,255,0,255}:SDL_Color{150,150,255,255});
    }
    Pixels draw(FossilRuntime& game,const std::string& name={}) {
        clear();const SDL_Rect clip{7,9,626,463};SDL_RenderSetClipRect(renderer,&clip);auto expected=game.randomState();
        if(!game.museumActive()&&((game.bonusMask()&0x70u)||game.grindLoopDesired())) { expected.fallback();expected.fallback(); }
        const auto ticks=game.ticks();const auto cells=game.field().grid.cells;const auto popups=game.scorePopups();view.draw(game,250,0);
        expect(sameRandom(expected,game.randomState())&&game.ticks()==ticks&&game.field().grid.cells==cells&&game.scorePopups().size()==popups.size(),"Fossil score Draw changed RNG budget, clocks, grid or score list");
        for(std::size_t i=0;i<popups.size();++i) { const auto& a=popups[i];const auto& b=game.scorePopups()[i];expect(a.x==b.x&&a.y==b.y&&a.remaining==b.remaining&&a.blink==b.blink&&a.yellow==b.yellow,"Score Draw advanced popup clocks"); }
        SDL_Rect after{};SDL_RenderGetClipRect(renderer,&after);expect(SDL_RenderIsClipEnabled(renderer)&&after.x==clip.x&&after.y==clip.y&&after.w==clip.w&&after.h==clip.h,"Fossil score Draw lost caller clip");return pixels(name);
    }
};
int prepare(FossilRuntime& game,bool fragment=false,unsigned bonus=0) {
    game.clearScriptedGrid();auto& grid=game.editField().grid;grid.originY=190;grid.lastRow=fragment?2.f:0.f;grid.serializedTail[23]=0;
    grid.cells[0]=3;grid.cells[400]=1;grid.cells[500]=1;if(fragment) { grid.cells[301]=50;grid.cells[302]=51; }
    game.setScriptedReady(true);game.setGates({});game.editKroney().setDuration(100000);game.shots().reset(QueuedEgg{1,bonus},QueuedEgg{2,0});
    for(int x=100;x<=400;++x) {
        const auto p=EggFlight::launch(250,EggFlight::aimAngle(250,x,30),1).predictLanding(grid,game.field().config.width);if(!p) { continue; }auto copy=grid;
        copy.cells[std::size_t(p->column*100+p->row)]=1;copy.lastRow=std::max(copy.lastRow,float(p->row));const auto r=resolveEggMatch(copy,*p,1);
        if(r.matched.size()==3&&r.detached.size()==unsigned(fragment?2:0)) { return x; }
    }throw std::runtime_error("No actual Fossil score-view trajectory");
}
void fire(FossilRuntime& game,bool fragment=false,unsigned bonus=0) {
    game.aim(prepare(game,fragment,bonus),30);expect(game.click().flightId.has_value(),"Score-view shot failed");for(unsigned i=0;i<150;++i) { game.update();if(!game.impacts().empty()) { break; } }
    expect(game.impacts().size()==1&&game.impacts().front().resolution.matched.size()==3,"Score-view projectile missed native match");
}
void projection(Fixture& test,FossilRuntime& game,const std::string& name,bool foreground=false) {
    auto frame=makeCommonFieldFrame(game,game.field().config.width,250,game.lost(),game.gameOverAlpha());frame.menuOverlapAfterClock=true;
    frame.genericScore=game.score();frame.drawOffset=[] { return std::make_pair(0,0); };frame.scorePopups=nullptr;
    if(foreground) { frame.afterClock=[](SdlUiGraphics& g) { g.SetColor({32,90,42,255});g.FillRect(180,240,140,60); }; }
    test.clear();const SDL_Rect clip{7,9,626,463};SDL_RenderSetClipRect(test.renderer,&clip);test.common.draw(frame,250,0);
    { SdlUiGraphics field(test.renderer);field.ClipRect(150,0,490,480);for(const auto& popup:game.scorePopups()) { test.popup(popup); } }
    const auto expected=test.pixels();frame.scorePopups=&game.scorePopups();test.clear();SDL_RenderSetClipRect(test.renderer,&clip);test.common.draw(frame,250,0);
    expect(test.pixels(name)==expected,"Actual Fossil popup list lost native font shadow/tint/clip or drawing after mode foreground");
}
void impact(Fixture& test,bool tutorial) {
    const auto config=initialFossilRound(FossilMode::Strategic);FossilRuntime game(config,loadFossilFragmentImages(test.resources,config).footprint,819,tutorial);test.view.configureScore(game);fire(game);
    if(tutorial) { expect(game.score()==0&&game.scorePopups().empty(),"Tutorial Fossil leaked ordinary score text");test.draw(game,"fossil-score-tutorial.bmp");return; }
    expect(game.score()==30&&game.scorePopups().size()==1,"Actual Fossil match omitted score/popup");const auto popup=game.scorePopups().front();const auto size=test.common.measureScoreText(popup.text);
    std::int64_t x=0,y=0;for(const auto& egg:game.impacts().front().resolution.matched) { x+=250-config.width/2+egg.position.column*33+(egg.position.row%2?16:0);y+=int(double(game.field().grid.originY)+egg.position.row*33); }
    expect(popup.x==int(x/3)-size.first/2&&std::abs(double(popup.y)-(int(y/3)-size.second/2-double(0.3f)))<0.001&&popup.remaining==149&&popup.blink==24&&!popup.yellow,
        "Actual Fossil match lost measured centroid/font geometry or immediate native rise");
    test.draw(game);projection(test,game,"fossil-score-impact-projection.bmp");const auto actual=test.draw(game,"fossil-score-impact-blue.bmp");
    // At impact there is no attached fossil or caption. The common projection
    // must equal the actual Fossil view throughout the clipped game field.
    auto frame=makeCommonFieldFrame(game,config.width,250,false,0);frame.menuOverlapAfterClock=true;frame.genericScore=game.score();frame.scorePopups=&game.scorePopups();frame.drawOffset=[] { return std::make_pair(0,0); };
    test.clear();const SDL_Rect clip{7,9,626,463};SDL_RenderSetClipRect(test.renderer,&clip);test.common.draw(frame,250,0);const auto expected=test.pixels();
    for(int py=9;py<472;++py) { for(int px=150;px<633;++px) { const auto i=std::size_t(py*640+px);expect(actual[i]==expected[i],"FossilView failed to wire actual score popups into the native common layer"); } }
    for(unsigned i=0;i<24;++i) { game.update(); }expect(game.scorePopups().front().remaining==125&&game.scorePopups().front().blink==25&&game.scorePopups().front().yellow,"Actual popup blink did not flip on its25th update");
    projection(test,game,"fossil-score-impact-yellow-projection.bmp");test.draw(game,"fossil-score-impact-yellow.bmp");
    game.setPaused(true);const auto before=game.scorePopups().front();for(unsigned i=0;i<30;++i) { game.update(); }expect(game.scorePopups().front().remaining==before.remaining&&game.scorePopups().front().y==before.y,"Pause advanced real-font popup");test.draw(game,"fossil-score-paused.bmp");
}
void sidebar(Fixture& test,FossilRuntime& game) {
    const auto actual=test.draw(game);test.clear();UiImage background(test.renderer,test.resources.load("images/sidebar")),digits(test.renderer,test.resources.load("images/scorefont"));
    { SdlUiGraphics screen(test.renderer);background.drawRegion(screen,{0,62,150,39},0,62);const auto value=std::to_string(game.score());int x=124-int(value.size())*15;
        for(const auto ch:value) { screen.DrawImage(digits.texture(),{(ch-'0')*17,0,17,39},x,62);x+=15; } }
    const auto expected=test.pixels();for(int y=62;y<101;++y) { for(int x=7;x<150;++x) { const auto i=std::size_t(y*640+x);expect(actual[i]==expected[i],"Fossil Sidebar did not draw native right-aligned numeric score glyphs"); } }
}
void fragment(Fixture& test,int part) {
    const auto config=fossilRound(FossilMode::Strategic,1,part);FossilRuntime game(config,loadFossilFragmentImages(test.resources,config).footprint,772);test.view.configureScore(game);fire(game,true,2);
    expect(game.score()==60&&game.fallingEggs().size()==2,"Score-view support match did not count both50/51 cells");test.draw(game,"fossil-score-part"+std::to_string(part)+"-detached.bmp");
    for(unsigned i=0;i<800&&game.collectionTicks()<200;++i) { game.update(); }
    expect(game.collectionTicks()==200&&game.score()==2060&&!game.scorePopups().empty(),"Real-font fragment bonus did not appear at hold200");const auto p=game.scorePopups().back();const auto size=test.common.measureScoreText(p.text);
    expect(p.text==(part==3?"+2000":"+1000x2")&&p.x==250-size.first/2&&p.y==270-size.second/2&&p.speed==0&&p.remaining==200&&p.blink==25&&!p.yellow,
        "Collected popup lost real measured center, stationary200 clock, multiplier label or blue tint");
    const auto image=test.draw(game,"fossil-score-part"+std::to_string(part)+"-collected-blue.bmp");unsigned blue=0;
    for(int y=std::max(9,int(p.y));y<std::min(472,int(p.y)+size.second);++y) { for(int x=std::max(150,int(p.x)+150);x<std::min(633,int(p.x)+150+size.first);++x) {
        const auto color=image[std::size_t(y*640+x)];blue+=((color>>16)&255)==150&&((color>>8)&255)==150&&(color&255)==255;
    } }expect(blue>10,"Actual Fossil collected popup is missing its native blue real-font pixels");
    projection(test,game,"fossil-score-part"+std::to_string(part)+"-foreground-projection.bmp",true);sidebar(test,game);
    game.update();expect(game.scorePopups().back().remaining==199&&game.scorePopups().back().y==p.y&&game.scorePopups().back().blink==24,"Collected real-font popup moved or aged on birth");
    for(unsigned i=0;i<24;++i) { game.update(); }expect(game.scorePopups().back().remaining==175&&game.scorePopups().back().yellow,"Collected popup25th update failed to turn yellow");
    test.draw(game,"fossil-score-part"+std::to_string(part)+"-collected-yellow.bmp");const auto before=game.scorePopups().size();game.awardCompletionBonus();
    expect(game.score()==12060&&game.scorePopups().size()==before,"Direct Rex10000 altered popup list or ordinary score");sidebar(test,game);test.draw(game,"fossil-score-part"+std::to_string(part)+"-rex-direct.bmp");
}
}
int main(int argc,char** argv) {
    try { expect(argc==3,"Expected data directory and output directory");SDL_setenv("SDL_AUDIODRIVER","dummy",1);SDL_SetMainReady();expect(SDL_Init(0)==0,SDL_GetError());struct Quit { ~Quit() { SDL_Quit(); } } quit;
        std::unique_ptr<SDL_Surface,decltype(&SDL_FreeSurface)> surface(SDL_CreateRGBSurfaceWithFormat(0,640,480,32,SDL_PIXELFORMAT_ARGB8888),SDL_FreeSurface);expect(bool(surface),SDL_GetError());
        std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)> renderer(SDL_CreateSoftwareRenderer(surface.get()),SDL_DestroyRenderer);expect(bool(renderer),SDL_GetError());
        const ImageLoader resources(std::filesystem::u8path(argv[1]));const auto output=std::filesystem::u8path(argv[2]);std::filesystem::create_directories(output);Fixture test(renderer.get(),resources,output);
        impact(test,false);impact(test,true);fragment(test,1);fragment(test,3);
        std::ofstream out(output/"coverage.txt");out<<"Actual Fossil matches and fragment collections: measured real-font centering, impact149 versus collected200, blue/yellow blink, score Sidebar, foreground layering, Tutorial suppression, direct Rex score and exact clipped Draw RNG budget passed\n";
        std::cout<<"Fossil real-font score Sidebar, actual match/fragment popup pixels, layering, clipping, clocks and Tutorial suppression passed\n";return 0;
    } catch(const std::exception& e) { std::cerr<<e.what()<<'\n';return 1; }
}
