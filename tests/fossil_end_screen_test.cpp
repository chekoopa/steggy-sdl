#include "fossil_end_screen.h"
#include <iostream>
#include <limits>
#include <memory>
#include <stdexcept>

namespace {
void expect(bool value,const char* message) { if(!value) { throw std::runtime_error(message); } }
SDL_Event mouse(Uint32 type,SDL_Rect bounds)
{
    SDL_Event e{}; e.type=type;
    const int x=bounds.x+bounds.w/2,y=bounds.y+bounds.h/2;
    if(type==SDL_MOUSEMOTION) { e.motion.windowID=7; e.motion.x=x; e.motion.y=y; }
    else { e.button.windowID=7; e.button.button=SDL_BUTTON_LEFT; e.button.x=x; e.button.y=y; e.button.clicks=1; }
    return e;
}
void stats()
{
    expect(FossilEndStats::rank(std::numeric_limits<std::int32_t>::min())==0&&FossilEndStats::rank(std::numeric_limits<std::int32_t>::max())==19,
        "Fossil signed rank extremes changed");
    constexpr int thresholds[]={0,1500,2500,5000,8000,12000,16000,20000,25000,30000,37000,50000,65000,70000,85000,100000,120000,150000,180000,200000};
    for(unsigned i=1;i<20;++i) {
        const int threshold=thresholds[i];
        expect(FossilEndStats::rank(threshold-1)==i-1&&FossilEndStats::rank(threshold)==i-1&&
            FossilEndStats::rank(threshold+1)==i,"Fossil rank lost strict threshold comparison");
    }
    FossilEndStats s;
    s.time=42299; expect(s.timeText()=="7:02","Fossil result lost hundredths truncation semantics");
    s.time=0x100000000ull+42200;expect(s.timeText()=="7:02","Fossil time did not project native DWORD wrapping");
    s.time=0x80000000u;expect(s.timeText()=="-357913:-56","Fossil time lost native signed format at the DWORD boundary");
    s.score=std::numeric_limits<std::int32_t>::min();s.rankIndex=18;
    expect(s.displayRank()==18,"Fossil results recomputed the native retained rank after signed score wrap");
    auto scores=HighScoreTable::defaults(HighScoreMode::Fossil);
    expect(scores.qualifies(80001,123)&&!scores.qualifies(10000,123)&&scores.valueText(0)=="80000",
        "Fossil high scores used another mode or timed-score formatting");
}
using Pixels=std::vector<std::uint32_t>;
Pixels pixels(SDL_Renderer* renderer)
{
    Pixels result(640*480);
    expect(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,result.data(),640*4)==0,SDL_GetError()); return result;
}
void clear(SDL_Renderer* renderer)
{
    SDL_RenderSetClipRect(renderer,nullptr); SDL_SetRenderDrawColor(renderer,24,28,32,255); SDL_RenderClear(renderer);
}
void save(SDL_Renderer* renderer,const std::filesystem::path& path)
{
    auto image=pixels(renderer);
    auto* surface=SDL_CreateRGBSurfaceWithFormatFrom(image.data(),640,480,32,640*4,SDL_PIXELFORMAT_ARGB8888);
    expect(surface!=nullptr,SDL_GetError()); const int result=SDL_SaveBMP(surface,path.u8string().c_str());
    SDL_FreeSurface(surface); expect(result==0,SDL_GetError());
}
void difference(const Pixels& before,const Pixels& after,std::initializer_list<SDL_Rect> regions)
{
    unsigned changed=0;
    for(int y=0;y<480;++y) { for(int x=0;x<640;++x) {
        if(before[std::size_t(y*640+x)]==after[std::size_t(y*640+x)]) { continue; }
        ++changed; const SDL_Point point{x,y}; bool allowed=false;
        for(const auto region:regions) { if(SDL_PointInRect(&point,&region)) { allowed=true; } }
        expect(allowed,"Fossil result value changed pixels outside its native row");
    } }
    expect(changed>5,"Fossil result value was not rendered");
}
void rendering(SDL_Renderer* renderer,const ImageLoader& resources,const Properties& properties,const std::filesystem::path& output)
{
    auto scores=HighScoreTable::defaults(HighScoreMode::Fossil);
    const FossilEndStats base{42200,33,14,80001,4,{}};
    const auto render=[&](FossilEndStats value,HighScoreTable table) {
        FossilEndScreen screen(renderer,7,resources,properties,value,std::move(table),0);
        clear(renderer); screen.drawPanel(); return pixels(renderer);
    };
    const auto image=render(base,scores);
    const auto font=BitmapFont::load(resources,"data/whitefontsmall.txt");
    const auto row=[&](int baseline) { return SDL_Rect{480,baseline-font.ascent()-2,112,font.height()+6}; };
    // Native final assembled counter is raw14, not15. Verify opaque glyph
    // pixels against independently drawn text, rather than only row changes.
    SdlUiFont small(renderer,BitmapFont::load(resources,"data/whitefontsmall.txt"));
    clear(renderer);
    { SdlUiGraphics g(renderer,150,0);g.SetFont(&small);g.SetColor({230,230,255,255});g.DrawString("14",437-small.StringWidth("14"),125); }
    const auto fourteen=pixels(renderer);unsigned glyphs=0;
    for(int y=125-font.ascent()-2;y<125+font.height()+2;++y) { for(int x=540;x<592;++x) {
        const auto i=std::size_t(y*640+x);const bool expected=(fourteen[i]&0xffffffu)==0xe6e6ffu;
        expect(((image[i]&0xffffffu)==0xe6e6ffu)==expected,"Final assembled glyph did not use native raw14");glyphs+=expected;
    } }
    expect(glyphs>5,"Native raw14 glyph fixture was empty");
    auto changed=base; changed.combo=5;
    difference(image,render(changed,scores),{row(85)});
    changed=base; changed.babies=34; difference(image,render(changed,scores),{row(105)});
    changed=base; changed.assembled=13; difference(image,render(changed,scores),{row(125)});
    changed=base; changed.time=42100;
    difference(image,render(changed,scores),{row(65)});
    changed=base; changed.time=42299;
    expect(image==render(changed,scores),"Fossil panel rendered hundredths discarded by native formatting");
    changed=base;changed.babies+=0x100000000ull;changed.assembled+=0x100000000ull;
    expect(image==render(changed,scores),"Fossil counters did not use native DWORD formatting");
    changed=base; changed.score=80002;difference(image,render(changed,scores),{row(145)});
    changed=base; changed.score=std::numeric_limits<std::int32_t>::min();changed.rankIndex=18;
    difference(image,render(changed,scores),{row(145),SDL_Rect{374,170,260,46}});
    auto wrapped=changed;wrapped.rankIndex=19;difference(render(changed,scores),render(wrapped,scores),{SDL_Rect{374,170,260,46}});
    FossilEndScreen screen(renderer,7,resources,properties,base,scores,0);
    clear(renderer); screen.draw(); save(renderer,output/"fossil-results.bmp");
    scores.entries[0].score=81000; screen.setScores(scores);
    clear(renderer); screen.drawPanel(); difference(image,pixels(renderer),{row(282)});
    save(renderer,output/"fossil-results-updated-record.bmp");
    bool rejected=false; try { screen.setScores(HighScoreTable::defaults(HighScoreMode::Stomped)); }
    catch(const std::invalid_argument&) { rejected=true; }
    expect(rejected,"Fossil panel accepted another mode's high-score table after record entry");
    const SDL_Rect incoming{180,12,430,330}; SDL_RenderSetClipRect(renderer,&incoming);
    screen.drawPanel(); SDL_Rect after{}; SDL_RenderGetClipRect(renderer,&after);
    expect(SDL_RenderIsClipEnabled(renderer)&&after.x==incoming.x&&after.y==incoming.y&&after.w==incoming.w&&after.h==incoming.h,
        "Fossil results changed the caller clip");
    expect(screen.offset()==0&&screen.stats().time==base.time,"Fossil Draw advanced its presentation/statistics");
    SDL_RenderSetClipRect(renderer,nullptr);
    for(auto mode : {HighScoreMode::Stomped,HighScoreMode::Endless,HighScoreMode::TimeTrial}) {
        bool wrongMode=false;
        try { FossilEndScreen invalid(renderer,7,resources,properties,base,HighScoreTable::defaults(mode),0); }
        catch(const std::invalid_argument&) { wrongMode=true; }
        expect(wrongMode,"Fossil result constructor accepted another mode's table");
    }
    for(int kind=0;kind<3;++kind) {
        auto invalid=base;if(kind==0) { invalid.combo=9; }if(kind==1) { invalid.rankIndex=20; }
        bool bad=false;try { FossilEndScreen rejected(renderer,7,resources,properties,invalid,scores,kind==2?1:0); }
        catch(const std::exception&) { bad=true; }expect(bad,"Invalid Fossil result combo/rank/position accepted");
    }
    clear(renderer);screen.drawReplay();const auto replayOnly=pixels(renderer);
    clear(renderer);screen.drawPanel({-7,13});save(renderer,output/"fossil-results-recoil.bmp");
    clear(renderer);screen.drawReplay();expect(pixels(renderer)==replayOnly,"Panel recoil leaked into the separate Replay root widget");
}
void replay(SDL_Renderer* renderer,const ImageLoader& resources,const Properties& properties,const std::filesystem::path& output)
{
    FossilEndScreen screen(renderer,7,resources,properties,{42200,33,14,80001,4,{}},HighScoreTable::defaults(HighScoreMode::Fossil));
    expect(screen.offset()==-480&&screen.replayBounds().y==-110,"Fossil results did not start at native -480");
    screen.update(); expect(screen.offset()==-431&&screen.replayBounds().y==-61,"Results entry rounded instead of truncating float 0.9");
    clear(renderer); screen.draw(); save(renderer,output/"fossil-results-entering.bmp");
    for(unsigned tick=0;tick<200&&screen.offset()!=0;++tick) {
        screen.update(); expect(screen.replayBounds().y==screen.offset()+370,"Replay did not follow native panel position");
    }
    const auto bounds=screen.replayBounds();
    expect(screen.offset()==0&&bounds.x==209&&bounds.y==370&&bounds.w==382&&bounds.h==65,"Replay settled at invented geometry");
    screen.handleEvent(mouse(SDL_MOUSEMOTION,bounds),true); expect(screen.cursorKind()==1,"Replay hover did not expose link cursor");
    screen.handleEvent(mouse(SDL_MOUSEBUTTONDOWN,bounds),true);
    expect(!screen.takeReplayRequest(),"Replay launched on press instead of release");
    clear(renderer); screen.draw(); save(renderer,output/"fossil-results-replay-held.bmp");
    screen.handleEvent(SDL_Event{},false); screen.handleEvent(mouse(SDL_MOUSEBUTTONUP,bounds),true);
    expect(!screen.takeReplayRequest(),"Focus recovery replayed a canceled capture");
    screen.handleEvent(mouse(SDL_MOUSEBUTTONDOWN,bounds),true); screen.handleEvent(mouse(SDL_MOUSEBUTTONUP,bounds),true);
    expect(screen.takeReplayRequest()&&!screen.takeReplayRequest(),"Replay did not emit exactly one deferred request");
    screen.handleEvent(mouse(SDL_MOUSEBUTTONUP,bounds),true); expect(!screen.takeReplayRequest(),"Stale mouse release repeated Replay");
    auto otherWindow=mouse(SDL_MOUSEBUTTONDOWN,bounds); otherWindow.button.windowID=8; screen.handleEvent(otherWindow,true);
    otherWindow.type=SDL_MOUSEBUTTONUP; screen.handleEvent(otherWindow,true);
    expect(!screen.takeReplayRequest(),"Replay accepted another SDL window's input");
}
}
int main(int argc,char** argv)
{
    try {
        stats(); expect(argc==3,"Expected original data directory and output directory");
        SDL_SetMainReady(); expect(SDL_Init(0)==0,SDL_GetError()); struct Quit { ~Quit() { SDL_Quit(); } } quit;
        std::unique_ptr<SDL_Surface,decltype(&SDL_FreeSurface)> surface(SDL_CreateRGBSurfaceWithFormat(0,640,480,32,SDL_PIXELFORMAT_ARGB8888),SDL_FreeSurface);
        expect(bool(surface),SDL_GetError());
        std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)> renderer(SDL_CreateSoftwareRenderer(surface.get()),SDL_DestroyRenderer);
        expect(bool(renderer),SDL_GetError()); ImageLoader resources(std::filesystem::u8path(argv[1]));
        const auto output=std::filesystem::u8path(argv[2]); std::filesystem::create_directories(output);
        const auto properties=Properties::parse(resources.readText("properties/default.xml"));
        rendering(renderer.get(),resources,properties,output); replay(renderer.get(),resources,properties,output);
        std::cout<<"Fossil native retained rank, signed counters, real asset rows, record refresh and Replay events passed\n"; return 0;
    } catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
}
