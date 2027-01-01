#include "tutorial_host.h"
#include <algorithm>
#include "title_preview.h"
#include "tutorial_overlay.h"
#include "fossil_session.h"
#include "fossil_museum.h"
#include "time_trial_runtime.h"
#include <array>
#include <iostream>
#include <memory>
#include <stdexcept>

namespace {
void expect(bool value,const std::string& message) { if(!value) { throw std::runtime_error(message); } }
SDL_Event mouse(Uint32 type,int x,int y)
{
    SDL_Event e{}; e.type=type;
    if(type==SDL_MOUSEMOTION) { e.motion.windowID=7; e.motion.x=x; e.motion.y=y; }
    else { e.button.windowID=7; e.button.button=SDL_BUTTON_LEFT; e.button.clicks=1; e.button.x=x; e.button.y=y; }
    return e;
}
struct Audio : AudioSink {
    void sound(const char* name) override { events.emplace_back(name); }
    std::vector<std::string> events;
    void music(MusicCue cue) override { cues.push_back(cue); }
    std::vector<MusicCue> cues;
};
class Route {
public:
    Route(SDL_Renderer* renderer,const ImageLoader& resources,std::filesystem::path output)
        : renderer_(renderer),output_(std::move(output)),app_(renderer,7,resources,"properties/default.xml",{}, {}, {},
            output_/"scores",output_/"unused.dsv"),oracle_(renderer,7,resources)
    {
        app_.setAudio(&audio_);
        for(unsigned i=0;i<20&&!app_.ready();++i) { update(); }
        expect(app_.ready()&&!app_.showingMenu(),"Full route did not load the actual Title screen");
        click(320,450); expect(app_.showingMenu(),"Title Play did not enter Intro");
        update(350); click(430,345);
        expect(app_.menuSelection()==2&&!app_.showingTutorial(),"Main Tutorial click did not only select Tutorial");
        rawClick(490,430); expect(!app_.showingTutorial(),"Tutorial was created inside the menu callback");
        update(); expect(app_.showingTutorial()&&!app_.showingBoard(),"Main Tutorial did not create its actual host");
        wait(1); capture("tutorial-full-01.bmp");
    }
    const TutorialSession& session() const { expect(app_.tutorial()!=nullptr,"Tutorial host disappeared early"); return *app_.tutorial(); }
    const EndlessRuntime& endless() const { return session().runtime(); }
    bool at(int state) const { return app_.tutorial()&&session().step()&&session().step()->state==state&&session().flow().enteredState()==state; }
    std::size_t soundCount(const char* name) const { return std::size_t(std::count(audio_.events.begin(),audio_.events.end(),name)); }
    int flowState() const { return session().flow().state(); }
    void update(unsigned count=1)
    {
        for(unsigned i=0;i<count;++i) {
            app_.update();
            if(app_.tutorial()) {
                expect(!session().unsupportedEntry(),"Full route reached unsupported entry");
                const int entered=session().flow().enteredState();
                if(entered>=0&&entered<112) { seen_[std::size_t(entered)]=true; }
            }
        }
    }
    void wait(int state,unsigned limit=2500)
    {
        for(unsigned i=0;i<limit&&!at(state);++i) { update(); }
        expect(at(state),"Full route did not reach scene "+std::to_string(state)+"; current "+std::to_string(flowState()));
    }
    void until(const std::function<bool()>& ready,unsigned limit,const char* message)
    {
        for(unsigned i=0;i<limit&&!ready();++i) { update(); } expect(ready(),message);
    }
    void next(int state)
    {
        expect(session().step()&&!session().step()->waitForGame,"Continue requested for a practical lesson");
        const int before=flowState(); oracle_.sync(session()); rawClick(oracle_.continueBounds());
        expect(flowState()==before,"Continue changed Tutor during its callback"); update(); wait(state);
    }
    void through(int state)
    {
        while(!at(state)) { expect(session().step()&&session().step()->state<state,"Full route skipped an explanatory scene"); next(session().step()->state+1); }
    }
    void rawClick(SDL_Rect bounds) { rawClick(bounds.x+bounds.w/2,bounds.y+bounds.h/2); }
    void event(const SDL_Event& e) { app_.handleEvent(e,true); }
    void rawClick(int x,int y) { event(mouse(SDL_MOUSEBUTTONDOWN,x,y)); event(mouse(SDL_MOUSEBUTTONUP,x,y)); }
    void click(int x,int y) { rawClick(x,y); update(); }
    void fire(int localX=250,int y=40)
    {
        expect(localX>=0&&localX<490&&y>=0&&y<480,"Shot target lies outside the real field");
        app_.handleEvent(mouse(SDL_MOUSEMOTION,localX+150,y),true); rawClick(localX+150,y);
    }
    void matchShot(unsigned type,int destination)
    {
        until([&] { return !endless().activeChargeSwap()&&endless().field().grid.originY>=-11&&endless().shots().loaded().has_value(); },
            1000,"Scripted match did not finish its natural charge/field arrival");
        const auto& game=endless(); expect(game.shots().loaded()->type()==type,"Scripted lesson loaded the wrong real egg");
        const auto before=game.randomPreview(); int pointer=-1;
        for(int candidate=-1;candidate<=390;++candidate) {
            const int x=candidate<0?250:candidate; if(candidate>=0&&candidate<100) { continue; }
            const auto flight=EggFlight::launch(250,EggFlight::aimAngle(250,x,40),type,game.shots().loaded()->bonus());
            const auto landing=flight.predictLanding(game.field().grid,game.field().width);
            if(!landing) { continue; }
            auto copy=game.field().grid;
            copy.cells[std::size_t(landing->column*100+landing->row)]=type;
            copy.lastRow=std::max(copy.lastRow,float(landing->row));
            if(resolveEggMatch(copy,*landing,type).matched.size()>=3) { pointer=x; break; }
        }
        expect(pointer>=0&&game.randomPreview()==before,"Read-only aim probes found no genuine matching trajectory or advanced RNG");
        const auto accepted=game.shots().acceptedClicks(); fire(pointer);
        expect(game.shots().acceptedClicks()==accepted+1&&!game.shots().flights().empty(),"Title did not forward a real matching shot");
        update(); wait(destination);
    }
    void capture(const char* name)
    {
        SDL_RenderSetClipRect(renderer_,nullptr); SDL_SetRenderDrawColor(renderer_,24,28,32,255); SDL_RenderClear(renderer_);
        app_.draw(); std::vector<std::uint32_t> pixels(640*480);
        expect(SDL_RenderReadPixels(renderer_,nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),640*4)==0,SDL_GetError());
        auto* surface=SDL_CreateRGBSurfaceWithFormatFrom(pixels.data(),640,480,32,640*4,SDL_PIXELFORMAT_ARGB8888);
        expect(surface!=nullptr,SDL_GetError()); const int saved=SDL_SaveBMP(surface,(output_/name).u8string().c_str());
        SDL_FreeSurface(surface); expect(saved==0,SDL_GetError());
    }
    void finish()
    {
        expect(at(110),"Full route tried to complete before scene 110");
        oracle_.sync(session()); rawClick(oracle_.continueBounds());
        expect(app_.showingTutorial(),"Final Continue destroyed Tutorial inside the callback");
        for(unsigned i=0;i<100&&app_.showingTutorial();++i) { update(); }
        update();
        expect(!app_.showingTutorial()&&!app_.showingBoard()&&app_.showingMenu()&&app_.menuPage()==IntroPage::Main&&
            app_.menuSelection()==0&&!app_.showingNewGameConfirmation()&&!app_.quitRequested(),
            "Native completion 111 did not return to Intro Main New Game");
        for(unsigned i=0;i<111;++i) { expect(seen_[i],"Full menu route omitted actual entry "+std::to_string(i)); }
        for(const auto cue:audio_.cues) { expect(cue==MusicCue::Intro,"Tutorial replaced the existing Intro music cue"); }
        capture("tutorial-full-return-main.bmp");
    }
private:
    SDL_Renderer* renderer_;
    std::filesystem::path output_;
    Audio audio_;
    TitlePreview app_;
    TutorialOverlay oracle_;
    std::array<bool,112> seen_{};
};

