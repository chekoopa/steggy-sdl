#include "endless_view.h"
#include <iostream>
#include <memory>
#include <cmath>
#include <stdexcept>
namespace {
void expect(bool v,const char* s) { if(!v) { throw std::runtime_error(s); } }
using Pixels=std::vector<std::uint32_t>;
struct Fixture {
    SDL_Renderer* renderer;const ImageLoader& resources;std::filesystem::path output;
    BitmapFont font;TextRenderer text;CommonFieldView common;EndlessView view;
    Fixture(SDL_Renderer* r,const ImageLoader& source,std::filesystem::path out)
        : renderer(r),resources(source),output(std::move(out)),font(BitmapFont::load(source,"data/AnnounceFont.txt")),text(r,font),common(r,source),view(r,source) {}
    void clear() { SDL_RenderSetClipRect(renderer,nullptr);SDL_SetRenderDrawColor(renderer,24,28,32,255);SDL_RenderClear(renderer); }
    Pixels pixels(const char* name=nullptr) {
        Pixels p(640*480);expect(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,p.data(),640*4)==0,SDL_GetError());
        if(name) { auto* s=SDL_CreateRGBSurfaceWithFormatFrom(p.data(),640,480,32,640*4,SDL_PIXELFORMAT_ARGB8888);expect(s!=nullptr,SDL_GetError());
            const auto result=SDL_SaveBMP(s,(output/name).u8string().c_str());SDL_FreeSurface(s);expect(result==0,SDL_GetError()); }
        return p;
    }
    CommonFieldFrame frame(EndlessRuntime& r) {
        auto f=makeCommonFieldFrame(r,r.field().width,r.field().center,false,0);f.drawOffset=[] { return std::make_pair(0,0); };return f;
    }
    void expectedPopup(const ScorePopup& p,int dx=0,int dy=0) {
        const auto layout=font.layout(p.text);
        text.draw(layout,int(double(p.x)+3.0)+150+dx,int(double(p.y)+3.0)+dy,{0,0,0,255});
        text.draw(layout,int(p.x)+150+dx,int(p.y)+dy,p.yellow?SDL_Color{255,255,0,255}:SDL_Color{150,150,255,255});
    }
};
void projection(Fixture& test) {
    EndlessRuntime game(2,819);game.clearScriptedGrid();game.editField().grid.originY=31;game.editField().grid.lastRow=0;
    game.shots().reset({},{});game.placeScriptedEgg({0,0},2);auto frame=test.frame(game);
    std::vector<ScorePopup> popups;const auto size=test.common.measureScoreText("120 x2");
    expect(size==std::make_pair(test.font.layout("120 x2").width,test.font.height()),"Score metrics do not use native AnnounceFont width/height");
    popups.emplace_back(250,190,"120 x2",size.first,size.second);
    expect(popups[0].x==250-size.first/2&&popups[0].y==190-size.second/2,"Popup centering changed integer half-font geometry");
    test.clear();test.common.draw(frame,250,0); // Settle draw-only hand state.
    const auto random=game.randomPreview();const auto ticks=game.ticks();
    for(unsigned phase=0;phase<4;++phase) {
        if(phase==1) { for(int i=0;i<25;++i) { popups[0].update(); } }
        if(phase==3) { popups[0].x=-2.25f;popups[0].y=-1.25f; }
        const int dx=phase==2?-5:0,dy=phase==2?7:0;frame.drawOffset=[dx,dy] { return std::make_pair(dx,dy); };
        frame.scorePopups=nullptr;test.clear();test.common.draw(frame,250,0);
        { SdlUiGraphics clip(test.renderer);clip.ClipRect(150,0,490,480);test.expectedPopup(popups[0],dx,dy); }
        const auto expected=test.pixels();frame.scorePopups=&popups;test.clear();test.common.draw(frame,250,0);
        const auto actual=test.pixels(phase==0?"endless-score-blue.bmp":phase==1?"endless-score-yellow.bmp":phase==2?"endless-score-offset.bmp":"endless-score-clipped.bmp");
        expect(actual==expected,"Score text shadow, tint, translation, centering or clip differs from native projection");
    }
    expect(popups[0].yellow&&popups[0].remaining==125&&game.ticks()==ticks&&game.randomPreview()==random,"Score Draw mutated clocks/RNG or popup blink clock changed");
    popups[0].y=190;for(unsigned i=0;i<124;++i) { expect(popups[0].update(),"Score popup died before update150"); }
    expect(popups[0].remaining==1&&!popups[0].update()&&popups[0].remaining==0,"Score popup did not expire exactly on update150");
}
void sidebar(Fixture& test) {
    EndlessRuntime game(2,819);game.clearScriptedGrid();game.editField().grid.originY=31;game.editField().grid.lastRow=0;
    game.placeScriptedEgg({0,0},2);game.shots().reset({},{});auto frame=test.frame(game);
    UiImage background(test.renderer,test.resources.load("images/sidebar")),digits(test.renderer,test.resources.load("images/scorefont"));
    for(const std::int32_t score:{0,7,123456,987654321}) {
        frame.genericScore.reset();test.clear();test.common.draw(frame,250,0);
        { SdlUiGraphics screen(test.renderer);background.drawRegion(screen,{0,62,150,39},0,62);
            const auto label=std::to_string(score);int x=124-int(label.size())*15;
            for(const auto ch:label) { screen.DrawImage(digits.texture(),{(ch-'0')*17,0,17,39},x,62);x+=15; }
        }
        const auto expected=test.pixels();frame.genericScore=score;test.clear();test.common.draw(frame,250,0);
        expect(test.pixels()==expected,"Endless numeric Sidebar lost native glyph, right alignment or signed decimal value");
    }test.pixels("endless-score-sidebar.bmp");
}
void award(Fixture& test,bool tutorial) {
    EndlessRuntime game(2,819,tutorial);test.view.configureScore(game);game.setGates({});game.clearScriptedGrid();game.editMotion().setReady(true);
    auto& grid=game.editField().grid;grid.originY=412;grid.lastRow=0;
    game.placeScriptedEgg({0,0},2);game.placeScriptedEgg({4,0},1);game.placeScriptedEgg({5,0},1);game.shots().reset(QueuedEgg{1,0},QueuedEgg{2,0});
    int pointer=-1;
    for(int x=100;x<=400;++x) {
        const auto landing=EggFlight::launch(250,EggFlight::aimAngle(250,x,30),1).predictLanding(grid,game.field().width);
        if(!landing) { continue; }auto copy=grid;copy.cells[std::size_t(landing->column*100+landing->row)]=1;
        copy.lastRow=std::max(copy.lastRow,float(landing->row));if(resolveEggMatch(copy,*landing,1).matched.size()==3) { pointer=x;break; }
    }
    expect(pointer>=0,"No genuine Endless score-view match trajectory");game.aim(pointer,30);expect(game.click().flightId.has_value(),"Score-view shot was rejected");
    for(unsigned i=0;i<100&&game.impacts().empty();++i) { game.update(); }
    expect(game.impacts().size()==1&&game.impacts()[0].resolution.matched.size()==3,"Score-view fixture missed real three-egg match");
    if(tutorial) { expect(game.score()==0&&game.scorePopups().empty(),"Tutorial created ordinary Endless score or text");return; }
    expect(game.score()>0&&game.scorePopups().size()==1,"Ordinary real match omitted score/popup");
    const auto popup=game.scorePopups().front();const auto size=test.common.measureScoreText(popup.text);
    std::int64_t x=0,y=0;for(const auto& egg:game.impacts()[0].resolution.matched) {
        x+=250-game.field().width/2+egg.position.column*33+(egg.position.row%2?16:0);y+=int(double(grid.originY)+egg.position.row*33);
    }
    expect(popup.x==int(x/3)-size.first/2&&popup.remaining==149&&popup.blink==24&&!popup.yellow,"Native match popup geometry or creation-tick clock differs");
    expect(std::abs(double(popup.y)-(int(y/3)-size.second/2-double(0.3f)))<0.001,"Score popup did not use measured font height and immediate native rise");
    const auto random=game.randomPreview();const auto ticks=game.ticks();test.clear();test.view.draw(game,250,0);test.pixels("endless-score-real-match.bmp");
    expect(game.randomPreview()==random&&game.ticks()==ticks&&game.scorePopups().front().remaining==149,"Drawing a runtime score advanced popup clocks or RNG");
    game.setPaused(true);for(unsigned i=0;i<30;++i) { game.update(); }expect(game.scorePopups().front().remaining==149,"Pause advanced score popup lifetime");
}
}
int main(int argc,char** argv) {
    try {
        expect(argc==3,"Expected data directory and output directory");SDL_SetMainReady();expect(SDL_Init(0)==0,SDL_GetError());struct Quit { ~Quit() { SDL_Quit(); } } quit;
        std::unique_ptr<SDL_Surface,decltype(&SDL_FreeSurface)> surface(SDL_CreateRGBSurfaceWithFormat(0,640,480,32,SDL_PIXELFORMAT_ARGB8888),SDL_FreeSurface);
        expect(bool(surface),SDL_GetError());std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)> renderer(SDL_CreateSoftwareRenderer(surface.get()),SDL_DestroyRenderer);expect(bool(renderer),SDL_GetError());
        const ImageLoader resources(std::filesystem::u8path(argv[1]));const auto output=std::filesystem::u8path(argv[2]);std::filesystem::create_directories(output);
        Fixture test(renderer.get(),resources,output);projection(test);sidebar(test);award(test,false);award(test,true);
        std::cout<<"Endless native score Sidebar, measured popup pixels/shadow/blink/lifetime, actual match and Tutorial suppression passed\n";return 0;
    } catch(const std::exception& e) { std::cerr<<e.what()<<'\n';return 1; }
}
