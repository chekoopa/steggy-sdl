#include "title_preview.h"
#include "endless_runtime.h"
#include "endless_snapshot.h"
#include "native_endless_save.h"
#include "time_trial_snapshot.h"
#include "native_endless_fixture.h"
#include "audio_sink.h"
#include "platform_loop.h"
#include <chrono>
#include <algorithm>
#include <cctype>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
namespace {
void expect(bool v,const char* s) { if(!v) { throw std::runtime_error(s); } }
SDL_Event mouse(Uint32 t,int x,int y) { SDL_Event e{};e.type=t;if(t==SDL_MOUSEMOTION) { e.motion.windowID=7;e.motion.x=x;e.motion.y=y; }else { e.button.windowID=7;e.button.button=SDL_BUTTON_LEFT;e.button.x=x;e.button.y=y; }return e; }
SDL_Event key(SDL_Keycode k,Uint16 mod=KMOD_NONE) { SDL_Event e{};e.type=SDL_KEYDOWN;e.key.windowID=7;e.key.keysym.sym=k;e.key.keysym.mod=mod;return e; }
SDL_Event focus(bool v) { SDL_Event e{};e.type=SDL_WINDOWEVENT;e.window.windowID=7;e.window.event=v?SDL_WINDOWEVENT_FOCUS_GAINED:SDL_WINDOWEVENT_FOCUS_LOST;return e; }
struct RecordedAudio : AudioSink {
    std::vector<std::pair<SoundLoop,bool>> loops;std::vector<MusicCue> cues;std::vector<std::string> sounds;
    void sound(const char* name) override { sounds.emplace_back(name); }
    void loop(SoundLoop kind,bool active) override { loops.emplace_back(kind,active); }
    void music(MusicCue cue) override { cues.push_back(cue); }
    bool active(SoundLoop kind) const { for(auto i=loops.rbegin();i!=loops.rend();++i) { if(i->first==kind) { return i->second; } }return false; }
    std::size_t count(const char* name) const { return std::size_t(std::count(sounds.begin(),sounds.end(),name)); }
};
class Preview {
    SDL_Renderer* renderer_;std::filesystem::path output_;PlatformState platform_{7,true};
public:
    std::filesystem::path quick;RecordedAudio audio;TitlePreview app;
    Preview(SDL_Renderer* r,const ImageLoader& resources,const std::filesystem::path& out)
        : renderer_(r),output_(out),quick(out/"checkpoint.dsv"),app(r,7,resources,"properties/default.xml",{}, {}, {},out/"scores",quick) {
        app.setAudio(&audio);
        for(unsigned i=0;i<20&&!app.ready();++i) { tick(); }expect(app.ready(),"Save fixture failed resource loading");
        click(320,450);tick(350);expect(app.showingMenu()&&app.menuPage()==IntroPage::Main,"Save fixture bypassed actual Main");
    }
    void event(const SDL_Event& e) { platform_.handleEvent(e);app.handleEvent(e,platform_.focused()); }
    void tick(unsigned n=1) { for(unsigned i=0;i<n;++i) { if(platform_.focused()) { app.update(); } } }
    void rawClick(int x,int y) { event(mouse(SDL_MOUSEBUTTONDOWN,x,y));event(mouse(SDL_MOUSEBUTTONUP,x,y)); }
    void click(int x,int y) { rawClick(x,y);tick(); }void click(SDL_Rect r) { click(r.x+r.w/2,r.y+r.h/2); }
    void press(SDL_Keycode k) { event(key(k));tick(); }
    void describe(const char* name) { event(key(SDLK_a,KMOD_CTRL));SDL_Event e{};e.type=SDL_TEXTINPUT;e.text.windowID=7;SDL_strlcpy(e.text.text,name,sizeof(e.text.text));event(e); }
    void capture(const char* name) {
        SDL_RenderSetClipRect(renderer_,nullptr);SDL_SetRenderDrawColor(renderer_,24,28,32,255);SDL_RenderClear(renderer_);app.draw();
        std::vector<std::uint32_t> pixels(640*480);expect(SDL_RenderReadPixels(renderer_,nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),640*4)==0,SDL_GetError());
        auto* s=SDL_CreateRGBSurfaceWithFormatFrom(pixels.data(),640,480,32,640*4,SDL_PIXELFORMAT_ARGB8888);expect(s!=nullptr,SDL_GetError());
        const auto result=SDL_SaveBMP(s,(output_/name).u8string().c_str());SDL_FreeSurface(s);expect(result==0,SDL_GetError());
    }
    void continueResource(const std::string& resource);
};
void Preview::continueResource(const std::string& resource) {
    expect(app.showingMenu()&&!app.showingEndless()&&app.menuPage()==IntroPage::Main,"Continue fixture did not begin at Main");
    click(400,270);click(480,430);expect(app.menuPage()==IntroPage::SavedGames,"Actual Continue did not open saved games");
    const auto& entries=app.saves().entries;std::size_t index=0;
    while(index<entries.size()&&entries[index].resource!=resource) { ++index; }expect(index<entries.size(),"Requested native/port save missing from actual catalog");
    // Picker refresh initially shows the page containing preferredSelection().
    const int page=app.selectedSave()<0?0:app.selectedSave()/9;
    for(int p=page;p<int(index/9);++p) { click(535,405); }for(int p=page;p>int(index/9);--p) { click(365,405); }
    if(app.selectedSave()!=int(index)) { click(370+int(index%3)*90,165+int(index%9/3)*90); }
    rawClick(480,430);expect(!app.showingEndless(),"Continue restored runtime inside widget callback");tick();
}
std::vector<std::uint8_t> state(const Preview& p) {
    expect(p.app.endless()!=nullptr,"Missing Endless for state comparison");
    return captureEndless(*p.app.endless(),std::make_shared<ComboAnnouncements>(p.app.sidebarAnnouncer()),0).state;
}
std::vector<std::uint8_t> bytes(const std::filesystem::path& path) {
    std::ifstream f(path,std::ios::binary);return std::vector<std::uint8_t>((std::istreambuf_iterator<char>(f)),{});
}
void scenario(SDL_Renderer* renderer,const ImageLoader& resources,const std::filesystem::path& output) {
    std::vector<std::pair<std::string,std::vector<std::uint8_t>>> originals;
    for(const auto& name:resources.namesWithExtension(".sav")) { originals.emplace_back(name,resources.readBinary(name,32*1024*1024)); }
    // Keep an actual Stomped port slot beside the Endless destination.
    auto stomped=importNativeStomped(renderer,7,resources,NativeStompedSave::parse(resources.readBinary("slot4.sav",32*1024*1024)));
    const auto stompedPath=SaveGameCatalog::slotPath(output/"checkpoint.dsv",0);
    saveStomped(stompedPath,captureStomped(*stomped.board,resources,stomped.resource,stomped.difficulty));const auto stompedBytes=bytes(stompedPath);
    TimeTrialRuntime timed(2,819);auto timedActor=std::make_shared<ComboAnnouncements>();
    const auto timedPath=SaveGameCatalog::slotPath(output/"checkpoint.dsv",1);saveTimeTrial(timedPath,captureTimeTrial(timed,timedActor,91));const auto timedBytes=bytes(timedPath);
    Preview p(renderer,resources,output);
    p.click(490,430);expect(p.app.menuPage()==IntroPage::Modes,"New Game omitted modes");
    if(p.app.gameMode()!=GameMode::Endless) { p.click(430,160); }p.click(490,430);expect(p.app.menuPage()==IntroPage::Difficulty,"Endless omitted difficulty");
    if(p.app.difficulty()!=2) { p.click(430,265); }p.rawClick(490,430);expect(!p.app.showingEndless(),"Difficulty callback constructed game inline");p.tick(120);
    expect(p.app.showingEndless() && p.app.gameMode()==GameMode::Endless && p.app.difficulty()==2,"Actual Main did not launch Endless");
    p.rawClick(450,50);p.tick(60);for(unsigned i=0;i<100 && !p.app.endless()->shots().loaded();++i) { p.tick(); }
    auto& active=const_cast<EndlessRuntime&>(*p.app.endless());p.event(mouse(SDL_MOUSEMOTION,465,120));
    expect(active.started() && active.beginThunderbolt(),"Real started Endless did not enter native Thunderbolt");p.tick(22);
    expect(active.activeBombFlash() && active.bombFlash()->state().remaining==153 && active.shots().loaded()->type()!=0,"Save fixture did not retain an ordinary phase of active Thunderbolt");
    const auto thunderbolts=p.audio.count("thunderbolt");expect(thunderbolts==1,"Active port fixture did not emit exactly one original controller cue");
    p.capture("endless-before-save.bmp");
    const auto loaded=state(p);p.event(key(SDLK_F6));expect(!p.app.saveDialog()&&p.app.paused(),"F6 opened slots inline or failed modal pause");p.tick();
    expect(p.app.saveDialog()!=nullptr,"F6 did not open Endless slots");p.tick(20);expect(state(p)==loaded,"Save picker advanced Endless or Sidebar");
    p.press(SDLK_RETURN);expect(p.app.saveDialog()&&!p.app.saveDescription(),"Save accepted no slot selection");
    p.click(p.app.saveDialog()->slotBounds(7));p.press(SDLK_RETURN);expect(p.app.saveDescription()!=nullptr,"Empty slot did not request description");
    p.describe("cancelled");p.press(SDLK_ESCAPE);expect(p.app.saveDialog()&&!p.app.saveDescription(),"Description cancellation lost slot picker");
    p.press(SDLK_ESCAPE);expect(!p.app.saveDialog()&&!p.app.paused()&&state(p)==loaded,"Save cancellation changed saved state or left modal pause");
    p.rawClick(44,297);p.tick();expect(p.app.saveDialog()!=nullptr,"Endless Sidebar disk did not open slots");p.capture("endless-save-slots.bmp");
    p.click(p.app.saveDialog()->slotBounds(7));p.press(SDLK_RETURN);p.describe("End checkpoint");p.capture("endless-save-description.bmp");
    p.event(key(SDLK_RETURN));expect(!p.app.saveNotice(),"Description wrote save inside event dispatch");p.tick();
    const auto path=SaveGameCatalog::slotPath(p.quick,7);auto saved=readEndless(path);
    expect(p.app.saveNotice()&&p.app.showingEndless()&&p.app.paused()&&saved.description=="End checkpoint"&&saved.thumbnail&&saved.thumbnail->pixels.size()==3600,"Endless save lost state/description/thumbnail or success modal");
    auto restored=restoreEndless(saved);expect(captureEndless(*restored.game,restored.sidebarActor,0).state==loaded,"Endless slot snapshot changed frozen active-flash state");
    p.capture("endless-save-success.bmp");p.tick(30);expect(state(p)==loaded,"Game Saved modal advanced Endless");
    const auto okay=p.app.saveNotice()->yesBounds();p.event(mouse(SDL_MOUSEBUTTONDOWN,okay.x+5,okay.y+5));p.event(focus(false));p.tick(20);p.event(focus(true));
    p.event(mouse(SDL_MOUSEBUTTONUP,okay.x+5,okay.y+5));p.tick();expect(p.app.saveNotice()!=nullptr,"Focus recovery acknowledged a cancelled save confirmation");
    p.press(SDLK_RETURN);expect(!p.app.showingEndless()&&!p.app.saveNotice()&&p.app.menuPage()==IntroPage::Main,"Game Saved OK did not return to Main");
    p.continueResource("Slot 8");expect(p.app.showingEndless()&&state(p)==loaded,"Actual port-slot Continue did not restore identical Endless/Sidebar");
    expect(p.audio.count("thunderbolt")==thunderbolts,"Port active-flash Continue replayed the native-constructor cue");
    p.press(SDLK_F6);p.click(p.app.saveDialog()->slotBounds(7));p.press(SDLK_RETURN);
    expect(p.app.saveOverwrite()&&!p.app.saveDescription(),"Occupied Endless slot skipped overwrite confirmation");
    p.press(SDLK_ESCAPE);expect(p.app.saveDialog()&&!p.app.saveOverwrite(),"Overwrite No discarded slots");p.press(SDLK_RETURN);
    p.click(p.app.saveOverwrite()->yesBounds());expect(p.app.saveDescription()!=nullptr,"Overwrite Yes omitted description");p.describe("End replacement");
    auto temporary=path;temporary+=".tmp";std::filesystem::create_directory(temporary);{ std::ofstream block(temporary/"block");block<<'x'; }
    const auto previous=bytes(path);p.press(SDLK_RETURN);
    expect(p.app.saveDescription()&&p.app.paused()&&bytes(path)==previous,"Failed Endless overwrite lost original file or retry modal");
    p.capture("endless-save-retry.bmp");std::filesystem::remove(temporary/"block");std::filesystem::remove(temporary);p.press(SDLK_RETURN);
    expect(p.app.saveNotice()&&readEndless(path).description=="End replacement","Endless overwrite retry failed");p.press(SDLK_RETURN);
    p.continueResource("Slot 8");expect(p.app.showingEndless()&&state(p)==loaded,"Overwritten Endless Continue changed frozen state");
    p.event(key(SDLK_F5));expect(!p.app.saveNotice(),"F5 wrote inside event dispatch");p.tick();
    expect(p.app.saveNotice()&&std::filesystem::exists(p.quick),"Endless F5 did not write independent quick save");p.press(SDLK_RETURN);
    p.continueResource("F5");expect(p.app.showingEndless()&&state(p)==loaded,"Endless quicksave Continue lost frozen state");
    expect(p.audio.count("thunderbolt")==thunderbolts,"Port active-flash quicksave replayed Thunderbolt");
    auto& losing=const_cast<EndlessRuntime&>(*p.app.endless());losing.cancelThunderbolt();losing.clearScriptedGrid();
    losing.editField().grid.originY=412;losing.editField().grid.lastRow=0;losing.placeScriptedEgg({0,0},3);
    for(unsigned i=0;i<400 && losing.motion().phase()==EndlessMotion::Phase::Playing;++i) { p.tick(); }
    expect(losing.motion().phase()==EndlessMotion::Phase::Crushing,"Save guard fixture did not reach natural crushing");
    p.press(SDLK_F5);expect(p.app.saveNotice()!=nullptr,"Supported crushing state could not be saved");
    expect(restoreEndless(readEndless(p.quick)).game->motion().phase()==EndlessMotion::Phase::Crushing,"Crushing save did not retain its native phase");p.press(SDLK_RETURN);
    p.continueResource("F5");p.tick(10);expect(p.app.endless()->motion().phase()==EndlessMotion::Phase::GameOver,"Restored crushing did not naturally reach GameOver");
    const auto quickBytes=bytes(p.quick);p.press(SDLK_F5);p.press(SDLK_F6);p.click(44,297);
    expect(!p.app.saveDialog()&&!p.app.saveDescription()&&!p.app.saveNotice()&&bytes(p.quick)==quickBytes,"Finished Endless overwrote save or opened slots");
    expect(bytes(timedPath)==timedBytes,"Endless overwrote an unrelated Time Trial slot");
    expect(bytes(stompedPath)==stompedBytes,"Endless saving overwrote an unrelated Stomped port slot");
    for(const auto& original:originals) { expect(resources.readBinary(original.first,32*1024*1024)==original.second,"Endless save/load modified a supplied SAV"); }
}
}
namespace {
void nativeScenario(SDL_Renderer* renderer,const std::filesystem::path& data,const std::filesystem::path& output) {
    const auto copy=output/"native-assets";std::filesystem::create_directories(copy);
    // Copy only ordinary resource data; never copy or execute the original PE.
    for(const auto& item:std::filesystem::recursive_directory_iterator(data)) {
        if(!item.is_regular_file()) { continue; }auto ext=item.path().extension().u8string();
        std::transform(ext.begin(),ext.end(),ext.begin(),[](unsigned char c) { return char(std::tolower(c)); });
        if(ext!=".gif" && ext!=".jpg" && ext!=".png" && ext!=".txt" && ext!=".xml" && ext!=".egg" && ext!=".hs" && ext!=".sav") { continue; }
        const auto target=copy/std::filesystem::relative(item.path(),data);std::filesystem::create_directories(target.parent_path());std::filesystem::copy_file(item.path(),target);
    }
    const ImageLoader original(data);auto synthetic=native_endless_fixture::make(original);
    native_fixture::number(synthetic.kroney,24,4);native_fixture::number(synthetic.kroney,28,2);
    const auto encoded=native_endless_fixture::encode(synthetic);const auto path=copy/"SLOT7.SAV";
    { std::ofstream out(path,std::ios::binary);out.write(reinterpret_cast<const char*>(encoded.data()),std::streamsize(encoded.size()));expect(bool(out),"Synthetic native save write failed"); }
    auto activeFlash=synthetic;NativeSaveFields flash;flash.words={{12,175},{16,1},{20,15},{24,2}};activeFlash.common.flash=flash;
    activeFlash.common.loaded->type=0;activeFlash.common.loaded->bonus=0;
    const auto flashed=native_endless_fixture::encode(activeFlash);
    { std::ofstream out(copy/"SLOT6.SAV",std::ios::binary);out.write(reinterpret_cast<const char*>(flashed.data()),std::streamsize(flashed.size()));expect(bool(out),"Synthetic active-flash native save write failed"); }
    const ImageLoader resources(copy);std::filesystem::create_directories(output/"native-menu");Preview p(renderer,resources,output/"native-menu");p.continueResource("slot7.sav");
    expect(p.app.showingEndless() && p.app.gameMode()==GameMode::Endless && p.app.difficulty()==2 && p.app.endless()->score()==1250 &&
        p.app.endless()->gameTime()==12345 && p.app.endless()->field().grid.cells==synthetic.common.grid.cells,"Synthetic native Endless Continue lost mode/statistics/grid");
    expect(!p.audio.active(SoundLoop::TickTock) && !p.audio.cues.empty() && p.audio.cues.back()==MusicCue::Endless,"Native import started an unsaved loop before Kroney Update or lost its music state");
    p.tick();expect(p.audio.active(SoundLoop::TickTock),"First ordinary native Kroney Update did not start TickTock at remaining4");
    p.capture("endless-synthetic-native-continue.bmp");const auto frozen=state(p);const auto* old=p.app.endless();
    p.app.loadNativeSave("slot7.sav");expect(p.app.endless()!=old && !p.audio.active(SoundLoop::TickTock),"Native replacement retained the old loop or started the new unsaved loop early");
    p.tick();p.capture("endless-synthetic-native-replaced.bmp");expect(state(p)==frozen && p.audio.active(SoundLoop::TickTock),"Replacement first native Update lost state or failed to start its new TickTock");
    const auto* current=p.app.endless();{ std::ofstream bad(path,std::ios::binary|std::ios::trunc);bad<<'x'; }
    bool failed=false;try { p.app.loadNativeSave("slot7.sav"); } catch(const std::exception&) { failed=true; }
    expect(failed && p.app.endless()==current && state(p)==frozen && p.audio.active(SoundLoop::TickTock),"Failed native adoption changed the active game/audio lifetime");
    const auto cueCount=p.audio.count("thunderbolt");p.app.loadNativeSave("slot6.sav");
    expect(p.app.endless()->activeBombFlash() && p.audio.count("thunderbolt")==cueCount+1 && !p.audio.active(SoundLoop::TickTock),"Valid native active-flash adoption did not emit one constructor cue or started an unsaved loop");
    p.capture("endless-synthetic-native-flash.bmp");const auto ticks=p.app.endless()->ticks(),time=p.app.endless()->gameTime();
    const auto remaining=p.app.endless()->kroney().remaining();
    for(unsigned i=1;i<=176;++i) {
        p.tick();expect(p.app.endless()->ticks()==ticks && p.app.endless()->gameTime()==time && p.app.endless()->kroney().remaining()==remaining &&
            !p.audio.active(SoundLoop::TickTock) && p.audio.count("thunderbolt")==cueCount+1,"Native loaded flash advanced Kroney or replayed constructor/loop output during its frozen branch");
    }
    expect(!p.app.endless()->activeBombFlash(),"Loaded native flash did not clean up on176");p.tick();
    expect(p.app.endless()->ticks()==ticks+1 && p.app.endless()->gameTime()==time+1 && p.audio.active(SoundLoop::TickTock) &&
        p.audio.count("thunderbolt")==cueCount+1,"TickTock did not wait for the first ordinary Update after loaded native flash cleanup");
}
}
int main(int argc,char** argv) {
    try {
        expect(argc==3,"Expected data directory and output directory");SDL_SetMainReady();SDL_setenv("SDL_AUDIODRIVER","dummy",1);expect(SDL_Init(0)==0,SDL_GetError());struct Quit { ~Quit() { SDL_Quit(); } } quit;
        std::unique_ptr<SDL_Surface,decltype(&SDL_FreeSurface)> surface(SDL_CreateRGBSurfaceWithFormat(0,640,480,32,SDL_PIXELFORMAT_ARGB8888),SDL_FreeSurface);
        expect(bool(surface),SDL_GetError());std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)> renderer(SDL_CreateSoftwareRenderer(surface.get()),SDL_DestroyRenderer);expect(bool(renderer),SDL_GetError());
        const ImageLoader resources(std::filesystem::u8path(argv[1]));const auto output=std::filesystem::u8path(argv[2])/std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
        std::filesystem::create_directories(output);scenario(renderer.get(),resources,output);nativeScenario(renderer.get(),std::filesystem::u8path(argv[1]),output);
        std::cout<<"Endless SDL port/synthetic-native Continue, Save slots, cancellation, modal focus, overwrite retry and quicksave passed\n";return 0;
    } catch(const std::exception& e) { std::cerr<<e.what()<<'\n';return 1; }
}