void basics(Route& r)
{
    r.through(16); r.matchShot(1,17); r.through(21); r.matchShot(2,22);
    r.through(27); r.matchShot(3,28);
    expect(r.endless().babiesHatched()==1,"Natural green match did not hatch the marked baby");
    r.until([&] { return r.endless().rewardsIssued()!=0; },1500,"Bonus baby did not fall past its real reward boundary");
    for(unsigned tick=0;tick<2000&&r.flowState()==28;++tick) {
        if(r.endless().shots().loaded()&&r.endless().shots().flights().empty()) { r.fire(); } r.update();
    }
    r.wait(29); expect(r.endless().shots().loaded()&&r.endless().shots().loaded()->bonus()!=0,"Real feeder did not supply the baby reward");
    r.capture("tutorial-full-29-bonus.bmp"); r.through(39); r.matchShot(2,40);
    expect(r.endless().bonusMask()&1,"Real Lightbulb collection did not activate"); r.through(43);
    unsigned dangerShots=0;
    for(unsigned tick=0;tick<25000&&r.flowState()==43;++tick) {
        if(r.endless().shots().loaded()&&r.endless().shots().flights().empty()) { r.fire(); ++dangerShots; } r.update();
    }
    r.wait(44);
    expect(dangerShots>0&&r.endless().dangerTicks()>30&&r.endless().scriptGates().countdown336==1,
        "Real shots did not produce and freeze the dangerous field");
    r.capture("tutorial-full-44-warning.bmp"); r.next(45); r.wait(46,2000);
    expect(r.endless().motion().phase()==EndlessMotion::Phase::GameOver&&r.endless().motion().gameOverAlpha()>50,
        "Natural danger did not crush and fade before OUCH");
    r.capture("tutorial-full-46-loss.bmp"); r.through(49); r.next(51);
    expect(r.endless().sectionResetCount()==1&&r.endless().shots().acceptedClicks()==0,
        "Native entry 50 did not create its new actual Endless game");
    r.through(54); unsigned practice=0;
    for(unsigned tick=0;tick<2500&&r.flowState()==54;++tick) {
        if(r.endless().shots().loaded()&&r.endless().shots().flights().empty()) { r.fire(); ++practice; } r.update();
    }
    r.wait(55); expect(practice>=4,"Endless practice did not use four genuine shots"); r.through(57);
    r.wait(58,2500); expect(!r.endless().whirleys().empty(),"Kroney did not create the actual Whirley");
    r.through(62); unsigned carrierShots=0;
    for(unsigned tick=0;tick<2000&&r.flowState()==62;++tick) {
        const auto& game=r.endless();
        if(!game.whirleysShot()&&game.shots().loaded()&&game.shots().flights().empty()&&!game.whirleys().empty()) {
            const auto carry=game.whirleys().front().carryCenter(); r.fire(carry.x,carry.y); ++carrierShots;
        }
        r.update();
    }
    r.wait(63);
    expect(carrierShots>0&&r.endless().whirleysShot()==1&&r.endless().whirleys().empty(),
        "Real carried-egg shot did not finish Whirley's departure");
    r.capture("tutorial-full-63-whirley.bmp"); r.through(65); r.next(67);
}

