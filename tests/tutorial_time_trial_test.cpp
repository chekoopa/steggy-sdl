#include "tutorial_overlay.h"
#include "time_trial_runtime.h"
#include "time_trial_view.h"
#include "fossil_session.h"
#include "fossil_museum.h"
#include "fossil_fragment.h"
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
void scenario(SDL_Renderer* renderer,const ImageLoader& resources,const std::filesystem::path& output,bool fromFossil)
{
    unsigned factories=0,museums=0;TutorialSession* live=nullptr;
    std::unique_ptr<TimeTrialRuntime> reference;std::optional<EggRandom> inherited;
    TutorialSession::FossilFactory fossilFactory;
    if(fromFossil) {
        const auto config=initialFossilRound(FossilMode::Strategic);const auto images=loadFossilFragmentImages(resources,config);
        fossilFactory=[&,config,mask=images.footprint](EggRandom random) {
            return std::make_unique<FossilSession>(std::make_unique<FossilRuntime>(config,mask,std::move(random),true),
                [&](const FossilMuseumCollection& collection) { ++museums;return std::make_unique<FossilMuseum>(renderer,1,resources,collection); });
        };
    }
    TutorialSession session(12345,{},std::move(fossilFactory),[&](EggRandom random) {
        ++factories;inherited=random;
        expect(live && sameRandom(random,live->fossil() ? live->fossil()->runtime().randomState() : live->runtime().randomState()),
            "TimeTrial factory did not inherit both RNG streams from the active game");
        reference=std::make_unique<TimeTrialRuntime>(2,random,true);
        return std::make_unique<TimeTrialRuntime>(2,std::move(random),true);
    });live=&session;
    TutorialOverlay overlay(renderer,1,resources);TimeTrialView view(renderer,resources);
    const auto update=[&] {
        const auto before=session.activeTicks();const bool wasTime=session.timeTrial()!=nullptr;
        session.update();overlay.sync(session);
        if(wasTime && session.timeTrial() && session.activeTicks()!=before) { view.update(false); }
    };
    const auto wait=[&](int state,unsigned limit=2000) {
        for(unsigned tick=0;tick<limit && (!session.step() || session.step()->state!=state);++tick) {
            expect(!session.unsupportedEntry() && !session.completed(),"Unexpected unsupported/completed Tutorial entry");update();
        }
        expect(session.step() && session.step()->state==state && overlay.visible(),"TimeTrial Tutorial did not display expected scene");
    };
    const auto press=[&](SDL_Rect bounds,int id) {
        const int state=session.flow().state();expect(overlay.handleEvent(mouse(SDL_MOUSEBUTTONDOWN,bounds),true),"Tutorial did not capture SDL down");
        expect(overlay.takeRequest()==-1,"Tutorial widget fired on down");expect(overlay.handleEvent(mouse(SDL_MOUSEBUTTONUP,bounds),true),"Tutorial lost captured SDL up");
        const int request=overlay.takeRequest();expect(request==id && overlay.takeRequest()==-1 && session.flow().state()==state,"Tutorial callback lost native event-batch deferral");
        expect(session.button(request),"Session rejected actual Tutorial SDL callback");overlay.sync(session);
    };
    const auto next=[&](int state) { press(overlay.continueBounds(),100);wait(state); };
    wait(1);next(2);next(3);
    const auto step=*session.step();
    if(fromFossil) {
        press({step.x+10,step.y+158,140,18},1002);wait(80);
        for(int state=81;state<=93;++state) { next(state); }
        auto& fossil=*session.fossil();
        const auto museumPress=[&](SDL_Rect bounds) {
            expect(fossil.handleMuseumEvent(mouse(SDL_MOUSEBUTTONDOWN,bounds),true),"Fossil Museum did not capture SDL down");
            expect(fossil.handleMuseumEvent(mouse(SDL_MOUSEBUTTONUP,bounds),true),"Fossil Museum did not consume captured SDL up");
        };
        museumPress(FossilSession::museumButtonBounds());wait(94);
        for(int state=95;state<=98;++state) { next(state); }
        expect(fossil.museum() && session.step()->waitForGame,"Fossil98 did not own a real waiting Museum");
        museumPress(fossil.museum()->closeBounds());update();expect(!fossil.museum() && session.flow().state()==99,"Actual Museum close did not request native99");
    } else { press({step.x+10,step.y+177,140,18},1003); }
    for(unsigned tick=0;tick<100 && !session.timeTrial();++tick) { update(); }
    expect(session.timeTrial() && session.flow().enteredState()==99 && session.flow().state()==100 && factories==1 && inherited,
        "Tutorial99 did not create exactly one real TimeTrial backend");
    auto& game=*session.timeTrial();
    expect(game.isTutorial() && game.field().difficulty==2 && game.field().width==416 && game.field().grid.eggTypeLimit()==7 &&
        game.field().rows==30 && game.field().hatchPeriodTicks==5000000 && game.rowsToGo()==30 &&
        game.scriptGates().inputBlocked580==1 && game.scriptGates().aimOnly128==1 && !game.scriptGates().countdown336,
        "TimeTrial99 lost native Normal field, finite rows, Tutorial hatch override or gates");
    expect(game.field().grid.cells==reference->field().grid.cells && sameRandom(game.randomState(),reference->randomState()),
        "TimeTrial replacement did not follow inherited RNG field initialization");
    TimeTrialRuntime fresh(2,12345,true);expect(!sameRandom(game.randomState(),fresh.randomState()),"TimeTrial factory reseeded from startup seed");
    const auto oldTicks=session.runtime().ticks();const auto oldRandom=session.runtime().randomPreview();
    const auto fossilTicks=session.fossil() ? session.fossil()->runtime().ticks() : 0;
    const auto fossilRandom=session.fossil() ? session.fossil()->runtime().randomPreview() : std::pair<unsigned,std::uint32_t>{};
    const auto capture=[&](const char* name) {
        SDL_RenderSetClipRect(renderer,nullptr);SDL_SetRenderDrawColor(renderer,24,28,32,255);SDL_RenderClear(renderer);
        const SDL_Rect incoming{10,15,620,450};SDL_RenderSetClipRect(renderer,&incoming);
        const auto tick=game.ticks(),time=game.gameTime();const auto random=game.randomPreview();const auto cells=game.field().grid.cells;
        const int state=session.flow().state(),delay=session.flow().entryDelay();const auto rows=game.rowsToGo();
        view.draw(game,250,40);overlay.draw();
        expect(game.ticks()==tick && game.gameTime()==time && game.randomPreview()==random && game.field().grid.cells==cells && game.rowsToGo()==rows &&
            session.flow().state()==state && session.flow().entryDelay()==delay,"TimeTrial/Tutor Draw advanced grid, rows, clocks, delay or RNG");
        SDL_Rect after{};SDL_RenderGetClipRect(renderer,&after);expect(SDL_RenderIsClipEnabled(renderer) && after.x==incoming.x && after.y==incoming.y &&
            after.w==incoming.w && after.h==incoming.h,"TimeTrial Tutorial Draw changed caller clip");
        std::vector<std::uint32_t> pixels(640*480);expect(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),640*4)==0,SDL_GetError());
        auto* image=SDL_CreateRGBSurfaceWithFormatFrom(pixels.data(),640,480,32,640*4,SDL_PIXELFORMAT_ARGB8888);expect(image!=nullptr,SDL_GetError());
        const auto path=output/((fromFossil ? "fossil-" : "direct-")+std::string(name));const int result=SDL_SaveBMP(image,path.u8string().c_str());SDL_FreeSurface(image);expect(result==0,SDL_GetError());
    };
    wait(100);capture("tutorial-time-trial-100.bmp");next(101);next(102);next(103);
    expect(session.step()->waitForGame && !session.button(100) && game.shots().acceptedClicks()==0 &&
        !game.scriptGates().inputBlocked580 && !game.scriptGates().aimOnly128,"TimeTrial103 did not enable the actual practical lesson");
    const auto gameClick=[&] {
        const auto before=game.shots().acceptedClicks();session.aim(250,40);
        const auto down=mouse(SDL_MOUSEBUTTONDOWN,{400,40,1,1});expect(!overlay.handleEvent(down,true),"Practical field click was captured by hidden Continue");
        const bool launched=session.click();overlay.handleEvent(mouse(SDL_MOUSEBUTTONUP,{400,40,1,1}),true);
        expect(game.shots().acceptedClicks()==before+1,"Real SDL field click did not increment native accepted counter");return launched;
    };
    session.setPaused(true);const auto pauseTick=game.ticks();const auto pauseRandom=game.randomPreview();
    for(int tick=0;tick<30;++tick) { update(); }
    expect(session.paused() && game.ticks()==pauseTick && game.randomPreview()==pauseRandom && session.flow().state()==103,"Pause did not freeze active TimeTrial and Tutor");
    session.setPaused(false);
    if(fromFossil) {
        unsigned launched=0;for(int click=0;click<4;++click) { launched+=gameClick(); }
        expect(launched==1 && game.shots().acceptedClicks()==4 && session.flow().state()==103,"Empty accepted clicks were replaced by projectile completions");
        update();expect(session.flow().state()==104,"Native103 did not advance after four accepted field clicks");
    } else {
        // Let the actual finite field reach its own movement limit, then use
        // four real projectiles. No grid, movement or gate values are forced.
        for(int tick=0;tick<500;++tick) { update(); }
        capture("tutorial-time-trial-103.bmp");bool movedUp=false;unsigned launched=0;
        const auto practiceUpdate=[&] {
            const auto y=game.field().grid.originY;update();movedUp=movedUp || game.field().grid.originY<y;
        };
        for(unsigned shot=0;shot<4;++shot) {
            for(int tick=0;tick<1500 && (!game.shots().loaded() || !game.shots().flights().empty());++tick) { practiceUpdate(); }
            expect(session.flow().state()==103 && game.shots().loaded() && game.shots().flights().empty(),"TimeTrial did not naturally reload for practice");
            launched+=gameClick();
            for(int tick=0;tick<1500 && !game.shots().flights().empty();++tick) {
                practiceUpdate();
            }
        }
        // The native motion stage consumes the previous common-update bottom:
        // a newly attached last-row egg can lift the field after impact, while
        // Steggy is reloading, rather than inside the projectile's flight tick.
        for(int tick=0;tick<30;++tick) { practiceUpdate(); }
        if(launched!=4 || game.shots().acceptedClicks()!=4 || !movedUp || game.lost() || game.won()) {
            throw std::runtime_error("Real TimeTrial practice failed: launched="+std::to_string(launched)+" accepted="+
                std::to_string(game.shots().acceptedClicks())+" movedUp="+std::to_string(movedUp)+" lost="+std::to_string(game.lost())+
                " won="+std::to_string(game.won())+" bottom="+std::to_string(game.cachedBottom())+" y="+std::to_string(game.field().grid.originY));
        }
    }
    wait(104);capture("tutorial-time-trial-104.bmp");expect(!session.click(),"TimeTrial104 did not restore blocked firing");
    next(105);const auto& pointer=*session.step();
    expect(pointer.x==470 && pointer.y==313 && pointer.width==260 && pointer.height==155 && pointer.insetY==25 && pointer.target &&
        pointer.target->x==595 && pointer.target->y==313,"Rows-To-Go105 arrow geometry changed");
    expect(timeTrialRowsText(game.field().grid.lastRow,false)==std::to_string(game.rowsToGo()),"Real Rows-To-Go text lost finite field count");
    capture("tutorial-time-trial-105.bmp");
    for(int state=106;state<=110;++state) { next(state); }
    capture("tutorial-time-trial-110.bmp");press(overlay.continueBounds(),100);
    for(int tick=0;tick<40 && !session.completed();++tick) { update(); }
    expect(session.completed() && session.flow().state()==111 && session.flow().enteredState()==111 && !session.step() && !overlay.visible() &&
        !session.unsupportedEntry() && factories==1 && museums==(fromFossil?1u:0u),"Tutorial111 did not emit real completion without a fabricated page/boundary");
    const auto endTick=game.ticks(),endTime=game.gameTime();const auto endRandom=game.randomPreview();const auto endCells=game.field().grid.cells;
    for(int tick=0;tick<100;++tick) { update(); }session.aim(400,200);
    expect(!session.click() && !session.button(100) && game.ticks()==endTick && game.gameTime()==endTime && game.randomPreview()==endRandom &&
        game.field().grid.cells==endCells && session.runtime().ticks()==oldTicks && session.runtime().randomPreview()==oldRandom &&
        (!session.fossil() || (session.fossil()->runtime().ticks()==fossilTicks && session.fossil()->runtime().randomPreview()==fossilRandom)),
        "Completed Tutorial or inactive backends kept advancing simulation/input");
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
        scenario(renderer.get(),resources,output,false);scenario(renderer.get(),resources,output,true);
        std::cout<<"Tutorial TimeTrial99..111, real SDL practice/Museum continuation, inherited RNG and completion passed\n";return 0;
    } catch(const std::exception& e) { std::cerr<<e.what()<<'\n';return 1; }
}
