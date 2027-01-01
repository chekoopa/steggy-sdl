#include "endless_host.h"
#include "endless_end_screen.h"
#include "inchy_announcer_state.h"
#include "audio_sink.h"
#include <algorithm>
#include <iostream>
#include <memory>
#include <stdexcept>

namespace {
void expect(bool v,const char* text) { if(!v) { throw std::runtime_error(text); } }
SDL_Event mouse(Uint32 type,SDL_Rect r) { SDL_Event e{};e.type=type;e.button.windowID=1;e.button.button=SDL_BUTTON_LEFT;e.button.clicks=1;e.button.x=r.x+r.w/2;e.button.y=r.y+r.h/2;return e; }
SDL_Event key(SDL_Keycode k) { SDL_Event e{};e.type=SDL_KEYDOWN;e.key.windowID=1;e.key.keysym.sym=k;return e; }
bool sameRandom(EggRandom a,EggRandom b) { for(unsigned i=0;i<64;++i) { if(a.range(20)!=b.range(20) || a.fallback()!=b.fallback()) { return false; } }return true; }
struct Audio : AudioSink {
    std::vector<std::string> sounds;std::vector<MusicCue> musicEvents;
    std::vector<std::pair<SoundLoop,bool>> loops;
    void sound(const char* name) override { sounds.emplace_back(name); }
    void music(MusicCue cue) override { musicEvents.push_back(cue); }
    void loop(SoundLoop which,bool active) override { loops.emplace_back(which,active); }
    bool active(SoundLoop which) const { for(auto i=loops.rbegin();i!=loops.rend();++i) { if(i->first==which) { return i->second; } }return false; }
    unsigned count(const char* name) const { return unsigned(std::count(sounds.begin(),sounds.end(),name)); }
    unsigned count(MusicCue cue) const { return unsigned(std::count(musicEvents.begin(),musicEvents.end(),cue)); }
};
int matchPointer(EndlessRuntime& game,bool baby) {
    game.clearScriptedGrid();game.editField().grid.lastRow=5;game.editField().grid.originY=-11;game.editField().descent.setRate(0);
    game.editField().hatchMarks={};game.editField().grid.serializedTail[23]=0;game.editMotion().setReady(true);game.editKroney().setDuration(100000);
    game.placeScriptedEgg({0,0},3);game.placeScriptedEgg({4,0},2);game.placeScriptedEgg({5,0},2);if(baby) { game.setScriptedHatch({4,0},100000000); }
    game.shots().load({2,0}); // Retain accepted-click/music state.
    for(int x=100;x<=400;++x) {
        const auto candidate=EggFlight::launch(250,EggFlight::aimAngle(250,x,30),2);const auto landing=candidate.predictLanding(game.field().grid,game.field().width);
        if(!landing) { continue; }auto grid=game.field().grid;grid.cells[std::size_t(landing->column*100+landing->row)]=2;
        grid.lastRow=std::max(grid.lastRow,float(landing->row));const auto result=resolveEggMatch(grid,*landing,2);
        if(result.matched.size()==3 && result.detached.empty()) { return x; }
    }
    throw std::runtime_error("No real Endless host match trajectory");
}
}
int main(int argc,char** argv) {
    try {
        expect(argc==3,"Expected original data directory and output directory");SDL_SetMainReady();expect(SDL_Init(0)==0,SDL_GetError());
        struct Quit { ~Quit() { SDL_Quit(); } } quit;
        std::unique_ptr<SDL_Surface,decltype(&SDL_FreeSurface)> surface(SDL_CreateRGBSurfaceWithFormat(0,640,480,32,SDL_PIXELFORMAT_ARGB8888),SDL_FreeSurface);
        expect(bool(surface),SDL_GetError());std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)> renderer(SDL_CreateSoftwareRenderer(surface.get()),SDL_DestroyRenderer);
        expect(bool(renderer),SDL_GetError());const ImageLoader resources(std::filesystem::u8path(argv[1]));
        const auto output=std::filesystem::u8path(argv[2]);std::filesystem::create_directories(output);
        EggRandom continued(51,31671);for(unsigned i=0;i<23;++i) { continued.range(20);continued.fallback(); }
        auto actor=std::make_shared<ComboAnnouncements>();actor->enableBlink();auto scores=HighScoreTable::defaults(HighScoreMode::Endless);
        Audio audio;EndlessRuntime reference(2,continued,false);EndlessHost host(renderer.get(),1,resources,continued,2,actor,scores);ComboAnnouncements expectedActor=*actor;host.setAudio(&audio);
        expect(host.gameMode()==GameMode::Endless && host.difficulty()==2 && !host.game().isTutorial() && sameRandom(host.randomState(),reference.randomState()),"Endless host reseeded or selected the wrong mode/difficulty");
        for(unsigned i=0;i<120;++i) {
            expectedActor.update([](unsigned) {},[&] { return reference.visualRandom()->Next(); });reference.update();host.update();
            expect(sameRandom(host.randomState(),reference.randomState()) && host.game().field().grid.cells==reference.field().grid.cells &&
                actor->blinkClock()==expectedActor.blinkClock(),"Shared Sidebar did not consume live MT before Endless Update");
        }
        expect(audio.musicEvents.empty(),"Host invented constructor Intro/GameStart music");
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
            const int recoil=host.game().recoilY(),offset=host.results()?host.results()->offset():0;host.draw();
            expect(host.game().ticks()==tick && host.game().gameTime()==time && sameRandom(host.randomState(),random) && host.game().field().grid.cells==cells &&
                (!host.results() || host.results()->offset()==offset),"Host Draw advanced simulation, results, grid or RNG");
            expect(host.game().recoilY()==(host.game().motion().phase()==EndlessMotion::Phase::GameOver?recoil/2:recoil),"Native Draw recoil did not halve exactly once");
            SDL_Rect after{};SDL_RenderGetClipRect(renderer.get(),&after);expect(SDL_RenderIsClipEnabled(renderer.get()) && after.x==incoming.x && after.y==incoming.y &&
                after.w==incoming.w && after.h==incoming.h,"Host Draw changed caller clip");
            std::vector<std::uint32_t> pixels(640*480);expect(SDL_RenderReadPixels(renderer.get(),nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),640*4)==0,SDL_GetError());
            auto* image=SDL_CreateRGBSurfaceWithFormatFrom(pixels.data(),640,480,32,640*4,SDL_PIXELFORMAT_ARGB8888);expect(image!=nullptr,SDL_GetError());
            const int result=SDL_SaveBMP(image,(output/name).u8string().c_str());SDL_FreeSurface(image);expect(result==0,SDL_GetError());
        };
        const auto press=[&](SDL_Rect r) { expect(host.handleEvent(mouse(SDL_MOUSEBUTTONDOWN,r),true),"Sidebar did not capture down");expect(host.handleEvent(mouse(SDL_MOUSEBUTTONUP,r),true),"Sidebar did not consume up"); };
        capture("endless-host-initial.bmp");
        host.handleEvent(key(SDLK_SPACE),true);expect(host.paused() && host.game().paused(),"Native Space did not pause Endless");
        const auto pauseTick=host.game().ticks();const auto pauseRandom=host.randomState();const auto blink=actor->blinkClock();
        for(unsigned i=0;i<30;++i) { host.update(); }
        expect(host.game().ticks()==pauseTick && sameRandom(host.randomState(),pauseRandom) && actor->blinkClock()==blink,"Manual pause advanced game/Sidebar/MT");
        host.handleEvent(key(SDLK_ESCAPE),true);expect(!host.paused() && !host.takeExitRequest(),"Native Escape quit instead of toggling pause");
        host.handleEvent(key(SDLK_p),true);expect(host.paused(),"Native P did not pause");host.handleEvent(key(SDLK_p),true);
        host.handleEvent(mouse(SDL_MOUSEBUTTONDOWN,{24,148,104,54}),true);host.suspendInput();host.handleEvent(mouse(SDL_MOUSEBUTTONUP,{24,148,104,54}),true);
        expect(!host.takeNewGameRequest(),"Suspended Sidebar retained captured New Game");
        host.handleEvent(mouse(SDL_MOUSEBUTTONDOWN,{24,148,104,54}),true);host.handleEvent(mouse(SDL_MOUSEBUTTONUP,{24,148,104,54}),false);
        host.handleEvent(mouse(SDL_MOUSEBUTTONUP,{24,148,104,54}),true);expect(!host.takeNewGameRequest(),"Focus loss retained captured New Game");
        press({24,148,104,54});expect(host.takeNewGameRequest() && !host.takeNewGameRequest(),"New Game did not queue one owner request");
        press({26,414,97,31});expect(host.takeExitRequest() && !host.takeExitRequest(),"Exit did not queue one owner request");
        press({31,243,91,34});expect(host.takeOptionsRequest() && !host.takeOptionsRequest(),"Options did not queue one owner request");
        const auto accepted=host.game().shots().acceptedClicks();host.handleEvent(mouse(SDL_MOUSEBUTTONDOWN,{32,285,26,25}),true);host.handleEvent(mouse(SDL_MOUSEBUTTONUP,{32,285,26,25}),true);
        host.handleEvent(key(SDLK_F5),true);host.handleEvent(key(SDLK_r),true);
        expect(host.game().shots().acceptedClicks()==accepted && !host.takeNewGameRequest() && !host.takeExitRequest() && !host.takeOptionsRequest() &&
            !host.takeReplayRequest() && host.takeSaveRequest() && !host.takeSaveRequest(),"Save did not queue exactly one request or diagnostic input became another owner command");
        host.setModalPaused(true);for(unsigned i=0;i<30;++i) { host.update(); }
        expect(host.paused() && host.game().ticks()==pauseTick && sameRandom(host.randomState(),pauseRandom),"Owner modal advanced Endless/MT");host.setModalPaused(false);
        for(unsigned shot=0;shot<3;++shot) {
            const int pointer=matchPointer(host.game(),shot==2);
            host.handleEvent(mouse(SDL_MOUSEBUTTONDOWN,{pointer+150,30,1,1}),true);host.handleEvent(mouse(SDL_MOUSEBUTTONUP,{pointer+150,30,1,1}),true);
            for(unsigned tick=0;tick<200;++tick) { host.update();if(!host.game().impacts().empty()) { break; } }
            expect(host.game().impacts().size()==1 && host.game().impacts().front().resolution.matched.size()==3,"Host did not resolve a real three-egg match");
        }
        expect(host.game().score()==370 && host.game().comboIndex()==2 && host.game().babiesHatched()==1 &&
            audio.count(MusicCue::Endless)==1 && audio.count("rubbershot")==3 && audio.count("xcombo")==0,"Real combo/baby score, first-shot music or delayed Sidebar announcement differs");
        capture("endless-host-combo.bmp");for(unsigned i=0;i<49;++i) { host.update(); }
        expect(audio.count("xcombo")==0,"Sidebar combo spoke before native delay50");host.update();expect(audio.count("xcombo")==1,"Sidebar combo did not speak once at delay50");
        capture("endless-host-sidebar-combo.bmp");
        // A genuine danger countdown reaches crushing and strict Y>496;
        // neither the phase nor its post-loss controller is forced.
        auto& game=host.game();game.clearScriptedGrid();game.editField().grid.lastRow=0;game.editField().grid.originY=400;game.editField().descent.setRate(0);
        game.placeScriptedEgg({4,0},2);
        for(unsigned tick=1;tick<=325;++tick) { host.update();expect(game.motion().phase()==EndlessMotion::Phase::Playing && game.dangerTicks()==tick,"Natural loss started before strict danger>325"); }
        host.update();expect(game.motion().phase()==EndlessMotion::Phase::Crushing && audio.count(MusicCue::GameOver)==0,"Crushing phase incorrectly started GameOver music");
        capture("endless-host-crushing.bmp");
        for(unsigned tick=0;tick<10 && game.motion().phase()!=EndlessMotion::Phase::GameOver;++tick) { host.update(); }
        expect(game.motion().phase()==EndlessMotion::Phase::GameOver && game.field().grid.originY==496 && game.gameOverTicks()==0 &&
            audio.count(MusicCue::GameOver)==1 && audio.count("footlands")==1 && !host.results() && !host.takeResultsRequest(),"Natural strict-bottom GameOver did not start its native controller/music exactly once");
        capture("endless-host-gameover.bmp");const auto finalTime=game.gameTime();
        for(unsigned tick=1;tick<350;++tick) {
            host.update();expect(game.gameOverTicks()==tick && game.gameTime()==finalTime && !host.results() && !host.takeResultsRequest(),"Endless results appeared before post-GameOver350");
            if(tick==124) { expect(audio.count("inchypop")==0,"Loss Inchy pop started early"); }
            if(tick==125) { expect(audio.count("inchypop")==1,"Loss Inchy pop did not start at125"); }
            if(tick==174) { expect(audio.count("xgameover")==0,"Loss Inchy voice started early"); }
            if(tick==175) { expect(audio.count("xgameover")==1,"Loss Inchy voice did not start at175");capture("endless-host-inchy.bmp"); }
        }
        host.update();expect(game.gameOverTicks()==350 && host.resultsBegan() && host.results()->offset()==-480 && host.takeResultsRequest() &&
            !host.takeResultsRequest(),"Post-GameOver350 did not create one offscreen results object");
        const auto& stats=host.results()->stats();expect(stats.time==finalTime && stats.babies==1 && stats.whirleys==0 && stats.score==370 && stats.combo==2 &&
            stats.rankIndex==std::optional<std::size_t>{std::size_t(game.scoreRank())},"Endless results lost authoritative time/baby/bird/score/combo/storedrank");
        capture("endless-host-results-created.bmp");const auto resultsTick=game.ticks();
        host.handleEvent(key(SDLK_SPACE),true);expect(game.paused() && !host.paused(),"Manual results pause incorrectly stopped the whole host");host.update();
        expect(host.results()->offset()==-431 && game.ticks()==resultsTick && game.gameOverTicks()==350,"First results slide did not begin at351 or game clocks advanced");
        host.setModalPaused(true);const int offset=host.results()->offset();const auto modalRandom=host.randomState();
        for(unsigned tick=0;tick<30;++tick) { host.update(); }
        expect(host.paused() && host.results()->offset()==offset && sameRandom(host.randomState(),modalRandom),"Results modal advanced panel/Sidebar/MT");host.setModalPaused(false);
        for(unsigned tick=0;tick<100 && host.results()->offset()!=0;++tick) { host.update(); }
        expect(host.results()->offset()==0 && game.ticks()==resultsTick && game.gameTime()==finalTime,"Results did not settle with manual pause and frozen game");
        for(unsigned draw=0;draw<8 && game.recoilY()!=0;++draw) { host.draw(); }
        capture("endless-host-results.bmp");
        std::vector<std::uint32_t> pixels(640*480);expect(SDL_RenderReadPixels(renderer.get(),nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),640*4)==0,SDL_GetError());
        const auto inchy=resources.load("images/inchy-large");unsigned opaque=0;
        for(unsigned y=0;y<158;++y) { for(unsigned x=0;x<162;++x) {
            const auto color=inchy.pixels[std::size_t(y)*inchy.width+x];if((color>>24)!=255) { continue; }++opaque;
            expect(pixels[std::size_t(y+60)*640+x+190]==color,"Endless results panel covered the persistent native Inchy body");
        } }
        expect(opaque>1000,"Persistent Inchy layer test did not inspect real opaque source pixels");
        scores.entries[0].name="SDL ENDLESS";scores.entries[0].score=stats.score;host.setScores(scores);capture("endless-host-results-scores.bmp");
        const auto replayBounds=host.results()->replayBounds();host.handleEvent(mouse(SDL_MOUSEBUTTONDOWN,replayBounds),true);host.suspendInput();
        host.handleEvent(mouse(SDL_MOUSEBUTTONUP,replayBounds),true);expect(!host.takeReplayRequest(),"Replay survived capture cancellation");
        host.handleEvent(mouse(SDL_MOUSEBUTTONDOWN,replayBounds),true);expect(!host.takeReplayRequest(),"Replay fired on down");
        host.handleEvent(mouse(SDL_MOUSEBUTTONUP,replayBounds),true);expect(host.results() && host.takeReplayRequest() && !host.takeReplayRequest() &&
            game.ticks()==resultsTick,"Replay callback destroyed the current game or did not queue one owner request");
        const auto replayRandom=host.randomState();EndlessRuntime replayReference(2,replayRandom,false);
        EndlessHost replay(renderer.get(),1,resources,replayRandom,host.difficulty(),actor,scores);replay.setAudio(&audio);
        expect(!replay.results() && replay.game().score()==0 && replay.game().comboIndex()==-1 && replay.game().gameTime()==0 && !replay.game().started() &&
            replay.game().field().grid.cells==replayReference.field().grid.cells && sameRandom(replay.randomState(),replayReference.randomState()),"Fresh Replay did not continue app RNG into a new native Endless game");
        expect(audio.count(MusicCue::GameStart)==0,"Host invented constructor/Replay GameStart music");
        Audio loopAudio,replacement;
        {
            EndlessHost loops(renderer.get(),1,resources,EggRandom(19,751),2);loops.setAudio(&loopAudio);loops.handleEvent(key(SDLK_UNKNOWN),true);
            loops.game().editKroney().setDuration(4);for(unsigned i=0;i<49;++i) { loops.update(); }
            expect(loopAudio.active(SoundLoop::TickTock),"Host did not forward unstarted Kroney TickTock");
            const auto time=loops.game().ticks();const auto rng=loops.randomState();loops.setModalPaused(true);
            expect(!loopAudio.active(SoundLoop::TickTock),"Owner modal did not silence host loops");loops.update();
            expect(loops.game().ticks()==time && sameRandom(loops.randomState(),rng),"Modal loop suppression advanced game/MT");
            loops.setModalPaused(false);expect(loopAudio.active(SoundLoop::TickTock),"Closing owner modal lost native loop state");
            loops.handleEvent(key(SDLK_UNKNOWN),false);expect(!loopAudio.active(SoundLoop::TickTock),"Focus loss leaked host loops");
            loops.handleEvent(key(SDLK_UNKNOWN),true);expect(loopAudio.active(SoundLoop::TickTock),"Focus regain did not restore host loops");
            loops.suspendInput();expect(!loopAudio.active(SoundLoop::TickTock),"Capture suspension leaked loops");loops.handleEvent(key(SDLK_UNKNOWN),true);
            loops.handleEvent(key(SDLK_SPACE),true);expect(!loopAudio.active(SoundLoop::TickTock),"Manual pause did not silence host loops");
            loops.handleEvent(key(SDLK_SPACE),true);expect(loopAudio.active(SoundLoop::TickTock),"Manual unpause lost native loop state");
            loops.setAudio(&replacement);expect(!loopAudio.active(SoundLoop::TickTock) && replacement.active(SoundLoop::TickTock) && replacement.sounds.empty(),"Host sink replacement leaked old audio or replayed one-shots");
            loops.handleEvent(mouse(SDL_MOUSEBUTTONDOWN,{24,148,104,54}),true);loops.handleEvent(mouse(SDL_MOUSEBUTTONUP,{24,148,104,54}),true);
            expect(loops.takeNewGameRequest() && !replacement.active(SoundLoop::TickTock),"Pending owner request did not silence native loops");
            loops.handleEvent(key(SDLK_UNKNOWN),true);expect(replacement.active(SoundLoop::TickTock),"Canceled owner request failed to restore loops");
            expect(loops.game().ticks()==time && sameRandom(loops.randomState(),rng),"Host audio-only lifecycle changed simulation/RNG");
        }
        expect(!replacement.active(SoundLoop::TickTock) && !replacement.active(SoundLoop::Grind),"Host destruction leaked bound loops");
        std::cout<<"Endless host native input, shared MT, real combo/baby, natural loss, Inchy/results clocks, modal/input cancellation and fresh Replay passed\n";return 0;
    } catch(const std::exception& e) { std::cerr<<e.what()<<'\n';return 1; }
}