void stomped(Route& r)
{
    expect(r.session().stomped()&&r.session().gameGeneration()==2,"Full route did not enter actual Stomped once");
    r.through(71);
    r.until([&] { const auto& b=*r.session().stomped(); return !b.enteringRound()&&!b.changingCharge(); },
        5000,"Stomped arrival did not finish naturally");
    r.next(72);
    expect(r.session().stomped()->pressure().remaining()==5,"Stomped entry 72 did not set native Mama Meter");
    const auto practice=[&](int state,int destination) {
        unsigned launches=0;
        for(unsigned tick=0;tick<12000&&r.flowState()==state;++tick) {
            const auto& board=*r.session().stomped();
            if(board.hasLoadedEgg()&&!board.shotInFlight()&&!board.enteringRound()&&!board.changingCharge()) {
                const auto before=board.acceptedTutorialClicks(); r.fire(250+board.horizontalOffset());
                expect(board.acceptedTutorialClicks()==before+1&&board.shotInFlight(),"Title did not forward a genuine Stomped flight"); ++launches;
            }
            r.update();
        }
        r.wait(destination); expect(launches>0,"Stomped practical lesson advanced without real shots");
    };
    practice(72,73); expect(r.session().stomped()->pressure().remaining()<4,"Completed Stomped shots did not lower remaining below four");
    r.next(74); practice(74,75);
    expect(r.session().stomped()->pressure().remaining()>4,"Completed Stomped shots did not wrap Mama Meter");
    r.capture("tutorial-full-75-meter.bmp"); r.through(78); r.next(80);
}

