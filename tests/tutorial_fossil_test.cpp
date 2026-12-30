#include "tutorial_overlay.h"
#include "fossil_session.h"
#include "fossil_museum.h"
#include "fossil_view.h"
#include "stomped_board_preview.h"
#include <iostream>
#include <memory>
#include <stdexcept>

namespace {
void expect(bool v,const char* message) { if(!v) { throw std::runtime_error(message); } }
SDL_Event mouse(Uint32 type,SDL_Rect bounds)
{
    SDL_Event e{};e.type=type;e.button.windowID=1;e.button.button=SDL_BUTTON_LEFT;e.button.clicks=1;
    e.button.x=bounds.x+bounds.w/2;e.button.y=bounds.y+bounds.h/2;return e;
}
bool sameRandom(EggRandom a,EggRandom b)
{
    for(unsigned i=0;i<64;++i) { if(a.range(20)!=b.range(20) || a.fallback()!=b.fallback()) { return false; } }return true;
}
void scenario(SDL_Renderer* renderer,const ImageLoader& resources,const std::filesystem::path& output,bool earlyClose,bool fromStomped)
{
    unsigned factories=0,museums=0;std::optional<EggRandom> inherited;std::unique_ptr<FossilRuntime> reference;
    TutorialSession* live=nullptr;
    const auto config=initialFossilRound(FossilMode::Strategic);
    const auto images=loadFossilFragmentImages(resources,config);
    TutorialSession::StompedFactory stomped;
    if(fromStomped) { stomped=[&](EggRandom random) {
        return std::make_unique<StompedBoardPreview>(renderer,1,resources,StompedLevels::load(resources,"default.egg"),2,12345,
            StompedBoardPreview::Start::Arrival,std::shared_ptr<ComboAnnouncements>{},std::shared_ptr<Sexy::LegacyMTRand>{},std::optional<EggRandom>{std::move(random)},true);
    }; }
    TutorialSession session(12345,std::move(stomped),[&](EggRandom random) {
        ++factories;inherited=random;
        expect(live && sameRandom(random,live->stomped() ? live->stomped()->randomState() : live->runtime().randomState()),
            "Fossil factory did not inherit both RNG streams from the actual active backend");
        reference=std::make_unique<FossilRuntime>(config,images.footprint,random,true);
        auto game=std::make_unique<FossilRuntime>(config,images.footprint,std::move(random),true);
        return std::make_unique<FossilSession>(std::move(game),[&](const FossilMuseumCollection& collection) {
            ++museums;expect(collection.collectedMasks[1]==0,"Manual Museum fabricated a collected first fragment");
            return std::make_unique<FossilMuseum>(renderer,1,resources,collection);
        });
    });live=&session;
    TutorialOverlay overlay(renderer,1,resources);FossilView view(renderer,resources,config);
    const auto update=[&] {
        const auto before=session.activeTicks();const bool wasFossil=session.fossil()!=nullptr;
        session.update();overlay.sync(session);
        if(wasFossil && session.fossil() && session.activeTicks()!=before) { view.update((session.fossil()->runtime().bonusMask()&1)!=0); }
    };
    const auto wait=[&](int state,unsigned limit=2000) {
        for(unsigned tick=0;tick<limit && (!session.step() || session.step()->state!=state);++tick) {
            expect(!session.unsupportedEntry(),"Unexpected unsupported Tutorial entry");update();
        }
        expect(session.step() && session.step()->state==state && overlay.visible(),"Fossil Tutorial did not display the expected scene");
    };
    const auto press=[&](SDL_Rect bounds,int id) {
        const auto state=session.flow().state();expect(overlay.handleEvent(mouse(SDL_MOUSEBUTTONDOWN,bounds),true),"Tutorial did not capture SDL down");
        expect(overlay.takeRequest()==-1,"Tutorial widget fired on down");
        expect(overlay.handleEvent(mouse(SDL_MOUSEBUTTONUP,bounds),true),"Tutorial did not consume captured up");
        const int request=overlay.takeRequest();expect(request==id && overlay.takeRequest()==-1 && session.flow().state()==state,
            "Tutorial callback id/event-batch deferral changed");expect(session.button(request),"Session rejected actual Tutorial SDL callback");overlay.sync(session);
    };
    const auto next=[&](int state) { press(overlay.continueBounds(),100);wait(state); };
    const auto museumPress=[&](SDL_Rect bounds) {
        expect(session.fossil()->handleMuseumEvent(mouse(SDL_MOUSEBUTTONDOWN,bounds),true),"Museum did not capture real SDL down");
        expect(session.fossil()->handleMuseumEvent(mouse(SDL_MOUSEBUTTONUP,bounds),true),"Museum did not consume real SDL up");
    };
    wait(1);next(2);next(3);
    if(fromStomped) {
        const auto step=*session.step();press({step.x+10,step.y+139,140,18},1001);wait(67);
        for(int state=68;state<=71;++state) { next(state); }
        auto& board=*session.stomped();
        for(int tick=0;tick<4000 && (board.enteringRound() || board.changingCharge());++tick) { update(); }
        next(72);
        const auto practice=[&](int state,int expected) {
            for(int tick=0;tick<10000 && session.flow().state()==state;++tick) {
                if(board.hasLoadedEgg() && !board.shotInFlight() && !board.enteringRound() && !board.changingCharge()) {
                    session.aim(250+board.horizontalOffset(),40);session.click();
                }update();
            }wait(expected);
        };
        practice(72,73);next(74);practice(74,75);next(76);next(77);next(78);press(overlay.continueBounds(),100);
    } else {
        const auto step=*session.step();press({step.x+10,step.y+158,140,18},1002);
    }
    for(unsigned tick=0;tick<100 && !session.fossil();++tick) { update(); }
    expect(session.fossil() && factories==1 && inherited && session.flow().enteredState()==79 && session.flow().state()==80,
        "Native Tutorial79 did not create exactly one real Fossil backend");
    auto& fossil=*session.fossil();auto& game=fossil.runtime();
    expect(session.gameGeneration()==(fromStomped?2u:1u) && game.isTutorial() && game.field().config.mode==FossilMode::Strategic &&
        game.field().config.part==1 && game.field().hatchPeriodTicks==5000000 && game.kroney().duration()==100000.f &&
        game.scriptGates().inputBlocked580==1 && game.scriptGates().aimOnly128==1 && game.scriptGates().countdown336==0,
        "Tutorial79 lost native replacement mode, hatch period, Kroney duration or gates");
    expect(game.field().grid.cells==reference->field().grid.cells && sameRandom(game.randomState(),reference->randomState()),
        "Fossil first field did not follow native inherited RNG initialization order");
    FossilRuntime fresh(config,images.footprint,12345,true);
    expect(!sameRandom(game.randomState(),fresh.randomState()),"Fossil replacement reseeded from the startup seed");
    const auto endlessTicks=session.runtime().ticks();const auto endlessRandom=session.runtime().randomPreview();
    const auto stompedTicks=session.stomped() ? session.stomped()->tutorialTicks() : 0;
    wait(80);
    const auto capture=[&](const char* filename) {
        SDL_RenderSetClipRect(renderer,nullptr);SDL_SetRenderDrawColor(renderer,24,28,32,255);SDL_RenderClear(renderer);
        const SDL_Rect incoming{10,15,620,450};SDL_RenderSetClipRect(renderer,&incoming);
        const auto tick=session.activeTicks(),time=game.gameTime();const auto random=game.randomPreview();const auto cells=game.field().grid.cells;
        const auto tutorState=session.flow().state(),delay=session.flow().entryDelay();const auto museumTick=fossil.museum() ? fossil.museum()->ticks() : 0;
        view.draw(game,250,40);if(fossil.museum()) { fossil.museum()->draw(); }overlay.draw();
        expect(session.activeTicks()==tick && game.gameTime()==time && game.randomPreview()==random && game.field().grid.cells==cells &&
            session.flow().state()==tutorState && session.flow().entryDelay()==delay && (!fossil.museum() || fossil.museum()->ticks()==museumTick),
            "Tutorial Fossil Draw advanced RNG, grid, game/Museum clocks or Tutor delay");
        SDL_Rect after{};SDL_RenderGetClipRect(renderer,&after);
        expect(SDL_RenderIsClipEnabled(renderer) && after.x==incoming.x && after.y==incoming.y && after.w==incoming.w && after.h==incoming.h,
            "Tutorial Fossil Draw changed caller clip");
        std::vector<std::uint32_t> pixels(640*480);expect(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),640*4)==0,SDL_GetError());
        auto* image=SDL_CreateRGBSurfaceWithFormatFrom(pixels.data(),640,480,32,640*4,SDL_PIXELFORMAT_ARGB8888);expect(image!=nullptr,SDL_GetError());
        const auto path=output/((fromStomped ? "stomped-" : earlyClose ? "closed-" : "open-")+std::string(filename));
        const int result=SDL_SaveBMP(image,path.u8string().c_str());SDL_FreeSurface(image);expect(result==0,SDL_GetError());
    };
    capture("tutorial-fossil-80.bmp");
    for(int state=81;state<=93;++state) {
        next(state);expect(!session.click(),"Fossil explanation accepted a projectile");
        if(state==82) { const auto& s=*session.step();expect(s.x==380 && s.y==113 && s.width==320 && s.height==160 && s.insetY==30 &&
            s.target && s.target->x==384 && s.target->y==113,"Native Fossil82 geometry changed");capture("tutorial-fossil-82.bmp"); }
        if(state==88) { const auto& s=*session.step();expect(s.x==400 && s.y==170 && s.width==330 && s.height==155 && s.insetY==25 &&
            s.target && s.target->x==569 && s.target->y==103,"Native Kroney88 geometry changed");capture("tutorial-fossil-88.bmp"); }
    }
    expect(session.step()->waitForGame && !session.button(100) && !fossil.museum(),"Tutorial93 did not wait for an actual Museum object");
    capture("tutorial-fossil-93.bmp");museumPress(FossilSession::museumButtonBounds());
    expect(fossil.museum() && museums==1 && !fossil.museum()->revealing(),"Sidebar did not own a real manually opened Museum");
    const auto frozenTick=session.activeTicks(),frozenTime=game.gameTime();const auto frozenRandom=game.randomPreview();
    wait(94);expect(session.activeTicks()==frozenTick && game.gameTime()==frozenTime && game.randomPreview()==frozenRandom,
        "Open Museum failed to freeze the real Fossil game");capture("tutorial-fossil-94.bmp");
    session.setPaused(true);const auto museumTick=fossil.museum()->ticks();const int pausedState=session.flow().state();
    for(int tick=0;tick<50;++tick) { update(); }
    expect(session.paused() && fossil.museum()->ticks()==museumTick && session.flow().state()==pausedState && session.activeTicks()==frozenTick,
        "Tutorial pause did not delegate to and freeze real Fossil/Museum");session.setPaused(false);
    next(95);next(96);capture("tutorial-fossil-96.bmp");
    expect(fossil.handleMuseumEvent(mouse(SDL_MOUSEBUTTONDOWN,fossil.museum()->rightBounds()),true),"Real Museum arrow did not capture");
    for(int tick=0;tick<9;++tick) { update(); }
    fossil.handleMuseumEvent(mouse(SDL_MOUSEBUTTONUP,fossil.museum()->rightBounds()),true);
    expect(fossil.museum()->page()==36 && session.activeTicks()==frozenTick,"Real Museum arrow did not scroll independently of frozen gameplay");
    next(97);
    if(earlyClose) { museumPress(fossil.museum()->closeBounds());update();expect(!fossil.museum(),"Manual Museum close did not release its owned object"); }
    next(98);capture("tutorial-fossil-98.bmp");
    if(earlyClose) {
        expect(!session.step()->waitForGame && std::string(session.step()->messageKey)=="AND_THATS_THE_FOSSIL_CHALLENGE",
            "Tutorial98 did not use the already-closed Museum entry branch");press(overlay.continueBounds(),100);
    } else {
        expect(session.step()->waitForGame && !session.button(100) && fossil.museum() &&
            std::string(session.step()->messageKey)=="THATS_THE_FOSSIL_CHALLENGE__CLOSE_THE_MUSEUM_AND_WELL_GO_ON_TO_TIME_TRIAL",
            "Tutorial98 did not wait on the actual live Museum pointer");museumPress(fossil.museum()->closeBounds());update();
        expect(!fossil.museum() && session.flow().state()==99,"Real Museum close did not naturally advance Tutorial98");
    }
    for(int tick=0;tick<40 && !session.unsupportedEntry();++tick) { update(); }
    expect(session.unsupportedEntry()==99 && session.flow().enteredState()==98 && factories==1 && museums==1,
        "Unsupported TimeTrial99 was fabricated, or a backend was recreated");
    const auto boundaryTick=session.activeTicks();const auto boundaryRandom=game.randomPreview();
    for(int tick=0;tick<50;++tick) { update(); }
    expect(session.activeTicks()==boundaryTick && game.randomPreview()==boundaryRandom && session.runtime().ticks()==endlessTicks &&
        session.runtime().randomPreview()==endlessRandom && (!session.stomped() || session.stomped()->tutorialTicks()==stompedTicks),
        "Unsupported boundary or inactive backends advanced simulation");
}
}
int main(int argc,char** argv)
{
    try {
        expect(argc==3,"Expected original data directory and output directory");SDL_SetMainReady();expect(SDL_Init(0)==0,SDL_GetError());
        struct Quit { ~Quit() { SDL_Quit(); } } quit;
        std::unique_ptr<SDL_Surface,decltype(&SDL_FreeSurface)> surface(SDL_CreateRGBSurfaceWithFormat(0,640,480,32,SDL_PIXELFORMAT_ARGB8888),SDL_FreeSurface);
        expect(bool(surface),SDL_GetError());std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)> renderer(SDL_CreateSoftwareRenderer(surface.get()),SDL_DestroyRenderer);
        expect(bool(renderer),SDL_GetError());const ImageLoader resources(std::filesystem::u8path(argv[1]));
        const auto output=std::filesystem::u8path(argv[2]);std::filesystem::create_directories(output);
        scenario(renderer.get(),resources,output,false,false);scenario(renderer.get(),resources,output,true,false);scenario(renderer.get(),resources,output,false,true);
        std::cout<<"Tutorial Fossil native79..98, real SDL Museum branches, continued RNG and boundary99 passed\n";return 0;
    } catch(const std::exception& e) { std::cerr<<e.what()<<'\n';return 1; }
}
