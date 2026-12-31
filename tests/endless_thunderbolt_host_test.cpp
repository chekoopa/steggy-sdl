#include "endless_host.h"
#include "inchy_announcer_state.h"
#include "audio_sink.h"
#include <algorithm>
#include <iostream>
#include <memory>
#include <stdexcept>

namespace {
void expect(bool v,const char* text) { if(!v) { throw std::runtime_error(text); } }
SDL_Event mouse(Uint32 type,int x,int y) { SDL_Event e{};e.type=type;e.button.windowID=1;e.button.button=SDL_BUTTON_LEFT;e.button.clicks=1;e.button.x=x;e.button.y=y;return e; }
SDL_Event key(SDL_Keycode k) { SDL_Event e{};e.type=SDL_KEYDOWN;e.key.windowID=1;e.key.keysym.sym=k;return e; }
struct Audio : AudioSink {
    std::vector<std::string> events;
    void sound(const char* name) override { events.emplace_back(name); }
    std::size_t count(const char* name) const { return std::size_t(std::count(events.begin(),events.end(),name)); }
};
bool sameRandom(EggRandom a,EggRandom b) { for(unsigned i=0;i<64;++i) { if(a.range(20)!=b.range(20) || a.fallback()!=b.fallback()) { return false; } }return true; }
void realMatch(EndlessHost& host) {
    auto& game=host.game();game.clearScriptedGrid();game.editMotion().setReady(true);game.editField().grid.originY=-11;game.editField().grid.lastRow=5;
    game.editField().descent.setRate(0);game.editField().grid.serializedTail[23]=0;game.editField().hatchMarks={};game.editKroney().setDuration(100000);
    game.placeScriptedEgg({0,0},3);game.placeScriptedEgg({4,0},2);game.placeScriptedEgg({5,0},2);game.shots().load({2,0});int pointer=-1;
    for(int x=70;x<=430;++x) {
        const auto p=EggFlight::launch(250,EggFlight::aimAngle(250,x,30),2).predictLanding(game.field().grid,game.field().width);if(!p) { continue; }
        auto grid=game.field().grid;grid.cells[std::size_t(p->column*100+p->row)]=2;grid.lastRow=std::max(grid.lastRow,float(p->row));
        const auto r=resolveEggMatch(grid,*p,2);if(r.matched.size()==3 && r.detached.empty()) { pointer=x;break; }
    }
    expect(pointer>=0,"No genuine Thunderbolt combo trajectory");host.handleEvent(mouse(SDL_MOUSEBUTTONDOWN,pointer+150,30),true);host.handleEvent(mouse(SDL_MOUSEBUTTONUP,pointer+150,30),true);
    for(unsigned i=0;i<200;++i) { host.update();if(!game.impacts().empty()) { break; } }
    expect(game.impacts().size()==1 && game.impacts().front().resolution.matched.size()==3,"SDL combo practice did not really match three eggs");
}
}
int main(int argc,char** argv) {
    try {
        expect(argc==3,"Expected original data directory and output directory");SDL_SetMainReady();SDL_setenv("SDL_AUDIODRIVER","dummy",1);expect(SDL_Init(0)==0,SDL_GetError());
        struct Quit { ~Quit() { SDL_Quit(); } } quit;
        std::unique_ptr<SDL_Surface,decltype(&SDL_FreeSurface)> surface(SDL_CreateRGBSurfaceWithFormat(0,640,480,32,SDL_PIXELFORMAT_ARGB8888),SDL_FreeSurface);expect(bool(surface),SDL_GetError());
        std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)> renderer(SDL_CreateSoftwareRenderer(surface.get()),SDL_DestroyRenderer);expect(bool(renderer),SDL_GetError());
        const ImageLoader resources(std::filesystem::u8path(argv[1]));const auto output=std::filesystem::u8path(argv[2]);std::filesystem::create_directories(output);
        auto actor=std::make_shared<ComboAnnouncements>();actor->enableBlink();Audio audio;EndlessHost host(renderer.get(),1,resources,EggRandom(381,762),2,actor);host.setAudio(&audio);
        host.handleEvent(key(SDLK_UNKNOWN),true);for(unsigned i=0;i<120;++i) { host.update(); }
        const auto capture=[&](const char* name) {
            SDL_RenderSetClipRect(renderer.get(),nullptr);SDL_SetRenderDrawColor(renderer.get(),24,28,32,255);SDL_RenderClear(renderer.get());const SDL_Rect clip{8,11,623,456};SDL_RenderSetClipRect(renderer.get(),&clip);
            const auto time=host.game().gameTime(),ticks=host.game().ticks();const auto random=host.randomState();const auto cells=host.game().field().grid.cells;host.draw();
            expect(time==host.game().gameTime() && ticks==host.game().ticks() && sameRandom(random,host.randomState()) && cells==host.game().field().grid.cells,"Thunderbolt Draw advanced gameplay or RNG");
            SDL_Rect after{};SDL_RenderGetClipRect(renderer.get(),&after);expect(SDL_RenderIsClipEnabled(renderer.get()) && after.x==clip.x && after.y==clip.y && after.w==clip.w && after.h==clip.h,"Thunderbolt Draw changed caller clip");
            std::vector<std::uint32_t> pixels(640*480);expect(SDL_RenderReadPixels(renderer.get(),nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),640*4)==0,SDL_GetError());
            auto* image=SDL_CreateRGBSurfaceWithFormatFrom(pixels.data(),640,480,32,640*4,SDL_PIXELFORMAT_ARGB8888);expect(image!=nullptr,SDL_GetError());
            const int result=SDL_SaveBMP(image,(output/name).u8string().c_str());SDL_FreeSurface(image);expect(result==0,SDL_GetError());return pixels;
        };
        for(unsigned i=0;i<9;++i) { realMatch(host); }
        expect(host.game().comboIndex()==-1 && host.game().bestCombo()==8 && host.game().score()==730 && audio.count("thunderbolt")==0,"Real nine-match combo wrapped incorrectly or triggered Thunderbolt before the announcement");
        for(unsigned i=0;i<49;++i) { host.update();expect(audio.count("xdynamitecombo")==0 && audio.count("thunderbolt")==0,"Highest announcement ignored native delay50"); }
        host.update();expect(audio.count("xdynamitecombo")==1 && actor->speaking(),"Highest announcement did not begin at delay50");
        capture("endless-thunderbolt-announcement.bmp");
        for(unsigned i=0;i<129;++i) { host.update();expect(audio.count("thunderbolt")==0,"Thunderbolt began before the 130-tick final speech finished"); }
        host.update();expect(!actor->speaking() && audio.count("thunderbolt")==0,"Thunderbolt began on speech completion rather than the following actor update");
        auto& game=host.game();game.shots().load({2,0});host.handleEvent(mouse(SDL_MOUSEBUTTONDOWN,550,30),true);host.handleEvent(mouse(SDL_MOUSEBUTTONUP,550,30),true);
        expect(game.shots().flights().size()==1,"Pre-flash live SDL projectile was not created");game.shots().load({3,7});
        const_cast<EggFlight&>(*game.shots().loaded()).placeLoaded(273.125f,440.75f);game.shots().loadedSparkForDraw()=1.25f;
        const auto before=game;auto expectedRandom=game.randomState();if(actor->blinkClock()==-50) { expectedRandom.fallback(); }
        const auto background=capture("endless-thunderbolt-before.bmp");host.update();
        expect(game.activeBombFlash() && game.bombFlash()->state().remaining==174 && game.shots().loaded()->type()==0 && game.shots().loaded()->bonus()==0 &&
            game.shots().loaded()->x()==273.125f && game.shots().loaded()->y()==440.75f && game.shots().loadedSpark()==1.25f &&
            audio.count("thunderbolt")==1 && sameRandom(expectedRandom,host.randomState()),"Actor N+131 did not create an in-place zero-RNG Thunderbolt before the same tick's flash Update1");
        const auto flashState=game.bombFlash()->state();const auto pausedRandom=host.randomState();host.handleEvent(key(SDLK_SPACE),true);
        for(unsigned i=0;i<15;++i) { host.update(); }
        expect(game.bombFlash()->state().remaining==flashState.remaining && sameRandom(pausedRandom,host.randomState()),"Manual pause advanced Sidebar/flash/RNG");host.handleEvent(key(SDLK_SPACE),true);
        host.setModalPaused(true);for(unsigned i=0;i<15;++i) { host.update(); }host.setModalPaused(false);
        expect(game.bombFlash()->state().remaining==flashState.remaining && sameRandom(pausedRandom,host.randomState()),"Owner modal advanced Sidebar/flash/RNG");
        host.handleEvent(key(SDLK_UNKNOWN),false);host.suspendInput();host.handleEvent(key(SDLK_UNKNOWN),true);
        expect(game.bombFlash()->state().remaining==flashState.remaining && audio.count("thunderbolt")==1,"Focus/capture cancellation restarted the effect");
        const auto bombs=capture("endless-thunderbolt-bomb.bmp");expect(bombs[250*640+450]==0xffffffffu,"Native flash bomb phase did not paint the game background white");
        const auto accepted=game.shots().acceptedClicks();host.handleEvent(mouse(SDL_MOUSEBUTTONDOWN,380,30),true);host.handleEvent(mouse(SDL_MOUSEBUTTONUP,380,30),true);
        expect(game.shots().acceptedClicks()==accepted && game.shots().flights().size()==1,"Flash click340 gate allowed a new shot");
        SDL_Event motion{};motion.type=SDL_MOUSEMOTION;motion.motion.windowID=1;motion.motion.x=540;motion.motion.y=110;host.handleEvent(motion,true);
        expect(game.aimAngle()==EggFlight::aimAngle(250,390,110),"Native flash blocked ordinary SDL aiming");
        for(unsigned tick=2;tick<=176;++tick) {
            host.update();expect(game.ticks()==before.ticks() && game.gameTime()==before.gameTime() && game.field().grid.cells==before.field().grid.cells &&
                game.shots().flights().front().egg.y()==before.shots().flights().front().egg.y(),"Flash advanced common gameplay before cleanup returned");
            if(tick==15) {
                const auto color=capture("endless-thunderbolt-bolt.bmp");expect(game.shots().loaded()->type()==3 && color[250*640+450]==background[250*640+450],"Native egg flash phase did not restore jungle background");
            }
        }
        expect(!game.activeBombFlash() && game.shots().loaded()->type()==0 && game.shots().loaded()->bonus()==0 && audio.count("thunderbolt")==1,"Cleanup176 lost the final bomb or repeated sound");
        host.update();expect(game.ticks()==before.ticks()+1 && game.shots().flights().front().egg.y()!=before.shots().flights().front().egg.y(),"Common game did not resume on update177");
        host.handleEvent(mouse(SDL_MOUSEBUTTONDOWN,400,30),true);host.handleEvent(mouse(SDL_MOUSEBUTTONUP,400,30),true);bool detonation=false;
        for(unsigned i=0;i<200 && !detonation;++i) { host.update();for(const auto& hit:game.impacts()) { if(hit.type==0 && hit.state==EggFlight::State::Detonated) { detonation=true; } } }
        expect(detonation && audio.count("thunderbolt")==1,"Final earned bomb did not really detonate");capture("endless-thunderbolt-detonation.bmp");
        std::cout<<"Endless real nine-combo SDL announcement, native Thunderbolt timing/Draw/freeze/input/pause and earned bomb passed\n";return 0;
    } catch(const std::exception& e) { std::cerr<<e.what()<<'\n';return 1; }
}