void fossil(Route& r)
{
    expect(r.session().fossil()&&r.session().gameGeneration()==3,"Full route did not enter actual Fossil once");
    r.through(93); expect(r.session().step()->waitForGame&&!r.session().fossil()->museum(),"Museum lesson did not wait for a live Museum");
    const auto frozen=r.session().activeTicks(); r.rawClick(FossilSession::museumButtonBounds()); r.update();
    expect(r.session().fossil()->museum()!=nullptr,"Actual Sidebar click did not open Museum through Title");
    r.wait(94); expect(r.session().activeTicks()==frozen,"Open Museum advanced the underlying Fossil runtime");
    r.through(96); r.capture("tutorial-full-96-museum.bmp");
    const auto* museum=r.session().fossil()->museum(); const int page=museum->page(); const auto bounds=museum->rightBounds();
    const int x=bounds.x+bounds.w/2,y=bounds.y+bounds.h/2;
    // Holding the actual SDL button scrolls Museum while game ticks stay still.
    r.event(mouse(SDL_MOUSEBUTTONDOWN,x,y)); r.update(9); r.event(mouse(SDL_MOUSEBUTTONUP,x,y));
    museum=r.session().fossil()->museum(); expect(museum!=nullptr,"Museum vanished while selecting its arrow");
    expect(museum->page()==page+36&&r.session().activeTicks()==frozen,"Real Museum arrow failed to scroll independently of the frozen field");
    r.through(98); expect(r.session().step()->waitForGame&&r.session().fossil()->museum(),
        "Tutorial 98 bypassed the actual Museum close condition");
    r.rawClick(r.session().fossil()->museum()->closeBounds()); r.update(); r.wait(100);
    expect(r.session().timeTrial()&&r.session().gameGeneration()==4&&!r.session().fossil()->museum(),
        "Actual Museum close did not create Time Trial at entry 99");
}

void timeTrial(Route& r)
{
    r.through(103); expect(r.session().step()->waitForGame,"Time Trial practical lesson was replaced by Continue");
    r.update(500); bool movedUp=false; unsigned launched=0;
    const auto practiceUpdate=[&] {
        const auto y=r.session().timeTrial()->field().grid.originY; r.update();
        movedUp=movedUp||r.session().timeTrial()->field().grid.originY<y;
    };
    for(unsigned shot=0;shot<4;++shot) {
        for(unsigned tick=0;tick<2000&&(!r.session().timeTrial()->shots().loaded()||!r.session().timeTrial()->shots().flights().empty());++tick) {
            practiceUpdate();
        }
        const auto& game=*r.session().timeTrial();
        expect(r.flowState()==103&&game.shots().loaded()&&game.shots().flights().empty(),"Time Trial did not naturally reload for genuine practice");
        const auto accepted=game.shots().acceptedClicks(); const auto rubber=r.soundCount("rubbershot"),land=r.soundCount("egglands")+r.soundCount("explosion");r.fire();
        expect(r.soundCount("rubbershot")==rubber+1,"Time Trial tutorial launch SFX missing or duplicated");
        expect(game.shots().acceptedClicks()==accepted+1&&!game.shots().flights().empty(),"Title did not forward a genuine Time Trial shot"); ++launched;
        for(unsigned tick=0;tick<2000&&!game.shots().flights().empty();++tick) { practiceUpdate(); }
        expect(game.shots().flights().empty(),"Time Trial projectile did not finish its natural flight");
        expect(r.soundCount("egglands")+r.soundCount("explosion")>land,"Time Trial tutorial impact did not reach AudioSink");
    }
    for(unsigned tick=0;tick<30;++tick) { practiceUpdate(); }
    r.wait(104);
    expect(launched==4&&r.session().timeTrial()->shots().acceptedClicks()==4&&movedUp&&!r.session().timeTrial()->lost()&&
        !r.session().timeTrial()->won()&&r.session().timeTrial()->elapsedTicks()<0,
        "Time Trial practice failed to exercise four shots, elapsed timer and natural upward movement");
    r.next(105); r.capture("tutorial-full-105-time-trial.bmp"); r.through(110); r.finish();
}
}

