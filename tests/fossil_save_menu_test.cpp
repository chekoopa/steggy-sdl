#include "title_preview.h"
#include "fossil_snapshot.h"
#include "fossil_session.h"
#include "fossil_host.h"
#include "fossil_view.h"
#include "native_fossil_save.h"
#include "time_trial_snapshot.h"
#include "endless_snapshot.h"
#include "port_save.h"
#include "platform_loop.h"
#include <algorithm>
#include <chrono>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>

namespace {
void expect(bool v,const char* text) { if(!v) { throw std::runtime_error(text); } }
SDL_Event mouse(Uint32 type,int x,int y) { SDL_Event e{};e.type=type;if(type==SDL_MOUSEMOTION) { e.motion.windowID=7;e.motion.x=x;e.motion.y=y; }
    else { e.button.windowID=7;e.button.button=SDL_BUTTON_LEFT;e.button.x=x;e.button.y=y; }return e; }
SDL_Event key(SDL_Keycode k,Uint16 mod=KMOD_NONE) { SDL_Event e{};e.type=SDL_KEYDOWN;e.key.windowID=7;e.key.keysym.sym=k;e.key.keysym.mod=mod;return e; }
SDL_Event focus(bool v) { SDL_Event e{};e.type=SDL_WINDOWEVENT;e.window.windowID=7;e.window.event=v?SDL_WINDOWEVENT_FOCUS_GAINED:SDL_WINDOWEVENT_FOCUS_LOST;return e; }
std::vector<std::uint8_t> bytes(const std::filesystem::path& path) { std::ifstream file(path,std::ios::binary);return std::vector<std::uint8_t>((std::istreambuf_iterator<char>(file)),{}); }
struct Audio : AudioSink { std::vector<MusicCue> cues;void music(MusicCue cue) override { cues.push_back(cue); }std::size_t count(MusicCue cue) const { return std::size_t(std::count(cues.begin(),cues.end(),cue)); } };
struct Preview {
    SDL_Renderer* renderer;const ImageLoader& resources;std::filesystem::path output,quick;PlatformState platform{7,true};Audio audio;TitlePreview app;
    Preview(SDL_Renderer* r,const ImageLoader& data,std::filesystem::path out):renderer(r),resources(data),output(std::move(out)),quick(output/"checkpoint.dsv"),
        app(r,7,data,"properties/default.xml",{}, {}, {},output/"scores",quick) {
        app.setAudio(&audio);for(unsigned i=0;i<20&&!app.ready();++i) { tick(); }expect(app.ready(),"Fossil save fixture failed resource loading");click(320,450);tick(350);
        expect(app.showingMenu()&&app.menuPage()==IntroPage::Main,"Fossil save fixture bypassed actual Main");
    }
    void event(const SDL_Event& e) { platform.handleEvent(e);app.handleEvent(e,platform.focused()); }
    void tick(unsigned n=1) { for(unsigned i=0;i<n;++i) { if(platform.focused()) { app.update(); } } }
    void rawClick(int x,int y) { event(mouse(SDL_MOUSEBUTTONDOWN,x,y));event(mouse(SDL_MOUSEBUTTONUP,x,y)); }
    void click(int x,int y) { rawClick(x,y);tick(); }void click(SDL_Rect r) { click(r.x+r.w/2,r.y+r.h/2); }
    void press(SDL_Keycode k) { event(key(k));tick(); }
    void describe(const char* name) { event(key(SDLK_a,KMOD_CTRL));SDL_Event e{};e.type=SDL_TEXTINPUT;e.text.windowID=7;SDL_strlcpy(e.text.text,name,sizeof(e.text.text));event(e); }
    FossilRuntime& game() { expect(app.fossil()!=nullptr,"Missing live Fossil runtime");return *const_cast<FossilRuntime*>(app.fossil()); }
    void capture(const std::string& name) {
        SDL_RenderSetClipRect(renderer,nullptr);SDL_SetRenderDrawColor(renderer,24,28,32,255);SDL_RenderClear(renderer);app.draw();std::vector<std::uint32_t> pixels(640*480);
        expect(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),640*4)==0,SDL_GetError());auto* image=SDL_CreateRGBSurfaceWithFormatFrom(pixels.data(),640,480,32,640*4,SDL_PIXELFORMAT_ARGB8888);
        expect(image!=nullptr,SDL_GetError());const auto result=SDL_SaveBMP(image,(output/name).u8string().c_str());SDL_FreeSurface(image);expect(result==0,SDL_GetError());
    }
    void start(int rule);void continueResource(const std::string& resource);void leave();
};
std::vector<std::uint8_t> state(const Preview& p) {
    expect(p.app.fossil()!=nullptr,"Missing Fossil for full snapshot comparison");return captureFossil(*p.app.fossil(),std::make_shared<ComboAnnouncements>(p.app.sidebarAnnouncer()),0,p.app.fossilCampaignState()).state;
}
void Preview::start(int rule) {
    expect(app.showingMenu()&&app.menuPage()==IntroPage::Main&&!app.showingFossil(),"Fossil save launch did not begin at Main");click(490,430);
    expect(app.menuPage()==IntroPage::Modes,"Save fixture omitted mode selection");if(app.gameMode()!=GameMode::Fossil) { click(430,295); }click(490,430);
    expect(app.menuPage()==IntroPage::FossilRules,"Fossil save launch omitted rule page");if(app.fossilRule()!=rule) { click(430,rule?280:215); }
    rawClick(490,430);expect(!app.showingFossil(),"Fossil launch occurred inside widget callback");tick();expect(app.showingFossil()&&app.fossilRule()==rule&&app.difficulty()==2,"Save fixture selected wrong ordinary Fossil rule");
    for(unsigned i=0;i<2000&&(!game().ready()||!game().shots().loaded());++i) { tick(); }expect(game().ready()&&game().shots().loaded(),"Fossil entrance did not finish");
}
void Preview::continueResource(const std::string& resource) {
    expect(app.showingMenu()&&app.menuPage()==IntroPage::Main&&!app.showingFossil(),"Continue did not begin at Main");click(400,270);click(480,430);expect(app.menuPage()==IntroPage::SavedGames,"Actual Continue omitted catalog");
    const auto& entries=app.saves().entries;std::size_t index=0;while(index<entries.size()&&entries[index].resource!=resource) { ++index; }expect(index<entries.size(),"Requested Fossil/foreign save missing from actual catalog");
    const int page=app.selectedSave()<0?0:app.selectedSave()/9;for(int p=page;p<int(index/9);++p) { click(535,405); }for(int p=page;p>int(index/9);--p) { click(365,405); }
    if(app.selectedSave()!=int(index)) { click(370+int(index%3)*90,165+int(index%9/3)*90); }rawClick(480,430);
    expect(!app.showingFossil()&&!app.showingTimeTrial()&&!app.showingEndless(),"Continue restored a backend inside widget callback");tick();
}
void Preview::leave() {
    click(60,170);if(app.newGameConfirmation()) { click(app.newGameConfirmation()->yesBounds()); }
    expect(!app.showingFossil()&&!app.showingTimeTrial()&&!app.showingEndless()&&app.menuPage()==IntroPage::Main,"New Game failed to return active save fixture to Main");
}
int prepare(Preview& p,bool fragment=false,bool baby=false,unsigned bonus=0) {
    auto& game=p.game();game.clearScriptedGrid();auto& grid=game.editField().grid;grid.originY=-20;grid.lastRow=fragment?2.f:0.f;grid.serializedTail[23]=0;
    game.placeScriptedEgg({0,0},3);game.placeScriptedEgg({4,0},1);game.placeScriptedEgg({5,0},1);if(fragment) { grid.cells[301]=50;grid.cells[302]=51; }if(baby) { game.setScriptedHatch({4,0},100000000); }
    game.setScriptedReady(true);game.setGates({});game.editKroney().setDuration(100000);game.editMotion().setImpulse(0);game.shots().load({1,bonus});
    for(int x=100;x<=400;++x) { const auto hit=EggFlight::launch(250,EggFlight::aimAngle(250,x,30),1).predictLanding(grid,game.field().config.width);if(!hit) { continue; }auto copy=grid;
        copy.cells[std::size_t(hit->column*100+hit->row)]=1;copy.lastRow=std::max(copy.lastRow,float(hit->row));const auto r=resolveEggMatch(copy,*hit,1);if(r.matched.size()==3&&r.detached.size()==unsigned(fragment?2:0)) { return x; } }
    throw std::runtime_error("No actual Fossil save fixture trajectory");
}
void fire(Preview& p,bool fragment=false,bool baby=false,unsigned bonus=0,bool finish=true) {
    const int x=prepare(p,fragment,baby,bonus);p.event(mouse(SDL_MOUSEMOTION,x+150,30));p.rawClick(x+150,30);expect(!p.game().shots().flights().empty(),"Save fixture did not launch actual SDL egg");
    if(finish) { for(unsigned i=0;i<200;++i) { p.tick();if(!p.game().impacts().empty()) { break; } }expect(p.game().impacts().size()==1&&p.game().impacts().front().resolution.matched.size()==3,"Save fixture failed actual match"); }
}
struct Reference {
    std::shared_ptr<ComboAnnouncements> actor;std::unique_ptr<FossilHost> host;
    explicit Reference(Preview& p):actor(std::make_shared<ComboAnnouncements>(p.app.sidebarAnnouncer())) {
        RestoredFossil copy{std::make_unique<FossilRuntime>(p.game()),actor,0,p.app.fossilCampaignState()};
        host=std::make_unique<FossilHost>(p.renderer,1007,p.resources,std::move(copy));host->handleEvent(SDL_Event{},true);
    }
    std::vector<std::uint8_t> state() const { return captureFossil(host->game(),actor,0,host->campaignState()).state; }
};
void continuation(Preview& p,Reference& expected,unsigned ticks) {
    expect(state(p)==expected.state(),"Restored UI state already differs from original live Runtime/Sidebar/campaign copy");
    for(unsigned i=0;i<ticks;++i) { expected.host->update();p.tick();expect(state(p)==expected.state(),"Fossil Save/Continue changed subsequent RNG, shots, scoring, Museum or campaign progression"); }
}
void footer(Preview& p) {
    Reference expected(p);std::vector<std::uint32_t> actual(640*480),wanted(640*480);
    const auto clear=[&] { SDL_RenderSetClipRect(p.renderer,nullptr);SDL_SetRenderDrawColor(p.renderer,24,28,32,255);SDL_RenderClear(p.renderer); };
    clear();p.app.draw();expect(SDL_RenderReadPixels(p.renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,actual.data(),640*4)==0,SDL_GetError());
    clear();expected.host->draw();expect(SDL_RenderReadPixels(p.renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,wanted.data(),640*4)==0,SDL_GetError());
    for(int y=452;y<480;++y) { for(int x=150;x<640;++x) {
        if(x>=440&&x<525&&y<472) { continue; } // Current Title cursor is beside Play.
        expect(actual[std::size_t(y*640+x)]==wanted[std::size_t(y*640+x)],"Successful Fossil Continue added a non-native bottom notice");
    } }
}
void quickRoundtrip(Preview& p,const std::vector<std::uint8_t>& before) {
    p.event(key(SDLK_F5));expect(!p.app.saveNotice()&&p.app.paused(),"F5 wrote inside event dispatch or failed to freeze Fossil");p.tick();
    expect(p.app.saveNotice()&&std::filesystem::exists(p.quick),"Fossil quicksave omitted native success dialog/file");auto saved=restoreFossil(readFossil(p.quick));
    expect(captureFossil(*saved.game,saved.sidebarActor,0,saved.campaign).state==before,"Fossil quicksave did not capture exact frozen state");
    p.tick(10);expect(state(p)==before,"Game Saved confirmation advanced Fossil/Sidebar/Museum");p.press(SDLK_RETURN);
    expect(!p.app.showingFossil()&&!p.app.saveNotice()&&p.app.menuPage()==IntroPage::Main,"Game Saved acknowledgement did not return Main");
    p.continueResource("F5");expect(p.app.showingFossil()&&state(p)==before,"Actual F5 Continue lost exact Fossil/Sidebar/Museum/campaign state");
}
void portScenario(SDL_Renderer* renderer,const ImageLoader& resources,const std::filesystem::path& output,int rule) {
    std::filesystem::create_directories(output);const auto quick=output/"checkpoint.dsv";auto actor=std::make_shared<ComboAnnouncements>();
    TimeTrialRuntime timed(2,819);EndlessRuntime endless(2,919);const auto timedPath=SaveGameCatalog::slotPath(quick,0),endlessPath=SaveGameCatalog::slotPath(quick,1);
    saveTimeTrial(timedPath,captureTimeTrial(timed,actor,91));saveEndless(endlessPath,captureEndless(endless,actor,92));const auto timedBytes=bytes(timedPath),endlessBytes=bytes(endlessPath);
    Preview p(renderer,resources,output);p.start(rule);fire(p,false,true);expect(p.game().score()==280&&p.game().babiesHatched()==1,"Live save fixture did not earn actual baby/match score");fire(p,false,false,8,false);p.tick(12);
    expect(!p.game().shots().flights().empty()&&p.game().score()==280,"Fossil live checkpoint did not retain an actual in-flight egg and earned score");p.capture("fossil-live-before-save.bmp");const auto before=state(p);Reference reference(p);
    p.event(key(SDLK_F6));expect(!p.app.saveDialog()&&p.app.paused(),"F6 opened slots inline or failed modal freeze");p.tick();expect(p.app.saveDialog()!=nullptr,"F6 did not open Fossil slots");p.tick(20);expect(state(p)==before,"Fossil save picker advanced live game/Sidebar");
    p.press(SDLK_RETURN);expect(p.app.saveDialog()&&!p.app.saveDescription(),"Fossil Save accepted no selected slot");p.click(p.app.saveDialog()->slotBounds(7));p.press(SDLK_RETURN);expect(p.app.saveDescription()!=nullptr,"Empty Fossil slot omitted description");
    p.describe("cancelled");p.press(SDLK_ESCAPE);expect(p.app.saveDialog()&&!p.app.saveDescription(),"Description cancellation lost Fossil slots");p.press(SDLK_ESCAPE);expect(!p.app.saveDialog()&&!p.app.paused()&&state(p)==before,"Cancelled Fossil Save changed state or left modal pause");
    p.rawClick(44,297);p.tick();expect(p.app.saveDialog()!=nullptr,"Fossil disk did not open actual slots");p.capture("fossil-save-slots.bmp");p.click(p.app.saveDialog()->slotBounds(7));p.press(SDLK_RETURN);p.describe(rule?"Panic save":"Strategic save");
    p.event(key(SDLK_RETURN));expect(!p.app.saveNotice(),"Fossil description wrote inside event dispatch");p.tick();const auto path=SaveGameCatalog::slotPath(p.quick,7);auto saved=readFossil(path);
    expect(p.app.saveNotice()&&p.app.showingFossil()&&p.app.paused()&&saved.mode==rule&&saved.description==(rule?"Panic save":"Strategic save")&&saved.thumbnail&&saved.thumbnail->pixels.size()==3600&&readPortSaveMode(path)==PortSaveMode::Fossil,
        "Fossil slot lost mode/description/thumbnail or native success confirmation");auto restored=restoreFossil(saved);expect(captureFossil(*restored.game,restored.sidebarActor,0,restored.campaign).state==before,"Frozen Fossil slot changed live Runtime/Sidebar/campaign");
    p.capture("fossil-save-success.bmp");p.tick(20);expect(state(p)==before,"Game Saved modal advanced Fossil");const auto okay=p.app.saveNotice()->yesBounds();p.event(mouse(SDL_MOUSEBUTTONDOWN,okay.x+5,okay.y+5));p.event(focus(false));p.tick(10);p.event(focus(true));p.event(mouse(SDL_MOUSEBUTTONUP,okay.x+5,okay.y+5));p.tick();expect(p.app.saveNotice()!=nullptr,"Focus recovery acknowledged a cancelled Game Saved capture");
    p.press(SDLK_RETURN);expect(!p.app.showingFossil()&&p.app.menuPage()==IntroPage::Main,"Game Saved OK did not return Main");p.continueResource("Slot 8");expect(p.app.showingFossil()&&state(p)==before&&p.app.fossilRule()==rule,"Port slot Continue lost exact Fossil state or selected rule");footer(p);
    expect(state(p)==before,"Continue painting changed frozen live checkpoint");p.press(SDLK_F6);p.click(p.app.saveDialog()->slotBounds(7));p.press(SDLK_RETURN);expect(p.app.saveOverwrite()&&!p.app.saveDescription(),"Occupied Fossil slot skipped overwrite confirmation");
    p.press(SDLK_ESCAPE);expect(p.app.saveDialog()&&!p.app.saveOverwrite(),"Overwrite No discarded slots");p.press(SDLK_RETURN);p.click(p.app.saveOverwrite()->yesBounds());expect(p.app.saveDescription()!=nullptr,"Overwrite Yes omitted description");p.describe("Fossil replacement");
    auto temporary=path;temporary+=".tmp";std::filesystem::create_directory(temporary);{ std::ofstream block(temporary/"block");block<<'x'; }const auto previous=bytes(path);p.press(SDLK_RETURN);
    expect(p.app.saveDescription()&&p.app.paused()&&bytes(path)==previous,"Failed Fossil overwrite replaced old slot or lost retry modal");std::filesystem::remove(temporary/"block");std::filesystem::remove(temporary);p.press(SDLK_RETURN);
    expect(p.app.saveNotice()&&readFossil(path).description=="Fossil replacement","Fossil overwrite retry failed");p.press(SDLK_RETURN);p.continueResource("Slot 8");expect(state(p)==before,"Overwritten Fossil Continue changed frozen state");
    quickRoundtrip(p,before);continuation(p,reference,80);expect(p.game().score()>280&&p.game().babiesHatched()==1,"Restored actual flight did not naturally continue scoring");p.leave();
    p.continueResource("Slot 1");expect(p.app.showingTimeTrial()&&!p.app.showingFossil()&&p.app.gameMode()==GameMode::TimeTrial,"Mixed Time Trial slot was imported as Fossil");p.leave();
    p.continueResource("Slot 2");expect(p.app.showingEndless()&&!p.app.showingFossil()&&p.app.gameMode()==GameMode::Endless,"Mixed Endless slot was imported as Fossil");p.leave();
    expect(bytes(timedPath)==timedBytes&&bytes(endlessPath)==endlessBytes,"Fossil saving changed another mode's slot file");
    if(rule==1) { Preview fresh(renderer,resources,output);fresh.continueResource("Slot 8");expect(fresh.app.showingFossil()&&fresh.game().field().config.mode==FossilMode::Panic&&fresh.app.fossilRule()==1&&state(fresh)==before,"Independent Continue lost saved Panic rule or exact state"); }
}
void museumAndCollection(SDL_Renderer* renderer,const ImageLoader& resources,const std::filesystem::path& output) {
    std::filesystem::create_directories(output);Preview p(renderer,resources,output);p.start(0);p.event(key(SDLK_m));expect(p.app.fossilSession()->museum()!=nullptr,"Save fixture omitted manual Museum");
    p.event(mouse(SDL_MOUSEBUTTONDOWN,610,440));p.tick(3);p.event(mouse(SDL_MOUSEBUTTONUP,610,440));expect(p.app.fossilSession()->museum()->page()==12,"Actual Museum did not reach saved page12");p.capture("fossil-manual-museum-before-save.bmp");
    { const auto before=state(p);Reference expected(p);quickRoundtrip(p,before);expect(p.app.fossilSession()->museum()&&!p.app.fossilSession()->museum()->revealing()&&p.app.fossilSession()->museum()->page()==12,"Port Continue discarded actual manual Museum/page");continuation(p,expected,10); }
    p.event(key(SDLK_SPACE));expect(p.game().paused(),"Manual Museum save fixture did not pause game");
    { const auto before=state(p);Reference expected(p);quickRoundtrip(p,before);expect(p.game().paused()&&p.app.paused()&&p.app.fossilSession()->museum(),"Port Continue lost manual pause or open Museum");continuation(p,expected,10); }
    p.event(key(SDLK_SPACE));expect(!p.game().paused(),"Restored manual pause did not resume");
    p.event(key(SDLK_m));p.tick();expect(!p.app.fossilSession()->museum(),"Restored manual Museum did not close normally");p.leave();p.start(0);fire(p,true);
    for(unsigned i=0;i<800&&p.game().collectionTicks()<199;++i) { p.tick(); }expect(p.game().fragmentCollected()&&p.game().collectionTicks()==199&&p.game().score()==60&&!p.game().collectionBonusAwarded(),"Actual fragment did not reach pre-award hold199");p.capture("fossil-collection-before-save.bmp");
    { const auto before=state(p);Reference expected(p);quickRoundtrip(p,before);continuation(p,expected,1);expect(p.game().collectionTicks()==200&&p.game().collectionBonusAwarded()&&p.game().rawFossilPoints()==100&&p.game().score()==1060&&p.game().scorePopups().back().remaining==200,
        "Restored hold199 did not naturally award once at200 with native late popup"); }
    for(unsigned i=0;i<500&&!p.app.fossilSession()->museum();++i) { p.tick(); }expect(p.app.fossilSession()->museum()&&p.app.fossilSession()->museum()->revealing(),"Resumed collected round did not open automatic Museum");p.tick(120);p.capture("fossil-automatic-museum-before-save.bmp");
    { const auto before=state(p);Reference expected(p);quickRoundtrip(p,before);expect(p.app.fossilSession()->museum()&&p.app.fossilSession()->museum()->revealing(),"Port Continue discarded actual automatic Museum");continuation(p,expected,10); }
    p.click(109,402);p.tick(4);expect(!p.app.fossilSession()->museum()&&p.game().transitioning()&&p.game().displayRound().part==2&&p.app.fossilCampaignState().pendingMaskCommit.has_value(),"Actual Museum close did not schedule pending native round/cumulative mask");
    { const auto before=state(p);Reference expected(p);const auto generation=p.game().roundGeneration();quickRoundtrip(p,before);expect(p.game().transitioning()&&p.game().roundGeneration()==generation,"Port Continue prematurely committed deferred round");
        for(unsigned i=0;i<2000&&p.game().roundGeneration()==generation;++i) { continuation(p,expected,1); }
        expect(p.game().roundGeneration()==generation+1&&p.game().field().config.part==2&&p.game().score()==1060&&p.app.fossilSession()->collectionState().collectedMasks[1]==1&&!p.app.fossilCampaignState().pendingMaskCommit,
            "Restored transition lost actual footprint, deferred mask commit or cumulative score"); }
    const auto quickBytes=bytes(p.quick);p.game().clearScriptedGrid();p.game().editField().grid.originY=412;p.game().editField().grid.lastRow=0;p.game().placeScriptedEgg({0,0},3);p.game().setScriptedReady(true);
    for(unsigned i=0;i<400&&!p.game().lost();++i) { p.tick(); }expect(p.game().phase()==FossilRuntime::Phase::Crushing,"Native save-rejection fixture did not reach actual Crushing304");
    p.press(SDLK_F5);p.press(SDLK_F6);p.click(44,297);expect(!p.app.saveDialog()&&!p.app.saveDescription()&&!p.app.saveNotice()&&bytes(p.quick)==quickBytes,"Fossil lost304 accepted saving or changed existing file");
    for(unsigned i=0;i<10&&p.game().phase()!=FossilRuntime::Phase::GameOver;++i) { p.tick(); }expect(p.game().phase()==FossilRuntime::Phase::GameOver,"Natural saved-state loss did not finish");p.press(SDLK_F5);p.press(SDLK_F6);p.click(44,297);
    expect(!p.app.saveDialog()&&!p.app.saveDescription()&&!p.app.saveNotice()&&bytes(p.quick)==quickBytes,"Fossil completed305 accepted saving or changed existing file");
}
void nativeScenario(SDL_Renderer* renderer,const ImageLoader& resources,const std::filesystem::path& output) {
    std::filesystem::create_directories(output);Preview p(renderer,resources,output);
    for(const auto& resource:{"slot1.sav","slot3.sav"}) {
        const auto native=NativeFossilSave::parse(resources.readBinary(resource,32*1024*1024));p.continueResource(resource);
        expect(p.app.showingFossil()&&!p.app.showingBoard()&&!p.app.showingTimeTrial()&&!p.app.showingEndless()&&p.app.difficulty()==2&&p.app.gameMode()==GameMode::Fossil&&p.game().field().config.mode==FossilMode::Strategic,
            "Original Strategic Fossil Continue selected a different backend/rule");
        expect(p.game().field().grid.cells==native.common.grid.cells&&p.game().score()==native.common.game.integer(568)&&p.game().gameTime()==std::uint64_t(native.common.game.integer(460))&&
            p.game().babiesHatched()==std::uint64_t(native.common.game.integer(468))&&p.game().field().config.fossil==native.common.game.integer(592)&&p.game().field().config.part==native.common.game.integer(596)&&
            p.game().fragmentOrdinal()==unsigned(native.common.game.integer(700))&&p.game().aimPoint()==std::make_pair(native.common.sling.integer(2636),native.common.sling.integer(2640)),"Original Fossil Continue lost grid, score/time/statistics, cursor or actual saved aim");
        expect(native.museum&&p.app.fossilSession()->museum()&&p.app.fossilSession()->museum()->revealing(),"Original native automatic Museum was discarded");const auto* museum=p.app.fossilSession()->museum();
        expect(museum->page()==native.museum->fields.integer(12)&&museum->revealAlpha()==native.museum->fields.integer(32)&&museum->outlineAlpha()==native.museum->fields.integer(36)&&
            museum->revealWait()==native.museum->fields.integer(40)&&museum->entranceY()==native.museum->fields.integer(44)&&museum->closeEnabled()==!native.museum->closeButton.flag(29)&&museum->closeLabel()==native.museum->closeButton.strings.at(92),"Original Museum lost exact reveal, entrance, scroll or enabled native continuation label");
        const auto current=p.game().field().config.part;expect(p.app.fossilSession()->collectionState().collectedMasks[1]==((1u<<unsigned(current-1))-1u)&&p.game().fragmentCollected()&&p.game().collectionTicks()==400,"Original incoming fragment was already committed into source collection masks");
        expect(!p.audio.cues.empty()&&p.audio.cues.back()==MusicCue::FossilMuseumLoad,"Restored native Museum did not use its dedicated load music route");
        p.capture(std::string("fossil-native-")+resource+".bmp");const auto before=state(p);Reference expected(p);quickRoundtrip(p,before);expect(p.app.fossilSession()->museum()!=nullptr,"Native-to-port Continue dropped Museum ownership");continuation(p,expected,10);
        const auto unchanged=state(p);const auto* old=p.app.fossil();const auto* oldMuseum=p.app.fossilSession()->museum();const auto cues=p.audio.cues.size();bool failed=false;
        try { p.app.loadNativeSave("missing-fossil-save.sav"); }catch(const std::exception&) { failed=true; }
        expect(failed&&p.app.fossil()==old&&p.app.fossilSession()->museum()==oldMuseum&&state(p)==unchanged&&p.audio.cues.size()==cues,"Failed native Fossil adoption changed live state, Museum or audio");p.leave();
    }
    p.continueResource("slot0.sav");expect(p.app.showingTimeTrial()&&!p.app.showingFossil()&&p.app.gameMode()==GameMode::TimeTrial,"Non-Fossil native Continue was routed through Fossil importer");p.leave();
}
}
int main(int argc,char** argv) {
    try { expect(argc==3,"Expected data directory and output directory");SDL_setenv("SDL_AUDIODRIVER","dummy",1);SDL_SetMainReady();expect(SDL_Init(0)==0,SDL_GetError());struct Quit { ~Quit() { SDL_Quit(); } } quit;
        std::unique_ptr<SDL_Surface,decltype(&SDL_FreeSurface)> surface(SDL_CreateRGBSurfaceWithFormat(0,640,480,32,SDL_PIXELFORMAT_ARGB8888),SDL_FreeSurface);expect(bool(surface),SDL_GetError());
        std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)> renderer(SDL_CreateSoftwareRenderer(surface.get()),SDL_DestroyRenderer);expect(bool(renderer),SDL_GetError());const ImageLoader resources(std::filesystem::u8path(argv[1]));
        const auto output=std::filesystem::u8path(argv[2])/std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());std::filesystem::create_directories(output);
        std::vector<std::pair<std::string,std::vector<std::uint8_t>>> originals;for(const auto& name:resources.namesWithExtension(".sav")) { originals.emplace_back(name,resources.readBinary(name,32*1024*1024)); }
        portScenario(renderer.get(),resources,output/"strategic",0);portScenario(renderer.get(),resources,output/"panic",1);museumAndCollection(renderer.get(),resources,output/"campaign");nativeScenario(renderer.get(),resources,output/"native");
        for(const auto& original:originals) { expect(resources.readBinary(original.first,32*1024*1024)==original.second,"Fossil Save/Continue changed a provided original SAV"); }
        std::ofstream out(output/"coverage.txt");out<<"Actual SDL Strategic/Panic live port save, mixed slots, descriptions/cancel/focus/overwrite retry, GAME_SAVED/Main, deterministic continuation, manual/automatic Museum, collection/transition, lost/completed guards and both supplied Strategic originals passed\n";
        std::cout<<"Fossil SDL live port saves in both rules, supplied Strategic SAVs, exact Museum/collection/transition continuation, mixed slots and atomic retry passed\n";return 0;
    } catch(const std::exception& e) { std::cerr<<e.what()<<'\n';return 1; }
}
