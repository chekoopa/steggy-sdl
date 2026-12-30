#include "title_preview.h"
#include "time_trial_runtime.h"
#include "time_trial_snapshot.h"
#include "native_time_trial_save.h"
#include "platform_loop.h"
#include <chrono>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
namespace {
void expect(bool v,const char* s) { if(!v) { throw std::runtime_error(s); } }
SDL_Event mouse(Uint32 t,int x,int y) { SDL_Event e{};e.type=t;e.button.windowID=7;e.button.button=SDL_BUTTON_LEFT;e.button.x=x;e.button.y=y;return e; }
SDL_Event key(SDL_Keycode k,Uint16 mod=KMOD_NONE) { SDL_Event e{};e.type=SDL_KEYDOWN;e.key.windowID=7;e.key.keysym.sym=k;e.key.keysym.mod=mod;return e; }
SDL_Event focus(bool v) { SDL_Event e{};e.type=SDL_WINDOWEVENT;e.window.windowID=7;e.window.event=v?SDL_WINDOWEVENT_FOCUS_GAINED:SDL_WINDOWEVENT_FOCUS_LOST;return e; }
class Preview {
    SDL_Renderer* renderer_;std::filesystem::path output_;PlatformState platform_{7,true};
public:
    std::filesystem::path quick;TitlePreview app;
    Preview(SDL_Renderer* r,const ImageLoader& resources,const std::filesystem::path& out)
        : renderer_(r),output_(out),quick(out/"checkpoint.dsv"),app(r,7,resources,"properties/default.xml",{}, {}, {},out/"scores",quick) {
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
    expect(app.showingMenu()&&!app.showingTimeTrial()&&app.menuPage()==IntroPage::Main,"Continue fixture did not begin at Main");
    click(400,270);click(480,430);expect(app.menuPage()==IntroPage::SavedGames,"Actual Continue did not open saved games");
    const auto& entries=app.saves().entries;std::size_t index=0;
    while(index<entries.size()&&entries[index].resource!=resource) { ++index; }expect(index<entries.size(),"Requested native/port save missing from actual catalog");
    // Picker refresh initially shows the page containing preferredSelection().
    const int page=app.selectedSave()<0?0:app.selectedSave()/9;
    for(int p=page;p<int(index/9);++p) { click(535,405); }for(int p=page;p>int(index/9);--p) { click(365,405); }
    if(app.selectedSave()!=int(index)) { click(370+int(index%3)*90,165+int(index%9/3)*90); }
    rawClick(480,430);expect(!app.showingTimeTrial(),"Continue restored runtime inside widget callback");tick();
}
std::vector<std::uint8_t> state(const Preview& p) {
    expect(p.app.timeTrial()!=nullptr,"Missing Time Trial for state comparison");
    return captureTimeTrial(*p.app.timeTrial(),std::make_shared<ComboAnnouncements>(p.app.sidebarAnnouncer()),0).state;
}
std::vector<std::uint8_t> bytes(const std::filesystem::path& path) {
    std::ifstream f(path,std::ios::binary);return std::vector<std::uint8_t>((std::istreambuf_iterator<char>(f)),{});
}
void scenario(SDL_Renderer* renderer,const ImageLoader& resources,const std::filesystem::path& output) {
    std::string resource;std::vector<std::pair<std::string,std::vector<std::uint8_t>>> originals;
    for(const auto& name:resources.namesWithExtension(".sav")) {
        auto data=resources.readBinary(name,32*1024*1024);originals.emplace_back(name,data);
        if(NativeSaveHeader::parse(data).mode!="Time Trial") { continue; }
        const auto native=NativeTimeTrialSave::parse(data);
        if(!native.common.game.flag(304)&&!native.common.game.flag(305)&&!native.common.game.flag(306)&&resource.empty()) { resource=name; }
    }
    expect(!resource.empty(),"No supplied unfinished native Time Trial SLOT save");
    // Keep an actual Stomped port slot beside the Time Trial destination.
    auto stomped=importNativeStomped(renderer,7,resources,NativeStompedSave::parse(resources.readBinary("slot4.sav",32*1024*1024)));
    const auto stompedPath=SaveGameCatalog::slotPath(output/"checkpoint.dsv",0);
    saveStomped(stompedPath,captureStomped(*stomped.board,resources,stomped.resource,stomped.difficulty));const auto stompedBytes=bytes(stompedPath);
    Preview p(renderer,resources,output);p.continueResource(resource);
    const auto native=NativeTimeTrialSave::parse(resources.readBinary(resource,32*1024*1024));
    expect(p.app.showingTimeTrial()&&!p.app.showingBoard()&&!p.app.showingTutorial()&&!p.app.timeTrial()->won(),"Native Continue did not restore ordinary unfinished Time Trial");
    expect(p.app.timeTrial()->field().difficulty==native.common.game.integer(120)&&p.app.timeTrial()->gameTime()==std::uint64_t(native.common.game.integer(460))&&
        p.app.timeTrial()->field().grid.cells==native.common.grid.cells,"Native Continue changed saved difficulty, timer or grid");
    p.capture("time-trial-native-continue.bmp");
    const auto loaded=state(p);p.event(key(SDLK_F6));expect(!p.app.saveDialog()&&p.app.paused(),"F6 opened slots inline or failed modal pause");p.tick();
    expect(p.app.saveDialog()!=nullptr,"F6 did not open Time Trial slots");p.tick(20);expect(state(p)==loaded,"Save picker advanced Time Trial or Sidebar");
    p.press(SDLK_RETURN);expect(p.app.saveDialog()&&!p.app.saveDescription(),"Save accepted no slot selection");
    p.click(p.app.saveDialog()->slotBounds(7));p.press(SDLK_RETURN);expect(p.app.saveDescription()!=nullptr,"Empty slot did not request description");
    p.describe("cancelled");p.press(SDLK_ESCAPE);expect(p.app.saveDialog()&&!p.app.saveDescription(),"Description cancellation lost slot picker");
    p.press(SDLK_ESCAPE);expect(!p.app.saveDialog()&&!p.app.paused()&&state(p)==loaded,"Save cancellation changed saved state or left modal pause");
    p.rawClick(44,297);p.tick();expect(p.app.saveDialog()!=nullptr,"Time Trial Sidebar disk did not open slots");p.capture("time-trial-save-slots.bmp");
    p.click(p.app.saveDialog()->slotBounds(7));p.press(SDLK_RETURN);p.describe("TT checkpoint");p.capture("time-trial-save-description.bmp");
    p.event(key(SDLK_RETURN));expect(!p.app.saveNotice(),"Description wrote save inside event dispatch");p.tick();
    const auto path=SaveGameCatalog::slotPath(p.quick,7);auto saved=readTimeTrial(path);
    expect(p.app.saveNotice()&&p.app.showingTimeTrial()&&p.app.paused()&&saved.description=="TT checkpoint"&&saved.thumbnail&&saved.thumbnail->pixels.size()==3600,"Time Trial save lost state/description/thumbnail or success modal");
    auto restored=restoreTimeTrial(saved);expect(captureTimeTrial(*restored.game,restored.sidebarActor,0).state==loaded,"Time Trial slot snapshot changed frozen native-import state");
    p.capture("time-trial-save-success.bmp");p.tick(30);expect(state(p)==loaded,"Game Saved modal advanced Time Trial");
    const auto okay=p.app.saveNotice()->yesBounds();p.event(mouse(SDL_MOUSEBUTTONDOWN,okay.x+5,okay.y+5));p.event(focus(false));p.tick(20);p.event(focus(true));
    p.event(mouse(SDL_MOUSEBUTTONUP,okay.x+5,okay.y+5));p.tick();expect(p.app.saveNotice()!=nullptr,"Focus recovery acknowledged a cancelled save confirmation");
    p.press(SDLK_RETURN);expect(!p.app.showingTimeTrial()&&!p.app.saveNotice()&&p.app.menuPage()==IntroPage::Main,"Game Saved OK did not return to Main");
    p.continueResource("Slot 8");expect(p.app.showingTimeTrial()&&state(p)==loaded,"Actual port-slot Continue did not restore identical Time Trial/Sidebar");
    p.press(SDLK_F6);p.click(p.app.saveDialog()->slotBounds(7));p.press(SDLK_RETURN);
    expect(p.app.saveOverwrite()&&!p.app.saveDescription(),"Occupied Time Trial slot skipped overwrite confirmation");
    p.press(SDLK_ESCAPE);expect(p.app.saveDialog()&&!p.app.saveOverwrite(),"Overwrite No discarded slots");p.press(SDLK_RETURN);
    p.click(p.app.saveOverwrite()->yesBounds());expect(p.app.saveDescription()!=nullptr,"Overwrite Yes omitted description");p.describe("TT replacement");
    auto temporary=path;temporary+=".tmp";std::filesystem::create_directory(temporary);{ std::ofstream block(temporary/"block");block<<'x'; }
    const auto previous=bytes(path);p.press(SDLK_RETURN);
    expect(p.app.saveDescription()&&p.app.paused()&&bytes(path)==previous,"Failed Time Trial overwrite lost original file or retry modal");
    p.capture("time-trial-save-retry.bmp");std::filesystem::remove(temporary/"block");std::filesystem::remove(temporary);p.press(SDLK_RETURN);
    expect(p.app.saveNotice()&&readTimeTrial(path).description=="TT replacement","Time Trial overwrite retry failed");p.press(SDLK_RETURN);
    p.continueResource("Slot 8");expect(p.app.showingTimeTrial()&&state(p)==loaded,"Overwritten Time Trial Continue changed frozen state");
    p.event(key(SDLK_F5));expect(!p.app.saveNotice(),"F5 wrote inside event dispatch");p.tick();
    expect(p.app.saveNotice()&&std::filesystem::exists(p.quick),"Time Trial F5 did not write independent quick save");p.press(SDLK_RETURN);
    p.continueResource("F5");expect(p.app.showingTimeTrial()&&state(p)==loaded,"Time Trial quicksave Continue lost frozen state");
    const auto quickBytes=bytes(p.quick);const_cast<TimeTrialRuntime*>(p.app.timeTrial())->clearScriptedGrid();p.tick();
    expect(p.app.timeTrial()->won(),"Finished-save guard fixture did not observe actual empty field");
    p.press(SDLK_F5);p.press(SDLK_F6);p.click(44,297);
    expect(!p.app.saveDialog()&&!p.app.saveDescription()&&!p.app.saveNotice()&&bytes(p.quick)==quickBytes,"Finished Time Trial was accepted for saving or overwrote quicksave");
    expect(bytes(stompedPath)==stompedBytes,"Time Trial saving overwrote an unrelated Stomped port slot");
    for(const auto& original:originals) { expect(resources.readBinary(original.first,32*1024*1024)==original.second,"Time Trial save/load modified a supplied SAV"); }
}
}
int main(int argc,char** argv) {
    try {
        expect(argc==3,"Expected data directory and output directory");SDL_SetMainReady();expect(SDL_Init(0)==0,SDL_GetError());struct Quit { ~Quit() { SDL_Quit(); } } quit;
        std::unique_ptr<SDL_Surface,decltype(&SDL_FreeSurface)> surface(SDL_CreateRGBSurfaceWithFormat(0,640,480,32,SDL_PIXELFORMAT_ARGB8888),SDL_FreeSurface);
        expect(bool(surface),SDL_GetError());std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)> renderer(SDL_CreateSoftwareRenderer(surface.get()),SDL_DestroyRenderer);expect(bool(renderer),SDL_GetError());
        const ImageLoader resources(std::filesystem::u8path(argv[1]));const auto output=std::filesystem::u8path(argv[2])/std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
        std::filesystem::create_directories(output);scenario(renderer.get(),resources,output);
        std::cout<<"Time Trial actual native/port Continue, Save slots, cancellation, modal focus, overwrite retry and quicksave passed\n";return 0;
    } catch(const std::exception& e) { std::cerr<<e.what()<<'\n';return 1; }
}