void fossilAudio(SDL_Renderer* renderer,const ImageLoader& resources) {
    struct Recording : AudioSink {
        std::vector<std::string> events;unsigned musicCount=0;
        void sound(const char* name) override { events.emplace_back(name); }
        void music(MusicCue) override { ++musicCount; }
    } audio;
    auto actor=std::make_shared<ComboAnnouncements>();
    TutorialHost host(renderer,7,resources,EggRandom(381,762),actor);host.setAudio(&audio);
    host.handleEvent(SDL_Event{},true);
    for(unsigned i=0;i<2000&&!host.session().step();++i) { host.update(); }
    for(int state=2;state<=3;++state) { expect(host.session().button(100),"Tutorial intro Continue rejected");for(unsigned i=0;i<2000&&(!host.session().step()||host.session().step()->state!=state);++i) { host.update(); } }
    expect(host.session().button(1002),"Direct Fossil link rejected");
    for(unsigned i=0;i<30&&!host.session().fossil();++i) { host.update(); }
    expect(host.session().fossil()!=nullptr,"Audio route did not create Fossil");
    auto& game=host.session().fossil()->runtime();game.clearScriptedGrid();game.setScriptedReady(true);game.setGates({});
    game.editField().grid.originY=-11;game.editField().grid.lastRow=0;game.placeScriptedEgg({4,0},2);game.placeScriptedEgg({5,0},2);game.shots().reset(QueuedEgg{2,0},QueuedEgg{3,0});
    int pointer=-1;
    for(int x=70;x<430;++x) { const auto p=EggFlight::launch(250,EggFlight::aimAngle(250,x,30),2).predictLanding(game.field().grid,game.field().config.width);if(!p) { continue; }auto grid=game.field().grid;grid.cells[std::size_t(p->column*100+p->row)]=2;
        if(resolveEggMatch(grid,*p,2).matched.size()==3) { pointer=x;break; } }
    expect(pointer>=0,"No tutorial audio match trajectory");game.aim(pointer,30);expect(game.click().flightId.has_value(),"Tutorial audio shot failed");audio.events.clear();
    for(unsigned i=0;i<200&&game.impacts().empty();++i) { game.update(); }
    expect(audio.events==std::vector<std::string>{"egglands","breakegg","explosion"},"Tutorial Fossil field sounds missing or reordered");
    actor->show(1);for(unsigned i=0;i<10;++i) { host.update(); }expect(actor->request(7),"Highest tutorial announcement rejected");game.shots().load({3,6});
    for(unsigned i=0;i<220&&!game.activeBombFlash();++i) { host.update(); }
    expect(game.activeBombFlash()&&std::count(audio.events.begin(),audio.events.end(),"thunderbolt")==1,"Tutorial Sidebar failed Fossil reward");
    const auto remaining=game.bombFlash()->state().remaining;host.setModalPaused(true);for(unsigned i=0;i<10;++i) { host.update(); }expect(game.bombFlash()->state().remaining==remaining,"Options advanced tutorial flash");
    host.setModalPaused(false);host.update();expect(game.bombFlash()->state().remaining==remaining-1,"Options resume failed");expect(audio.musicCount==0,"Tutorial replaced application music");
    host.setAudio(nullptr);
}

