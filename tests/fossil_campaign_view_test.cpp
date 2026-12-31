#include "fossil_session.h"
#include "fossil_view.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>
#include <stdexcept>

namespace {
using Pixels=std::vector<std::uint32_t>;
void expect(bool v,const char* text) { if(!v) { throw std::runtime_error(text); } }
bool sameRandom(EggRandom a,EggRandom b) { for(unsigned i=0;i<64;++i) { if(a.range(20)!=b.range(20)||a.fallback()!=b.fallback()) { return false; } }return true; }
struct Display {
    std::unique_ptr<SDL_Surface,decltype(&SDL_FreeSurface)> surface{nullptr,SDL_FreeSurface};
    std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)> renderer{nullptr,SDL_DestroyRenderer};
    std::filesystem::path output;
    explicit Display(std::filesystem::path path):output(std::move(path)) {
        surface.reset(SDL_CreateRGBSurfaceWithFormat(0,640,480,32,SDL_PIXELFORMAT_ARGB8888));expect(bool(surface),SDL_GetError());
        renderer.reset(SDL_CreateSoftwareRenderer(surface.get()));expect(bool(renderer),SDL_GetError());std::filesystem::create_directories(output);
    }
    Pixels draw(FossilView& view,FossilRuntime& game,FossilMuseum* museum=nullptr,const std::string& name={}) {
        SDL_RenderSetClipRect(renderer.get(),nullptr);SDL_SetRenderDrawColor(renderer.get(),24,28,32,255);SDL_RenderClear(renderer.get());
        const SDL_Rect incoming{7,9,626,463};SDL_RenderSetClipRect(renderer.get(),&incoming);
        auto expectedRandom=game.randomState();const auto ticks=game.ticks();const auto cells=game.field().grid.cells;const auto origin=game.field().grid.originY;
        if(!museum&&((game.bonusMask()&0x70u)||game.grindLoopDesired())) { expectedRandom.fallback();expectedRandom.fallback(); }
        view.draw(game,250,0);if(museum) { museum->draw(); }
        expect(sameRandom(expectedRandom,game.randomState())&&ticks==game.ticks()&&cells==game.field().grid.cells&&origin==game.field().grid.originY,
            "Campaign Draw differs from exact native shake RNG budget or changed grid/simulation clock");
        SDL_Rect clip{};SDL_RenderGetClipRect(renderer.get(),&clip);expect(SDL_RenderIsClipEnabled(renderer.get())&&clip.x==incoming.x&&clip.y==incoming.y&&clip.w==incoming.w&&clip.h==incoming.h,
            "Campaign Draw lost caller clipping");
        Pixels result(640*480);expect(SDL_RenderReadPixels(renderer.get(),nullptr,SDL_PIXELFORMAT_ARGB8888,result.data(),640*4)==0,SDL_GetError());
        if(!name.empty()) { auto* image=SDL_CreateRGBSurfaceWithFormatFrom(result.data(),640,480,32,640*4,SDL_PIXELFORMAT_ARGB8888);expect(image!=nullptr,SDL_GetError());
            const auto code=SDL_SaveBMP(image,(output/name).u8string().c_str());SDL_FreeSurface(image);expect(code==0,SDL_GetError()); }
        return result;
    }
};
void allConfigs(Display& display,const ImageLoader& resources) {
    FossilView reused(display.renderer.get(),resources);std::set<FossilSetup> setups;unsigned visited=0;
    for(const auto mode:{FossilMode::Strategic,FossilMode::Panic}) {
        for(int fossil=1;fossil<=15;++fossil) {
            std::vector<std::uint8_t> previous;
            for(int part=1;part<=3;++part) {
                const auto config=fossilRound(mode,fossil,part);const auto images=loadFossilFragmentImages(resources,config);
                expect(config.fragmentMask==(1u<<unsigned(part-1)) && images.footprint.width==images.selected.width && images.footprint.height==images.selected.height,
                    "Campaign source dimensions or selected channel differ from native part");
                expect(std::count_if(images.footprint.alpha.begin(),images.footprint.alpha.end(),[](auto a){return a>10;})>100,
                    "Real campaign part has no usable source alpha");
                if(part>1) { expect(previous!=images.footprint.alpha,"Consecutive parts reused the previous channel mask"); }previous=images.footprint.alpha;
                FossilRuntime game(config,images.footprint,12345,false);game.setScriptedReady(true);
                game.editField().grid.originY=float(100+images.offsetY-config.fragmentCell.row*33);
                const auto& cells=game.field().grid.cells;expect(std::count_if(cells.begin(),cells.end(),[](auto cell){return (cell&255)==50;})==1,"Native campaign generation lost the single fragment anchor");
                const bool newSetup=setups.insert(config.setup).second;const auto prefix=mode==FossilMode::Strategic?"strategic":"panic";
                const std::string name=(fossil==1 || fossil==15 || newSetup)?std::string(prefix)+"-"+std::to_string(fossil)+"-"+std::to_string(part)+".bmp":"";
                const auto shown=display.draw(reused,game,nullptr,name);FossilView fresh(display.renderer.get(),resources,config);
                expect(shown==display.draw(fresh,game),"Reused FossilView retained a previous fossil image, offset, outline or caption");
                auto& anchor=game.editField().grid.cells[std::size_t(config.fragmentCell.column*100+config.fragmentCell.row)];const auto saved=anchor;anchor&=0xffffff00u;
                const auto absent=display.draw(reused,game);unsigned changed=0;for(std::size_t i=0;i<shown.size();++i) { changed+=shown[i]!=absent[i]; }
                expect(changed>25,"Selected campaign fragment/outline produced no visible pixels at its native anchor");anchor=saved;++visited;
            }
        }
    }
    expect(visited==90 && setups.size()==4,"Campaign renderer did not cover all 90 configurations and four native setups");
}
int prepare(FossilRuntime& game) {
    game.clearScriptedGrid();auto& grid=game.editField().grid;grid.originY=-50;grid.lastRow=2;
    const int c=std::max(1,game.field().config.width/66-1);grid.cells[std::size_t(c*100)]=1;grid.cells[std::size_t((c+1)*100)]=1;
    grid.cells[std::size_t((c-1)*100+1)]=50;grid.cells[std::size_t((c-1)*100+2)]=51;
    game.setScriptedReady(true);game.setGates({});game.editKroney().setDuration(100000);game.shots().reset(QueuedEgg{1,0},QueuedEgg{2,0});
    for(int x=20;x<=470;++x) {
        const auto p=EggFlight::launch(250,EggFlight::aimAngle(250,x,30),1).predictLanding(grid,game.field().config.width);if(!p) { continue; }
        auto copy=grid;copy.cells[std::size_t(p->column*100+p->row)]=1;copy.lastRow=std::max(copy.lastRow,float(p->row));
        const auto match=resolveEggMatch(copy,*p,1);if(match.matched.size()==3 && match.detached.size()==2) { return x; }
    }
    throw std::runtime_error("No native campaign support-match trajectory");
}
struct Campaign {
    Display& display;const ImageLoader& resources;std::vector<FossilMuseumCollection> created;
    FossilSession session;FossilView view;
    Campaign(Display& d,const ImageLoader& r,FossilMode mode,int fossil=1,int part=1):display(d),resources(r),
        session(std::make_unique<FossilRuntime>(fossilRound(mode,fossil,part),loadFossilFragmentImages(r,fossilRound(mode,fossil,part)).footprint,772,false),
            [this](const FossilMuseumCollection& state){created.push_back(state);return std::make_unique<FossilMuseum>(display.renderer.get(),42,resources,state);},
            [this](const FossilRoundConfig& config){return loadFossilFragmentImages(resources,config).footprint;}),
        view(d.renderer.get(),r,fossilRound(mode,fossil,part)) {}
    bool event(Uint32 type,int x,int y) {
        SDL_Event e{};e.type=type;e.button.windowID=42;e.button.button=SDL_BUTTON_LEFT;e.button.x=x;e.button.y=y;e.button.clicks=1;
        const bool consumed=session.handleMuseumEvent(e,true);
        if(!consumed && type==SDL_MOUSEBUTTONDOWN && x>=150) { session.runtime().aim(x-150,y);expect(session.runtime().click().flightId.has_value(),"SDL campaign click failed to launch"); }
        return consumed;
    }
    void press(int x,int y) { event(SDL_MOUSEBUTTONDOWN,x,y);event(SDL_MOUSEBUTTONUP,x,y); }
    Pixels capture(const std::string& name) { return display.draw(view,session.runtime(),session.museum(),name); }
    void manual() {
        const auto generation=session.roundGeneration();const auto config=session.runtime().field().config;const auto before=session.collectionState();
        press(109,402);expect(session.museum()&&!session.museum()->revealing(),"SDL Sidebar failed to open actual manual Museum");
        const auto tick=session.runtime().ticks();const auto random=session.runtime().randomState();
        event(SDL_MOUSEBUTTONDOWN,610,440);session.update();session.update();event(SDL_MOUSEBUTTONUP,610,440);
        const int page=session.museum()->page();expect(page>=8&&session.runtime().ticks()==tick&&sameRandom(random,session.runtime().randomState()),"Manual Museum did not scroll independently of frozen game");
        capture("campaign-manual-museum.bmp");press(109,402);expect(session.museum()!=nullptr,"Museum owner destroyed its object inside event dispatch");session.update();
        expect(!session.museum()&&session.roundGeneration()==generation&&!session.runtime().transitioning()&&session.runtime().field().config.part==config.part&&
            session.collectionState().collectedMasks==before.collectedMasks,"Manual Museum close advanced the campaign");
        press(109,402);expect(session.museum()&&session.museum()->page()==page,"Campaign lost saved Museum page");
        const auto close=session.museum()->closeBounds();press(close.x+close.w/2,close.y+close.h/2);session.update();expect(!session.museum(),"Manual Museum Close callback was not consumed");
    }
    void collect(const std::string& prefix) {
        auto& game=session.runtime();const auto masks=session.collectionState().collectedMasks;const int x=prepare(game);press(x+150,30);
        for(unsigned i=0;i<200;++i) { session.update();if(!game.impacts().empty()) { break; } }
        expect(game.impacts().size()==1&&game.impacts().front().resolution.matched.size()==3&&game.fallingEggs().size()==2&&!game.fragmentCollected(),
            "Actual SDL support match did not detach both special cells");capture(prefix+"-detached.bmp");
        for(unsigned i=0;i<800&&!session.museum();++i) { session.update(); }
        expect(session.museum()&&session.museum()->revealing()&&game.fragmentCollected()&&game.collectionTicks()==400,"Actual collected fragment did not open Museum at native400");
        expect(created.back().collectedMasks==masks&&session.collectionState().collectedMasks==masks,"Collection mask committed before deferred next-round initialization");
        const auto tick=game.ticks();const auto random=game.randomState();capture(prefix+"-museum-entry.bmp");
        for(unsigned i=0;i<1000&&session.museum()->revealAlpha()<255;++i) { session.update(); }
        expect(session.museum()->revealAlpha()==255&&game.ticks()==tick&&sameRandom(random,game.randomState()),"Actual Museum reveal failed to freeze game and finish its selected alpha");
        capture(prefix+"-museum-revealed.bmp");
    }
};
void progress(Display& display,const ImageLoader& resources,FossilMode mode) {
    Campaign run(display,resources,mode);run.manual();const auto modeName=mode==FossilMode::Strategic?"strategic":"panic";bool widthShake=false;
    for(int part=1;part<=3;++part) {
        const auto prefix=std::string(modeName)+"-campaign-1-"+std::to_string(part);run.collect(prefix);
        const auto generation=run.session.roundGeneration();const auto masks=run.session.collectionState().collectedMasks;
        const auto close=run.session.museum()->closeBounds();run.press(close.x+close.w/2,close.y+close.h/2);
        expect(run.session.museum()&&run.session.roundGeneration()==generation,"Automatic Museum owner changed generation inside SDL dispatch");run.session.update();
        expect(!run.session.museum()&&run.session.runtime().transitioning()&&run.session.roundGeneration()==generation&&run.session.collectionState().collectedMasks==masks,
            "Automatic close bypassed deferred width/alpha setup or committed masks early");
        if(run.session.runtime().field().config.width!=run.session.runtime().displayRound().width) {
            expect(run.session.runtime().grindLoopDesired(),"Native width step did not latch Grind for transition Draw shake");widthShake=true;
        }
        run.capture(prefix+"-transition.bmp");for(unsigned i=0;i<2000&&run.session.roundGeneration()==generation;++i) { run.session.update(); }
        expect(run.session.roundGeneration()==generation+1&&!run.session.nextFragmentUnsupported()&&!run.session.runtime().transitioning(),"Supported campaign next round never committed");
        const auto state=run.session.collectionState();const int nextFossil=part==3?2:1,nextPart=part==3?1:part+1;
        expect(state.firstFossil==1&&state.currentFossil==nextFossil&&state.currentPart==nextPart&&state.collectedMasks[1]==((1u<<unsigned(part))-1u)&&state.collectedMasks[2]==0,
            "Deferred setup lost cumulative masks or part3-to-next-fossil progression");
        expect(run.session.runtime().gameTime()>0&&!run.session.runtime().fragmentStarted()&&!run.session.runtime().shots().started(),"Campaign reset lost cumulative time or retained native started flags");
        expect(!run.session.runtime().grindLoopDesired(),"Committed native width setup retained its Grind/shake latch");
        const auto image=run.capture(prefix+"-next-entry.bmp");FossilView fresh(display.renderer.get(),resources,run.session.runtime().field().config);
        expect(image==display.draw(fresh,run.session.runtime()),"Existing campaign View did not synchronize the committed fragment and caption");
    }
    expect(widthShake,"Resource campaign did not exercise actual native width-motion Draw shake");run.manual();
}
void terminal(Display& display,const ImageLoader& resources,FossilMode mode) {
    const auto properties=Properties::parse(resources.readText("properties/default.xml"));
    Campaign run(display,resources,mode,15,3);run.collect(mode==FossilMode::Strategic?"strategic-terminal":"panic-terminal");
    const auto generation=run.session.roundGeneration();const auto tick=run.session.runtime().ticks();const auto random=run.session.runtime().randomState();
    auto* museum=run.session.museum();expect(museum->closeEnabled()&&museum->closeLabel()==properties.string("BEWARE")&&!museum->rexActive()&&run.session.runtime().completionBonusScore()==0,
        "Last selected part did not enable the native BEWARE stage without prematurely awarding final score");
    auto close=museum->closeBounds();run.press(close.x+close.w/2,close.y+close.h/2);
    expect(run.session.museum()==museum&&museum->rexActive()&&!museum->closeEnabled()&&!run.session.campaignComplete(),"BEWARE skipped Rex or closed the Museum");
    const auto prefix=mode==FossilMode::Strategic?"strategic-terminal":"panic-terminal";bool cracked=false;unsigned rexTicks=0;
    for(;rexTicks<2000&&!museum->rexComplete();++rexTicks) {
        run.session.update();
        if(museum->rexPiecesRemaining()==2&&!cracked) { run.capture(std::string(prefix)+"-rex-cracks.bmp");cracked=true; }
        expect(run.session.runtime().ticks()==tick&&sameRandom(random,run.session.runtime().randomState()),"Terminal Rex advanced the frozen game or application RNG");
    }
    expect(cracked&&rexTicks==898&&museum->rexComplete()&&museum->closeEnabled()&&museum->closeLabel()==properties.string("END_GAME")&&run.session.runtime().completionBonusScore()==10000,
        "Rex did not complete its cracks/animation, award10000 once and enable END_GAME");run.capture(std::string(prefix)+"-congratulations.bmp");
    for(unsigned i=0;i<20;++i) { run.session.update(); }expect(run.session.runtime().completionBonusScore()==10000,"Rex completion bonus repeated");
    close=museum->closeBounds();run.press(close.x+close.w/2,close.y+close.h/2);expect(run.session.museum()==museum,"END_GAME destroyed Museum inside SDL event batch");run.session.update();
    expect(!run.session.museum()&&run.session.campaignComplete()&&run.session.runtime().field().config.fossil==15&&run.session.runtime().field().config.part==3&&run.session.roundGeneration()==generation,
        "Last native fragment cycled back or created another round instead of finite completion");
    for(unsigned i=0;i<200;++i) { run.session.update(); }
    expect(run.session.runtime().ticks()==tick&&sameRandom(random,run.session.runtime().randomState()),"Finite campaign completion kept diagnostic gameplay alive");
}
}
int main(int argc,char** argv) {
    try {
        expect(argc==3,"Expected data directory and output directory");SDL_setenv("SDL_AUDIODRIVER","dummy",1);SDL_SetMainReady();expect(SDL_Init(0)==0,SDL_GetError());
        struct Quit { ~Quit() { SDL_Quit(); } } quit;
        Display display(std::filesystem::u8path(argv[2]));const ImageLoader resources(std::filesystem::u8path(argv[1]));
        allConfigs(display,resources);for(const auto mode:{FossilMode::Strategic,FossilMode::Panic}) { progress(display,resources,mode); }
        { std::ofstream out(display.output/"normal-campaign-coverage.txt");out<<"90 real native configurations/masks and all four setups; both modes actual SDL support matches, automatic Museum reveals, deferred cumulative masks, manual no-advance and part3-to-next-fossil passed\n"; }
        for(const auto mode:{FossilMode::Strategic,FossilMode::Panic}) { terminal(display,resources,mode); }
        std::ofstream out(display.output/"coverage.txt");out<<"90 real native configurations/masks and all four setups; real SDL support matches, automatic Museum reveals, deferred cumulative masks, manual no-advance, part3-to-next-fossil, finite15/3 and synchronized passive clipped View passed\n";
        std::cout<<"Fossil real-resource campaign masks, SDL collection/Museum, deferred progression, finite ending and synchronized clipped View passed\n";return 0;
    } catch(const std::exception& e) { std::cerr<<e.what()<<'\n';return 1; }
}
