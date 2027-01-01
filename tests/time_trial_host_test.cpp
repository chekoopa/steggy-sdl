#include "time_trial_host.h"
#include "time_trial_end_screen.h"
#include "inchy_announcer_state.h"
#include <algorithm>
#include <iostream>
#include <memory>
#include <stdexcept>

namespace {
void expect(bool v,const char* message) { if(!v) { throw std::runtime_error(message); } }
SDL_Event mouse(Uint32 type,SDL_Rect r) {
    SDL_Event e{};e.type=type;e.button.windowID=1;e.button.button=SDL_BUTTON_LEFT;e.button.clicks=1;
    e.button.x=r.x+r.w/2;e.button.y=r.y+r.h/2;return e;
}
SDL_Event key(SDL_Keycode k) { SDL_Event e{};e.type=SDL_KEYDOWN;e.key.windowID=1;e.key.keysym.sym=k;return e; }
bool sameRandom(EggRandom a,EggRandom b) {
    for(unsigned i=0;i<64;++i) { if(a.range(20)!=b.range(20) || a.fallback()!=b.fallback()) { return false; } }return true;
}
struct Audio : AudioSink {
    std::vector<std::string> sounds;std::vector<MusicCue> musicEvents;
    void sound(const char* name) override { sounds.emplace_back(name); }
    void music(MusicCue cue) override { musicEvents.push_back(cue); }
    unsigned count(const char* name) const { return unsigned(std::count(sounds.begin(),sounds.end(),name)); }
    unsigned count(MusicCue cue) const { return unsigned(std::count(musicEvents.begin(),musicEvents.end(),cue)); }
};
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
        EggRandom continued(71,91357);for(unsigned i=0;i<23;++i) { continued.range(20);continued.fallback(); }
        auto actor=std::make_shared<ComboAnnouncements>();actor->enableBlink();
        auto scores=HighScoreTable::defaults(HighScoreMode::TimeTrial);
        TimeTrialRuntime reference(2,continued);TimeTrialHost host(renderer.get(),1,resources,continued,2,actor,scores);
        ComboAnnouncements referenceActor=*actor;Audio audio;host.setAudio(&audio);
        expect(host.gameMode()==GameMode::TimeTrial && host.difficulty()==2 && !host.game().isTutorial() && host.game().rowsToGo()==30 &&
            sameRandom(host.randomState(),reference.randomState()),"Ordinary Time Trial host reseeded or selected the wrong native mode/difficulty");
        for(unsigned tick=0;tick<120;++tick) {
            referenceActor.update([](unsigned) {},[&] { return reference.visualRandom()->Next(); });reference.update();host.update();
            expect(sameRandom(host.randomState(),reference.randomState()) && host.game().field().grid.cells==reference.field().grid.cells &&
                actor->blinkClock()==referenceActor.blinkClock(),"Shared Sidebar did not consume the live MT before Time Trial Update");
        }
        expect(audio.musicEvents.empty(),"Host invented an Intro/GameStart music transition during construction");
        const auto focusTick=host.game().ticks();const auto focusRandom=host.randomState();const auto focusBlink=actor->blinkClock();
        host.handleEvent(key(SDLK_UNKNOWN),false);
        for(unsigned i=0;i<30;++i) { host.update(); }
        expect(host.game().ticks()==focusTick&&sameRandom(host.randomState(),focusRandom)&&actor->blinkClock()==focusBlink,"Unfocused ordinary host advanced field, Sidebar or MT");
        host.setModalPaused(true);host.setModalPaused(false);
        for(unsigned i=0;i<10;++i) { host.update(); }
        expect(host.game().ticks()==focusTick&&sameRandom(host.randomState(),focusRandom),"Closing modal without focus resumed ordinary host");
        host.handleEvent(key(SDLK_UNKNOWN),true);
        const auto capture=[&](const char* name) {
            SDL_RenderSetClipRect(renderer.get(),nullptr);SDL_SetRenderDrawColor(renderer.get(),24,28,32,255);SDL_RenderClear(renderer.get());
            const SDL_Rect incoming{8,11,623,456};SDL_RenderSetClipRect(renderer.get(),&incoming);
            const auto tick=host.game().ticks(),time=host.game().gameTime();const auto random=host.randomState();const auto cells=host.game().field().grid.cells;
            const int offset=host.results() ? host.results()->offset() : 0;host.draw();
            expect(host.game().ticks()==tick && host.game().gameTime()==time && sameRandom(host.randomState(),random) && host.game().field().grid.cells==cells &&
                (!host.results() || host.results()->offset()==offset),"Time Trial host Draw advanced game, results, grid or RNG");
            SDL_Rect after{};SDL_RenderGetClipRect(renderer.get(),&after);expect(SDL_RenderIsClipEnabled(renderer.get()) && after.x==incoming.x && after.y==incoming.y &&
                after.w==incoming.w && after.h==incoming.h,"Time Trial host Draw changed caller clip");
            std::vector<std::uint32_t> pixels(640*480);expect(SDL_RenderReadPixels(renderer.get(),nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),640*4)==0,SDL_GetError());
            auto* image=SDL_CreateRGBSurfaceWithFormatFrom(pixels.data(),640,480,32,640*4,SDL_PIXELFORMAT_ARGB8888);expect(image!=nullptr,SDL_GetError());
            const int result=SDL_SaveBMP(image,(output/name).u8string().c_str());SDL_FreeSurface(image);expect(result==0,SDL_GetError());
        };
        const auto press=[&](SDL_Rect r) { expect(host.handleEvent(mouse(SDL_MOUSEBUTTONDOWN,r),true),"Sidebar did not capture SDL down");
            expect(host.handleEvent(mouse(SDL_MOUSEBUTTONUP,r),true),"Sidebar did not consume captured SDL up"); };
        capture("time-trial-host-initial.bmp");expect(host.game().maximumRows()==30,"Native Rows-To-Go high-water count was not recorded by Draw");
        host.handleEvent(key(SDLK_SPACE),true);expect(host.paused() && host.game().paused(),"Native Space did not pause ordinary Time Trial");
        const auto pauseTick=host.game().ticks();const auto pauseRandom=host.randomState();const auto blink=actor->blinkClock();
        for(int tick=0;tick<30;++tick) { host.update(); }
        expect(host.game().ticks()==pauseTick && sameRandom(host.randomState(),pauseRandom) && actor->blinkClock()==blink,"Manual pause advanced game/Sidebar/MT");
        host.handleEvent(key(SDLK_ESCAPE),true);expect(!host.paused() && !host.takeExitRequest(),"Native Escape quit instead of toggling pause");
        host.handleEvent(key(SDLK_p),true);expect(host.paused(),"Native P did not pause");host.handleEvent(key(SDLK_p),true);
        host.handleEvent(key(SDLK_F5),true);host.handleEvent(key(SDLK_r),true);expect(!host.paused() && !host.takeNewGameRequest() && !host.takeSaveRequest(),"Diagnostic keyboard shortcuts leaked into ordinary native input");
        host.handleEvent(mouse(SDL_MOUSEBUTTONDOWN,{24,148,104,54}),true);host.suspendInput();host.handleEvent(mouse(SDL_MOUSEBUTTONUP,{24,148,104,54}),true);
        expect(!host.takeNewGameRequest(),"Suspended Sidebar retained a captured New Game");
        press({24,148,104,54});expect(host.takeNewGameRequest() && !host.takeNewGameRequest(),"New Game callback did not queue one owner request");
        press({26,414,97,31});expect(host.takeExitRequest() && !host.takeExitRequest(),"Exit callback did not queue one owner request");
        press({31,243,91,34});expect(host.takeOptionsRequest() && !host.takeOptionsRequest(),"Options callback did not queue one owner request");
        press({32,285,26,25});expect(host.takeSaveRequest() && !host.takeSaveRequest() && audio.count("whirleyhit")==0,
            "Time Trial Save did not queue exactly one owner slot request");
        host.setModalPaused(true);for(int tick=0;tick<20;++tick) { host.update(); }
        expect(host.paused() && host.game().ticks()==pauseTick && sameRandom(host.randomState(),pauseRandom),"Owner modal failed to freeze Time Trial");host.setModalPaused(false);
        // Continue with a small native grid fixture, never a manufactured win.
        auto& game=host.game();game.clearScriptedGrid();game.editField().grid.originY=31;game.editField().grid.lastRow=0;
        game.placeScriptedEgg({6,0},1);game.placeScriptedEgg({7,0},1);
        expect(game.shots().loaded() && game.shots().loaded()->type()==1 && !game.won(),"Native initial charge changed before the real-clear fixture");
        int pointer=-1;
        for(int x=100;x<=400;++x) {
            const auto candidate=EggFlight::launch(250,EggFlight::aimAngle(250,x,30),1);const auto landing=candidate.predictLanding(game.field().grid,game.field().width);
            if(!landing) { continue; }auto copy=game.field().grid;copy.cells[std::size_t(landing->column*100+landing->row)]=1;
            copy.lastRow=std::max(copy.lastRow,float(landing->row));if(resolveEggMatch(copy,*landing,1).matched.size()==3) { pointer=x;break; }
        }
        expect(pointer>=0,"No genuine clear trajectory for ordinary Time Trial");
        host.handleEvent(mouse(SDL_MOUSEBUTTONDOWN,{pointer+150,30,1,1}),true);host.handleEvent(mouse(SDL_MOUSEBUTTONUP,{pointer+150,30,1,1}),true);
        expect(game.shots().acceptedClicks()==1 && game.shots().flights().size()==1 && audio.count(MusicCue::TimeTrial)==1,"Real first shot did not launch/start native music");
        for(int tick=0;tick<200 && game.impacts().empty();++tick) { host.update(); }
        expect(game.impacts().size()==1 && game.impacts()[0].resolution.matched.size()==3 && !game.won() && audio.count("egglands")==1 &&
            audio.count("breakegg")==1 && audio.count("explosion")==1,"Real clear did not preserve native impact, SFX and delayed victory");
        host.update();expect(game.won() && game.winTicks()==0 && !host.results() && !host.takeResultsRequest() &&
            audio.count(MusicCue::TimeTrialWin)==1 && audio.count(MusicCue::GameOver)==0,"Victory frame used the wrong native clock or music");
        capture("time-trial-host-win.bmp");
        const auto finalTime=game.gameTime();
        for(unsigned tick=1;tick<350;++tick) {
            host.update();expect(game.winTicks()==tick && game.gameTime()==finalTime && !host.results() && !host.takeResultsRequest(),"Results appeared before native post-win tick350");
            if(tick==124) { expect(audio.count("inchypop")==0,"Win Inchy pop started early"); }
            if(tick==125) { expect(audio.count("inchypop")==1,"Win Inchy pop did not start at125"); }
            if(tick==174) { expect(audio.count("xgameover")==0,"Win Inchy voice started early"); }
            if(tick==175) { expect(audio.count("xgameover")==1,"Win Inchy voice did not start at175"); }
            if(tick==125 || tick==175) {
                const auto pop=audio.count("inchypop"),voice=audio.count("xgameover");
                const auto gates=game.scriptGates();auto blocked=gates;blocked.countdown336=1;game.setGates(blocked);
                for(unsigned frozen=0;frozen<4;++frozen) { host.update(); }
                expect(game.winTicks()==tick && audio.count("inchypop")==pop && audio.count("xgameover")==voice,
                    "Blocked runtime replayed its retained Inchy sound boundary");
                game.setGates(gates);
            }
        }
        host.update();expect(game.winTicks()==350 && host.resultsBegan() && host.results() && host.results()->offset()==-480 &&
            host.takeResultsRequest() && !host.takeResultsRequest(),"Native post-win350 did not create exactly one offscreen results object");
        const auto& stats=host.results()->stats();
        expect(stats.elapsedTicks==-std::int64_t(finalTime) && stats.broken==3 && stats.dropped==0 && stats.maxRows==30 && stats.difficulty==2,
            "Results did not use authoritative negative timer, actual match and drawn high-water rows");
        capture("time-trial-host-results-created.bmp");const auto resultsTick=game.ticks();
        host.handleEvent(key(SDLK_SPACE),true);expect(game.paused() && !host.paused(),"Manual results pause incorrectly stopped the whole host");
        host.update();expect(host.results()->offset()==-431 && game.ticks()==resultsTick && game.winTicks()==350,
            "First results slide did not begin at351, or frozen game clocks advanced");
        host.setModalPaused(true);const auto modalRandom=host.randomState();const int modalOffset=host.results()->offset();
        for(int tick=0;tick<30;++tick) { host.update(); }
        expect(host.paused() && host.results()->offset()==modalOffset && game.ticks()==resultsTick && sameRandom(host.randomState(),modalRandom),
            "Results modal did not freeze panel, game and shared MT");host.setModalPaused(false);
        for(int tick=0;tick<100 && host.results()->offset()!=0;++tick) { host.update(); }
        expect(host.results()->offset()==0 && game.ticks()==resultsTick && game.gameTime()==finalTime,"Results did not settle with manual pause while game stayed frozen");
        capture("time-trial-host-results.bmp");
        // 0x404615 draws results, then 0x404628 draws the persistent large
        // Inchy. Its opaque source pixels must survive above the final panel.
        std::vector<std::uint32_t> resultPixels(640*480);
        expect(SDL_RenderReadPixels(renderer.get(),nullptr,SDL_PIXELFORMAT_ARGB8888,resultPixels.data(),640*4)==0,SDL_GetError());
        const auto inchy=resources.load("images/inchy-large");unsigned opaqueBodyPixels=0;
        for(unsigned y=0;y<158;++y) { for(unsigned x=0;x<162;++x) {
            const auto color=inchy.pixels[std::size_t(y)*inchy.width+x];
            if((color>>24)!=255) { continue; }++opaqueBodyPixels;
            expect(resultPixels[std::size_t(y+60)*640+x+190]==color,"Results covered the native persistent Inchy body");
        } }
        expect(opaqueBodyPixels>1000,"Inchy body fixture did not check opaque source pixels");
        scores.entries[0].name="SDL RESULT";scores.entries[0].score=stats.score();host.setScores(scores);capture("time-trial-host-results-scores.bmp");
        press({32,285,26,25});expect(!host.takeSaveRequest() && audio.count("whirleyhit")==1,"Post-win Save did not remain a native error/no-op");
        const auto replayBounds=host.results()->replayBounds();
        host.handleEvent(mouse(SDL_MOUSEBUTTONDOWN,replayBounds),true);host.suspendInput();host.handleEvent(mouse(SDL_MOUSEBUTTONUP,replayBounds),true);
        expect(!host.takeReplayRequest(),"Results Replay survived capture cancellation");
        host.handleEvent(mouse(SDL_MOUSEBUTTONDOWN,replayBounds),true);expect(!host.takeReplayRequest(),"Replay fired on down");
        host.handleEvent(mouse(SDL_MOUSEBUTTONUP,replayBounds),true);
        expect(host.results() && host.takeReplayRequest() && !host.takeReplayRequest() && game.ticks()==resultsTick,
            "Replay callback destroyed the current game or did not queue exactly one owner request");
        const auto replayRandom=host.randomState();TimeTrialRuntime replayReference(2,replayRandom);
        TimeTrialHost replay(renderer.get(),1,resources,replayRandom,host.difficulty(),actor,scores);replay.setAudio(&audio);
        expect(!replay.game().won() && !replay.results() && replay.game().gameTime()==0 && replay.difficulty()==2 &&
            replay.game().field().grid.cells==replayReference.field().grid.cells && sameRandom(replay.randomState(),replayReference.randomState()),
            "Owner-created Replay did not initialize a fresh procedural game with continued RNG");
        expect(audio.count(MusicCue::GameStart)==0 && audio.count(MusicCue::GameOver)==0,"Host invented replay jingle or Stomped GameOver music");
        std::cout<<"Ordinary Time Trial host native input, shared MT, real clear, results timing and deferred replay passed\n";return 0;
    } catch(const std::exception& e) { std::cerr<<e.what()<<'\n';return 1; }
}