void tutorialAudioFocus(SDL_Renderer* renderer,const ImageLoader& resources) {
    struct Recording : AudioSink {
        std::array<bool,3> loops{};unsigned sounds=0,musicCount=0;
        void sound(const char*) override { ++sounds; }
        void loop(SoundLoop kind,bool active) override { loops.at(std::size_t(kind))=active; }
        void music(MusicCue) override { ++musicCount; }
        bool silent() const { return std::none_of(loops.begin(),loops.end(),[](bool v) { return v; }); }
    };
    for(int route=0;route<4;++route) {
        Recording first,second;
        TutorialHost host(renderer,7,resources,EggRandom(381,762));host.setAudio(&first);host.handleEvent(SDL_Event{},true);
        for(unsigned i=0;i<2000&&!host.session().step();++i) { host.update(); }
        for(int state=2;state<=3;++state) { expect(host.session().button(100),"Focus route Continue rejected");for(unsigned i=0;i<2000&&(!host.session().step()||host.session().step()->state!=state);++i) { host.update(); } }
        expect(host.session().button(1000+route),"Focus route mode link rejected");
        constexpr int entries[]={51,67,80,100};
        for(unsigned i=0;i<2000&&(!host.session().step()||host.session().step()->state!=entries[route]);++i) { host.update(); }
        expect(host.session().step()&&host.session().step()->state==entries[route],"Focus route failed to enter actual backend");
        if(route==0) { auto& game=host.session().runtime();game.setGates({});game.editKroney().setDuration(4);for(unsigned i=0;i<49;++i) { game.update(); } }
        if(route==2) { auto& game=host.session().fossil()->runtime();game.setGates({});game.editKroney().setDuration(4);for(unsigned i=0;i<49;++i) { game.update(); } }
        const auto desired=first.loops;const auto time=host.session().activeTicks();
        if(route==0||route==2) { expect(desired[std::size_t(SoundLoop::TickTock)],"Clock fixture did not produce an actual retained loop"); }
        host.handleEvent(SDL_Event{},false);for(unsigned i=0;i<10;++i) { host.update(); }
        expect(first.silent()&&host.session().activeTicks()==time,"Unfocused Tutorial leaked loops or advanced its backend");
        host.setModalPaused(true);host.setModalPaused(false);
        expect(first.silent(),"Closing modal while unfocused resumed loops");
        host.handleEvent(SDL_Event{},true);expect(first.loops==desired,"Focus return lost the desired loop state");
        host.setModalPaused(true);host.setAudio(&second);
        expect(first.silent()&&second.silent(),"Replacing sink while modal leaked a loop");
        for(unsigned i=0;i<10;++i) { host.update(); }
        expect(host.session().activeTicks()==time,"Modal replacement advanced the backend");
        const auto sounds=second.sounds;host.setModalPaused(false);
        expect(second.loops==desired&&second.sounds==sounds,"Modal resume lost loops or replayed one-shot sounds");
        host.setAudio(nullptr);expect(second.silent()&&first.musicCount==0&&second.musicCount==0,"Audio teardown leaked loops or changed Tutorial music");
    }
}

int main(int argc,char** argv)
{
    try {
        expect(argc==3,"Expected original data directory and output directory"); SDL_SetMainReady(); expect(SDL_Init(0)==0,SDL_GetError());
        struct Quit { ~Quit() { SDL_Quit(); } } quit;
        std::unique_ptr<SDL_Surface,decltype(&SDL_FreeSurface)> surface(SDL_CreateRGBSurfaceWithFormat(0,640,480,32,SDL_PIXELFORMAT_ARGB8888),SDL_FreeSurface);
        expect(bool(surface),SDL_GetError());
        std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)> renderer(SDL_CreateSoftwareRenderer(surface.get()),SDL_DestroyRenderer);
        expect(bool(renderer),SDL_GetError()); ImageLoader resources(std::filesystem::u8path(argv[1]));
        const auto output=std::filesystem::u8path(argv[2]); std::filesystem::create_directories(output);
        tutorialAudioFocus(renderer.get(),resources);
        fossilAudio(renderer.get(),resources);
        Route route(renderer.get(),resources,output); basics(route); stomped(route); fossil(route); timeTrial(route);
        std::cout<<"Main-menu Tutorial full 0 through 111 route passed with real SDL shots, danger/loss, Whirley, Mama Meter, Museum and return to Intro\n";
        return 0;
    } catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
}
