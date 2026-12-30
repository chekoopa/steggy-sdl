#include "title_preview.h"
#include "tutorial_overlay.h"
#include "time_trial_runtime.h"
#include "fossil_session.h"
#include "platform_loop.h"
#include <algorithm>
#include <iostream>
#include <memory>
#include <stdexcept>

namespace {
void expect(bool v,const char* s) { if(!v) { throw std::runtime_error(s); } }
SDL_Event mouse(Uint32 type,int x,int y,Uint32 window=7,Uint8 button=SDL_BUTTON_LEFT)
{
    SDL_Event e{};e.type=type;
    if(type==SDL_MOUSEMOTION) { e.motion.windowID=window;e.motion.x=x;e.motion.y=y; }
    else { e.button.windowID=window;e.button.button=button;e.button.clicks=1;e.button.x=x;e.button.y=y; }return e;
}
SDL_Event key(SDL_Keycode symbol) { SDL_Event e{};e.type=SDL_KEYDOWN;e.key.windowID=7;e.key.keysym.sym=symbol;return e; }
SDL_Event focus(bool gained) {
    SDL_Event e{};e.type=SDL_WINDOWEVENT;e.window.windowID=7;
    e.window.event=gained ? SDL_WINDOWEVENT_FOCUS_GAINED : SDL_WINDOWEVENT_FOCUS_LOST;return e;
}
struct RecordedAudio : AudioSink {
    std::vector<std::string> sounds;std::vector<MusicCue> musicCues;
    void sound(const char* name) override { sounds.emplace_back(name); }
    void music(MusicCue cue) override { musicCues.push_back(cue); }
};
class Preview {
public:
    Preview(SDL_Renderer* renderer,const ImageLoader& resources,std::filesystem::path output)
        : renderer_(renderer),output_(std::move(output)),app(renderer,7,resources,"properties/default.xml",{}, {}, {},{},output_/"unused.dsv"),layout_(renderer,7,resources)
    {
        app.setAudio(&audio);for(unsigned i=0;i<20 && !app.ready();++i) { tick(); }
        expect(app.ready() && !app.showingMenu(),"Tutorial menu fixture bypassed title or failed loading");
        capture("tutorial-menu-title.bmp");rawClick(320,450);
        expect(!app.showingMenu(),"Title Play committed inside its widget callback");tick();
        expect(app.showingMenu(),"Title Play did not enter actual Main");tick(350);mainPixels_=capture("tutorial-menu-main.bmp");
    }
    void event(const SDL_Event& e) { platform_.handleEvent(e);app.handleEvent(e,platform_.focused()); }
    void tick(unsigned n=1) { for(unsigned i=0;i<n;++i) { if(platform_.running() && platform_.focused()) { app.update(); } } }
    void rawClick(int x,int y) { event(mouse(SDL_MOUSEBUTTONDOWN,x,y));event(mouse(SDL_MOUSEBUTTONUP,x,y)); }
    void click(int x,int y) { rawClick(x,y);tick(); }
    void click(SDL_Rect r) { click(r.x+r.w/2,r.y+r.h/2); }
    bool at(int state) const {
        return app.tutorial() && app.tutorial()->step() && app.tutorial()->step()->state==state &&
            app.tutorial()->flow().state()==state && app.tutorial()->flow().enteredState()==state;
    }
    void wait(int state,unsigned limit=2500) {
        for(unsigned i=0;i<limit && !at(state);++i) {
            expect(app.tutorial() && !app.tutorial()->unsupportedEntry(),"Main Tutorial entered unsupported backend");tick();
        }expect(at(state),"Main Tutorial did not display expected native step");
    }
    SDL_Rect nextBounds() { expect(app.tutorial()!=nullptr,"No active Tutor for Continue");layout_.sync(*app.tutorial());return layout_.continueBounds(); }
    void next(int state) {
        expect(app.tutorial() && app.tutorial()->step() && !app.tutorial()->step()->waitForGame,"Practice must not expose Continue");
        click(nextBounds());wait(state);
    }
    void start(bool repeatedChoice) {
        expect(app.showingMenu() && !app.showingTutorial() && app.menuPage()==IntroPage::Main && app.menuSelection()==0,"Tutorial restart did not begin at Main New Game");
        click(430,345);expect(app.menuSelection()==2 && !app.showingTutorial(),"One Main Tutorial click did not only select it");
        rawClick(repeatedChoice ? 430 : 490,repeatedChoice ? 345 : 430);
        expect(!app.showingTutorial(),"Main Tutorial created scene inside event batch");tick();
        expect(app.showingTutorial() && !app.showingBoard() && app.gameMode()==GameMode::Endless && app.difficulty()==1,"Main Tutorial missed real Endless difficulty1 foundation");
        expect(app.tutorial()->supportsStomped() && app.tutorial()->supportsFossil() && app.tutorial()->supportsTimeTrial(),"Main Tutorial omitted real backend factories");wait(1);
    }
    void link(unsigned index,int state) {
        expect(at(3) && app.tutorial()->step()->modeLinks && index<4,"Mode-link fixture has no native links");
        const auto step=*app.tutorial()->step();const auto before=app.tutorial()->flow().state();
        rawClick(step.x+80,step.y+129+int(index)*19);
        expect(app.tutorial()->flow().state()==before,"Mode-link callback replaced game inside event batch");tick();wait(state);
    }
    void mainReturn() {
        rawClick(60,170);expect(app.showingTutorial(),"New Game destroyed Tutorial during callback");tick();
        expect(!app.showingTutorial() && !app.showingNewGameConfirmation() && !app.showingExitConfirmation() &&
            app.showingMenu() && app.menuPage()==IntroPage::Main && app.menuSelection()==0,"Tutorial New Game did not return directly to Main");
        event(mouse(SDL_MOUSEBUTTONUP,430,345));tick();
        expect(!app.showingTutorial() && app.menuSelection()==0,"Stale retired Tutorial release activated Main");
        checkMainControls();
    }
    void checkMainControls() {
        expect(!app.showingTutorial() && !app.showingBoard() && app.menuPage()==IntroPage::Main,"Sidebar pixel fixture is not actual Main");
        // Native hide(0) can retain Inchy at y313..385 for several updates.
        // This fixture has no combo balloon over the separate control rows.
        expect(app.sidebarAnnouncer().caption()==0,"Sidebar fixture has an overlapping native combo caption");
        const auto pixels=capture({});
        for(const auto r:{SDL_Rect{32,285,25,24},SDL_Rect{98,285,25,24},SDL_Rect{98,390,25,24}}) {
            for(int y=r.y;y<r.y+r.h;++y) { for(int x=r.x;x<r.x+r.w;++x) {
                const auto i=std::size_t(y*640+x);
                expect(pixels[i]==mainPixels_[i],"Tutorial return leaked Save, Pause or Museum glyphs into Main Sidebar");
            } }
        }
    }
    std::vector<std::uint32_t> capture(const std::string& name) {
        SDL_RenderSetClipRect(renderer_,nullptr);SDL_SetRenderDrawColor(renderer_,24,28,32,255);SDL_RenderClear(renderer_);app.draw();
        std::vector<std::uint32_t> pixels(640*480);
        expect(SDL_RenderReadPixels(renderer_,nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),640*4)==0,SDL_GetError());
        if(!name.empty()) {
            auto* surface=SDL_CreateRGBSurfaceWithFormatFrom(pixels.data(),640,480,32,640*4,SDL_PIXELFORMAT_ARGB8888);
            expect(surface!=nullptr,SDL_GetError());const int result=SDL_SaveBMP(surface,(output_/name).u8string().c_str());
            SDL_FreeSurface(surface);expect(result==0,SDL_GetError());
        }return pixels;
    }
private:
    SDL_Renderer* renderer_;std::filesystem::path output_;
    std::vector<std::uint32_t> mainPixels_;
public:
    RecordedAudio audio;TitlePreview app;
private:
    PlatformState platform_{7,true};TutorialOverlay layout_;
};
void sidebarAndFocus(Preview& p)
{
    const auto* session=p.app.tutorial();expect(session!=nullptr,"Sidebar fixture has no Tutorial");
    const auto tick=session->activeTicks();const auto bounds=p.nextBounds();
    p.event(mouse(SDL_MOUSEBUTTONDOWN,bounds.x+5,bounds.y+5));p.event(focus(false));p.tick(100);
    expect(session->activeTicks()==tick && p.at(1),"Inactive platform advanced Tutorial or Tutor delay");
    p.event(focus(true));p.event(mouse(SDL_MOUSEBUTTONUP,bounds.x+5,bounds.y+5));p.tick();
    expect(p.at(1),"Focus recovery replayed captured Continue");
    p.rawClick(110,297);p.rawClick(44,297);p.event(key(SDLK_F5));p.event(key(SDLK_F6));p.tick();
    expect(!p.app.paused() && !p.app.saveDialog() && !p.app.saveNotice(),"Tutorial Pause/Save invoked diagnostic or normal-game controls");
    const auto before=session->activeTicks();p.rawClick(60,430);
    expect(p.app.showingTutorial() && p.app.showingExitConfirmation(),"Tutorial Exit did not queue app confirmation");p.tick();
    expect(p.app.exitConfirmation() && p.app.paused() && session->activeTicks()==before,"Exit modal did not freeze same Tutorial game");
    p.capture("tutorial-menu-exit.bmp");p.tick(30);
    expect(session->activeTicks()==before && p.at(1),"Exit confirmation advanced Tutorial");
    const auto no=p.app.exitConfirmation()->noBounds();
    p.event(mouse(SDL_MOUSEBUTTONDOWN,no.x+5,no.y+5));p.event(focus(false));p.tick(30);p.event(focus(true));
    p.event(mouse(SDL_MOUSEBUTTONUP,no.x+5,no.y+5));p.tick();
    expect(p.app.showingExitConfirmation() && !p.app.quitRequested(),"Focus recovery activated Exit No");
    p.click(no);expect(!p.app.showingExitConfirmation() && !p.app.quitRequested() && !p.app.paused() && p.app.tutorial()==session &&
        session->activeTicks()==before,"Exit No restarted game or advanced it during modal removal");
    p.tick();expect(session->activeTicks()==before+1,"Exit No did not resume same Tutorial");
    p.click(80,260);expect(p.app.showingOptions() && p.app.options() && p.app.paused(),"Native Tutorial Options did not open");
    const auto optionsTick=session->activeTicks();p.capture("tutorial-menu-options.bmp");p.tick(30);
    p.rawClick(bounds.x+5,bounds.y+5);p.tick();
    expect(p.app.showingOptions() && p.at(1) && session->activeTicks()==optionsTick,"Options passed Continue through or advanced game");
    p.event(key(SDLK_ESCAPE));p.tick();
    expect(!p.app.showingOptions() && !p.app.paused() && p.app.tutorial()==session && session->activeTicks()==optionsTick,"Options closure lost Tutorial or modal clock boundary");
    p.tick();expect(session->activeTicks()==optionsTick+1,"Options closure did not resume Tutorial");
}
void scenario(SDL_Renderer* renderer,const ImageLoader& resources,const std::filesystem::path& output)
{
    Preview p(renderer,resources,output);const auto music=p.audio.musicCues;
    const auto welcomes=std::count(p.audio.sounds.begin(),p.audio.sounds.end(),"xwelcometodynomite");
    const auto* actor=&p.app.sidebarAnnouncer();
    for(unsigned route=0;route<4;++route) {
        p.start(route%2!=0);
        expect(&p.app.sidebarAnnouncer()==actor && p.audio.musicCues==music,"Tutorial recreated Sidebar actor or changed native music");
        if(route==0) { sidebarAndFocus(p); }
        p.next(2);p.next(3);p.capture("tutorial-menu-links-"+std::to_string(route)+".bmp");
        constexpr int entries[]={51,67,80,100};p.link(route,entries[route]);
        const auto* session=p.app.tutorial();expect(session!=nullptr,"Real mode link discarded Tutorial");
        if(route==0) {
            expect(p.app.gameMode()==GameMode::Endless && p.app.difficulty()==1 && !session->stomped() && !session->fossil() &&
                !session->timeTrial() && session->runtime().isTutorial() && session->runtime().field().hatchPeriodTicks==5000000,
                "Endless link did not enter actual native Tutorial section");
        } else if(route==1) {
            expect(p.app.gameMode()==GameMode::Stomped && p.app.difficulty()==2 && session->stomped() && session->stomped()->isTutorial(),
                "Stomped link did not instantiate actual DEFAULT.EGG difficulty2 board");
        } else if(route==2) {
            expect(p.app.gameMode()==GameMode::Fossil && p.app.difficulty()==2 && session->fossil() && session->fossil()->runtime().isTutorial() &&
                session->fossil()->runtime().field().config.fossil==1 && session->fossil()->runtime().field().config.part==1,
                "Fossil link did not instantiate actual first Strategic fragment");
        } else {
            expect(p.app.gameMode()==GameMode::TimeTrial && p.app.difficulty()==2 && session->timeTrial() &&
                session->timeTrial()->isTutorial() && session->timeTrial()->field().rows==30 && session->timeTrial()->field().grid.eggTypeLimit()==7,
                "Time Trial link did not instantiate actual finite Normal field");
        }
        p.capture("tutorial-menu-mode-"+std::to_string(route)+".bmp");
        if(route<3) {
            p.mainReturn();expect(p.audio.musicCues==music,"Tutorial New Game restarted Intro music");continue;
        }
        p.next(101);p.next(102);p.next(103);
        expect(session->step()->waitForGame && session->timeTrial()->shots().acceptedClicks()==0,"Actual Time Trial practice did not wait for accepted clicks");
        for(unsigned i=0;i<4;++i) { p.rawClick(400,40); }
        expect(session->timeTrial()->shots().acceptedClicks()==4 && p.at(103),"Field callbacks replaced accepted clicks with completed projectiles or advanced Tutor inline");
        p.tick();p.wait(104);p.next(105);p.capture("tutorial-menu-time-trial-105.bmp");
        for(int state=106;state<=110;++state) { p.next(state); }
        p.capture("tutorial-menu-time-trial-110.bmp");
        const auto last=p.nextBounds();p.rawClick(last.x+5,last.y+5);
        expect(p.app.showingTutorial(),"Final Continue destroyed Tutorial inside event batch");
        for(unsigned i=0;i<100 && p.app.showingTutorial();++i) { p.tick(); }
        expect(!p.app.showingTutorial() && !p.app.showingBoard() && p.app.showingMenu() && p.app.menuPage()==IntroPage::Main &&
            p.app.menuSelection()==0 && !p.app.paused() && !p.app.showingScoreName() && !p.app.endScreen(),
            "Native111 failed Main restoration or fabricated result screen");
        p.event(mouse(SDL_MOUSEBUTTONUP,last.x+5,last.y+5));p.tick(200);
        expect(!p.app.showingTutorial() && p.app.menuSelection()==0 && &p.app.sidebarAnnouncer()==actor && p.audio.musicCues==music &&
            std::count(p.audio.sounds.begin(),p.audio.sounds.end(),"xwelcometodynomite")==welcomes,
            "Completion replayed stale input, recreated Sidebar, restarted music or repeated welcome voice");
        expect(std::count(p.audio.sounds.begin(),p.audio.sounds.end(),"chime")>=1,"Tutorial conclusion omitted native chime");
        p.checkMainControls();
        p.capture("tutorial-menu-completed-main.bmp");
    }
    expect(!std::filesystem::exists(output/"unused.dsv"),"Tutorial Save wrote a game file");
    PlatformState closing(7,true);auto close=focus(true);close.window.event=SDL_WINDOWEVENT_CLOSE;closing.handleEvent(close);
    expect(!closing.running(),"SDL platform close contract changed during Tutorial menu integration");
}
}
int main(int argc,char** argv)
{
    try {
        expect(argc==3,"Expected data directory and output directory");SDL_SetMainReady();expect(SDL_Init(0)==0,SDL_GetError());
        struct Quit { ~Quit() { SDL_Quit(); } } quit;
        std::unique_ptr<SDL_Surface,decltype(&SDL_FreeSurface)> surface(SDL_CreateRGBSurfaceWithFormat(0,640,480,32,SDL_PIXELFORMAT_ARGB8888),SDL_FreeSurface);
        expect(bool(surface),SDL_GetError());std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)> renderer(SDL_CreateSoftwareRenderer(surface.get()),SDL_DestroyRenderer);
        expect(bool(renderer),SDL_GetError());const ImageLoader resources(std::filesystem::u8path(argv[1]));
        const auto output=std::filesystem::u8path(argv[2]);std::filesystem::create_directories(output);scenario(renderer.get(),resources,output);
        std::cout<<"Main-menu Tutorial SDL launch, four real backends, Sidebar modals/focus, native Time Trial practice and 111 return passed\n";return 0;
    } catch(const std::exception& e) { std::cerr<<e.what()<<'\n';return 1; }
}
