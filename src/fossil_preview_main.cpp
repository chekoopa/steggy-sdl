#include "app_options.h"
#include "fossil_fragment.h"
#include "fossil_museum.h"
#include "fossil_session.h"
#include "fossil_view.h"
#include "platform_loop.h"
#include <iostream>
#include <memory>
#include <string>

namespace {
int run(int argc,char** argv)
{
    AppOptions options; bool smoke=false; FossilMode mode=FossilMode::Strategic;
    for(int i=1;i<argc;++i) {
        const std::string argument=argv[i];
        if(argument=="--smoke-test") { smoke=true; }
        else if(argument=="--data-dir"&&i+1<argc) {
            const std::string value=argv[++i]; if(value.empty()) { throw std::invalid_argument("Empty --data-dir"); }
            options.dataDirectory=std::filesystem::u8path(value);
        } else if(argument=="--mode"&&i+1<argc) {
            const std::string value=argv[++i];
            if(value=="strategic") { mode=FossilMode::Strategic; }
            else if(value=="panic") { mode=FossilMode::Panic; }
            else { throw std::invalid_argument("Expected --mode strategic|panic"); }
        } else if(argument=="--help") {
            std::cout<<"dynomite-fossil-preview [--data-dir PATH] [--mode strategic|panic] [--smoke-test]\n"
                "Fossil campaign with the original Museum. Mouse aims/fires; Space/P pauses, R restarts, Escape exits.\n";
            return 0;
        } else { throw std::invalid_argument("Expected --data-dir PATH, --mode strategic|panic, --smoke-test or --help"); }
    }
    SDL_SetMainReady();
    if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_TIMER|SDL_INIT_EVENTS)!=0) { throw std::runtime_error(SDL_GetError()); }
    struct Quit { ~Quit() { SDL_Quit(); } } quit;
    std::unique_ptr<char,decltype(&SDL_free)> base(SDL_GetBasePath(),SDL_free);
    if(!base) { throw std::runtime_error(SDL_GetError()); }
    const auto directory=resolveDataDirectory(options,std::filesystem::u8path(base.get()),std::filesystem::current_path());
    const char* title=mode==FossilMode::Strategic?"Dynomite SDL - Fossil Strategic campaign":"Dynomite SDL - Fossil Panic campaign";
    std::unique_ptr<SDL_Window,decltype(&SDL_DestroyWindow)> window(SDL_CreateWindow(title,SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,640,480,smoke?SDL_WINDOW_HIDDEN:SDL_WINDOW_RESIZABLE),SDL_DestroyWindow);
    if(!window) { throw std::runtime_error(SDL_GetError()); }
    std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)> renderer(SDL_CreateRenderer(window.get(),-1,
        smoke?SDL_RENDERER_SOFTWARE:SDL_RENDERER_ACCELERATED|SDL_RENDERER_PRESENTVSYNC),SDL_DestroyRenderer);
    if(!renderer) { renderer.reset(SDL_CreateRenderer(window.get(),-1,SDL_RENDERER_SOFTWARE)); }
    if(!renderer||SDL_RenderSetLogicalSize(renderer.get(),640,480)!=0) { throw std::runtime_error(SDL_GetError()); }
    ImageLoader resources(directory); const auto config=initialFossilRound(mode);
    const auto images=loadFossilFragmentImages(resources,config);
    FossilView view(renderer.get(),resources,config); const auto id=SDL_GetWindowID(window.get());
    const auto makeSession=[&] {
        return std::make_unique<FossilSession>(std::make_unique<FossilRuntime>(config,images.footprint,12345),
            [&](const FossilMuseumCollection& collection) { return std::make_unique<FossilMuseum>(renderer.get(),id,resources,collection); },
            [&](const FossilRoundConfig& round) { return loadFossilFragmentImages(resources,round).footprint; });
    };
    auto session=makeSession();view.configureScore(session->runtime());
    PlatformState platform(id,SDL_GetWindowFlags(window.get())&SDL_WINDOW_INPUT_FOCUS);
    UpdateClock clock(SDL_GetTicks64());
    int captured=-1,pointerX=250,pointerY=0; bool boundaryReported=false;
    const SDL_Rect buttons[]={{24,148,104,54},{26,414,97,31},{98,285,26,25}};
    const auto hit=[&](int x,int y) {
        const SDL_Point p{x,y}; for(int i=0;i<3;++i) { if(SDL_PointInRect(&p,&buttons[i])) { return i; } } return -1;
    };
    const auto reset=[&] {
        session=makeSession(); view.reset();view.configureScore(session->runtime()); boundaryReported=false;
        SDL_SetWindowTitle(window.get(),title); captured=-1; clock.beginFrame(SDL_GetTicks64(),true);
    };
    const auto pause=[&] {
        session->setPaused(!session->paused()); captured=-1; clock.beginFrame(SDL_GetTicks64(),true);
    };
    const auto event=[&](const SDL_Event& e) {
        platform.handleEvent(e); if(!platform.focused()) { captured=-1; }
        if(e.type==SDL_APP_WILLENTERBACKGROUND||e.type==SDL_APP_DIDENTERBACKGROUND||e.type==SDL_APP_DIDENTERFOREGROUND) {
            clock.beginFrame(SDL_GetTicks64(),true); captured=-1;
        }
        if(session->handleMuseumEvent(e,platform.focused())) { captured=-1; return; }
        if(!platform.focused()) { return; }
        if(e.type==SDL_KEYDOWN&&e.key.windowID==id&&!e.key.repeat) {
            if(e.key.keysym.sym==SDLK_ESCAPE) { platform.requestQuit(); }
            else if(e.key.keysym.sym==SDLK_SPACE||e.key.keysym.sym==SDLK_p) { pause(); }
            else if(e.key.keysym.sym==SDLK_r) { reset(); }
        }
        if(e.type==SDL_MOUSEMOTION&&e.motion.windowID==id&&e.motion.x>=150) {
            pointerX=e.motion.x-150; pointerY=e.motion.y; session->runtime().aim(pointerX,pointerY);
        }
        if(e.type==SDL_MOUSEBUTTONDOWN&&e.button.windowID==id&&e.button.button==SDL_BUTTON_LEFT) {
            captured=hit(e.button.x,e.button.y);
            if(captured<0&&e.button.x>=150&&e.button.x<640&&e.button.y>=0&&e.button.y<480) {
                pointerX=e.button.x-150; pointerY=e.button.y;
                session->runtime().aim(pointerX,pointerY); session->runtime().click();
            }
        }
        if(e.type==SDL_MOUSEBUTTONUP&&e.button.windowID==id&&e.button.button==SDL_BUTTON_LEFT) {
            const int action=captured; captured=-1;
            if(action>=0&&action==hit(e.button.x,e.button.y)) {
                if(action==0) { reset(); } else if(action==1) { platform.requestQuit(); } else { pause(); }
            }
        }
    };
    const auto queueClick=[&](SDL_Rect bounds) {
        SDL_Event e{}; e.type=SDL_WINDOWEVENT; e.window.windowID=id; e.window.event=SDL_WINDOWEVENT_FOCUS_GAINED;
        if(SDL_PushEvent(&e)<0) { throw std::runtime_error(SDL_GetError()); }
        e={}; e.type=SDL_MOUSEBUTTONDOWN; e.button.windowID=id; e.button.button=SDL_BUTTON_LEFT;
        e.button.x=bounds.x+bounds.w/2; e.button.y=bounds.y+bounds.h/2;
        if(SDL_PushEvent(&e)<0) { throw std::runtime_error(SDL_GetError()); }
        e.type=SDL_MOUSEBUTTONUP;
        if(SDL_PushEvent(&e)<0) { throw std::runtime_error(SDL_GetError()); }
    };
    unsigned frames=0,smokeTicks=0,museumTicks=0; bool fired=false,impact=false,openQueued=false,closeQueued=false,resumed=false;
    std::uint64_t frozenTick=0,resumeTick=0;
    while(platform.running()) {
        SDL_Event e{}; while(SDL_PollEvent(&e)) { event(e); }
        if(!platform.running()) { break; }
        if(platform.suspended()) {
            clock.beginFrame(SDL_GetTicks64(),true);
            if(SDL_WaitEventTimeout(&e,50)) { event(e); } continue;
        }
        clock.beginFrame(SDL_GetTicks64(),!smoke&&!platform.focused());
        while(clock.takeUpdate()) {
            const auto before=session->runtime().ticks();
            session->update(); auto& game=session->runtime();
            if(game.ticks()!=before) { view.update((game.bonusMask()&1)!=0); }
            if(!game.impacts().empty()) { impact=true; }
            if(session->campaignComplete()&&!boundaryReported) {
                boundaryReported=true;
                SDL_SetWindowTitle(window.get(),"Dynomite SDL - Fossil campaign complete; R restarts, Escape exits");
                std::cout<<"Fossil campaign complete (15 fossils, 45 fragments). Final results presentation is not yet implemented.\n";
            }
            if(session->missingMuseumBackend()) { throw std::runtime_error("Fossil Museum backend unavailable"); }
            if(smoke) {
                ++smokeTicks;
                if(game.ready()&&!fired) { game.aim(250,0); fired=bool(game.click().flightId); }
                if(impact&&!openQueued) {
                    frozenTick=game.ticks(); openQueued=true; queueClick(FossilSession::museumButtonBounds());
                }
                if(session->museum()) {
                    if(museumTicks==0) { frozenTick=before; }
                    if(game.ticks()!=frozenTick) { throw std::runtime_error("Museum advanced the underlying Fossil runtime"); }
                    ++museumTicks;
                    if(museumTicks>=10&&session->museum()->entranceY()==0&&!closeQueued) {
                        closeQueued=true; queueClick(session->museum()->closeBounds());
                    }
                } else if(closeQueued) {
                    if(!resumeTick) { resumeTick=game.ticks(); }
                    if(game.ticks()>=resumeTick+10) { resumed=true; }
                }
            }
        }
        SDL_SetRenderDrawColor(renderer.get(),24,28,32,255); SDL_RenderClear(renderer.get());
        view.setMuseumButtonPose(session->museumButtonHovered(),session->museumButtonPressed());
        view.draw(session->runtime(),pointerX,pointerY);
        if(session->museum()) { session->museum()->draw(); }
        SDL_RenderPresent(renderer.get()); ++frames;
        if(smoke&&(resumed||smokeTicks>=1500)) { break; }
        SDL_Delay(smoke?10:1);
    }
    if(smoke) {
        if(!fired||!impact||!openQueued||museumTicks<10||!closeQueued||!resumed||frames==0) {
            throw std::runtime_error("Fossil preview smoke failed: entrance/shot/impact/Museum/freeze/resume");
        }
        std::cout<<"Fossil "<<(mode==FossilMode::Strategic?"Strategic":"Panic")
            <<" preview smoke passed: real shot, impact, SDL Museum open/close, frozen game and resume ("<<frames<<" frames)\n";
    }
    return 0;
}
}
int main(int argc,char** argv)
{
    try { return run(argc,argv); }
    catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
}
