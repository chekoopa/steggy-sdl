#include "fossil_host.h"
#include "fossil_end_screen.h"
#include "fossil_fragment.h"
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
bool sameRandom(EggRandom a,EggRandom b) { for(unsigned i=0;i<64;++i) { if(a.range(20)!=b.range(20)||a.fallback()!=b.fallback()) { return false; } }return true; }
struct Audio : AudioSink {
    std::vector<std::string> sounds;std::vector<MusicCue> musicEvents;
    void sound(const char* name) override { sounds.emplace_back(name); }void music(MusicCue cue) override { musicEvents.push_back(cue); }
    unsigned count(const char* name) const { return unsigned(std::count(sounds.begin(),sounds.end(),name)); }
    unsigned count(MusicCue cue) const { return unsigned(std::count(musicEvents.begin(),musicEvents.end(),cue)); }
};
void press(FossilHost& host,SDL_Rect r) { expect(host.handleEvent(mouse(SDL_MOUSEBUTTONDOWN,r),true),"Fossil control did not capture SDL down");expect(host.handleEvent(mouse(SDL_MOUSEBUTTONUP,r),true),"Fossil control did not consume captured SDL up"); }
int prepare(FossilRuntime& game,bool baby=false,bool fragment=false) {
    game.clearScriptedGrid();auto& grid=game.editField().grid;grid.originY=-20;grid.lastRow=fragment?2.f:0.f;grid.serializedTail[23]=0;
    game.placeScriptedEgg({0,0},3);game.placeScriptedEgg({4,0},1);game.placeScriptedEgg({5,0},1);
    if(baby) { game.setScriptedHatch({4,0},100000000); }if(fragment) { grid.cells[301]=50;grid.cells[302]=51; }
    game.setScriptedReady(true);game.setGates({});game.editKroney().setDuration(100000);game.editMotion().setImpulse(0);game.shots().load({1,0});
    for(int x=100;x<=400;++x) {
        const auto p=EggFlight::launch(250,EggFlight::aimAngle(250,x,30),1).predictLanding(grid,game.field().config.width);if(!p) { continue; }auto copy=grid;
        copy.cells[std::size_t(p->column*100+p->row)]=1;copy.lastRow=std::max(copy.lastRow,float(p->row));const auto r=resolveEggMatch(copy,*p,1);
        if(r.matched.size()==3&&r.detached.size()==unsigned(fragment?2:0)) { return x; }
    }throw std::runtime_error("No actual Fossil host match trajectory");
}
void fire(FossilHost& host,bool baby=false,bool fragment=false) {
    const int x=prepare(host.game(),baby,fragment);press(host,{x+150,30,1,1});
    for(unsigned i=0;i<200;++i) { host.update();if(!host.game().impacts().empty()) { break; } }
    expect(host.game().impacts().size()==1&&host.game().impacts().front().resolution.matched.size()==3&&host.game().impacts().front().resolution.detached.size()==unsigned(fragment?2:0),"Actual Host projectile did not match its field fixture");
}
void capture(SDL_Renderer* renderer,FossilHost& host,const std::filesystem::path& output,const std::string& name) {
    SDL_RenderSetClipRect(renderer,nullptr);SDL_SetRenderDrawColor(renderer,24,28,32,255);SDL_RenderClear(renderer);const SDL_Rect clip{8,11,623,456};SDL_RenderSetClipRect(renderer,&clip);
    auto expected=host.randomState();if(!host.session().museum()&&((host.game().bonusMask()&0x70u)||host.game().grindLoopDesired())) { expected.fallback();expected.fallback(); }
    const auto tick=host.game().ticks(),time=host.game().gameTime();const auto cells=host.game().field().grid.cells;const int offset=host.results()?host.results()->offset():0;host.draw();
    expect(host.game().ticks()==tick&&host.game().gameTime()==time&&host.game().field().grid.cells==cells&&sameRandom(expected,host.randomState())&&(!host.results()||host.results()->offset()==offset),"Fossil Host Draw changed simulation, panel or exact shake RNG budget");
    SDL_Rect after{};SDL_RenderGetClipRect(renderer,&after);expect(SDL_RenderIsClipEnabled(renderer)&&after.x==clip.x&&after.y==clip.y&&after.w==clip.w&&after.h==clip.h,"Fossil Host Draw lost caller clip");
    std::vector<std::uint32_t> pixels(640*480);expect(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),640*4)==0,SDL_GetError());
    auto* image=SDL_CreateRGBSurfaceWithFormatFrom(pixels.data(),640,480,32,640*4,SDL_PIXELFORMAT_ARGB8888);expect(image!=nullptr,SDL_GetError());
    const auto result=SDL_SaveBMP(image,(output/name).u8string().c_str());SDL_FreeSurface(image);expect(result==0,SDL_GetError());
}
void controls(FossilHost& host,const std::shared_ptr<ComboAnnouncements>& actor) {
    const auto tick=host.game().ticks();const auto random=host.randomState();const auto blink=actor->blinkClock();
    for(const auto symbol:{SDLK_SPACE,SDLK_ESCAPE,SDLK_p}) { host.handleEvent(key(symbol),true);expect(host.paused()&&host.game().paused(),"Native Fossil keyboard did not toggle pause");
        for(unsigned i=0;i<5;++i) { host.update(); }expect(host.game().ticks()==tick&&sameRandom(random,host.randomState())&&actor->blinkClock()==blink,"Manual pause advanced Fossil/Sidebar/MT");host.handleEvent(key(symbol),true); }
    expect(!host.takeExitRequest(),"Native Escape incorrectly quit Fossil");
    host.handleEvent(mouse(SDL_MOUSEBUTTONDOWN,{24,148,104,54}),true);host.suspendInput();host.handleEvent(mouse(SDL_MOUSEBUTTONUP,{24,148,104,54}),true);
    expect(!host.takeNewGameRequest(),"Suspended input retained New Game capture");
    press(host,{24,148,104,54});expect(host.takeNewGameRequest()&&!host.takeNewGameRequest(),"New Game did not queue one owner request");
    press(host,{26,414,97,31});expect(host.takeExitRequest()&&!host.takeExitRequest(),"Exit did not queue one owner request");
    press(host,{31,243,91,34});expect(host.takeOptionsRequest()&&!host.takeOptionsRequest(),"Options did not queue one owner request");
    host.setModalPaused(true);for(unsigned i=0;i<20;++i) { host.update(); }
    expect(host.paused()&&host.game().ticks()==tick&&sameRandom(random,host.randomState()),"Owner modal advanced Fossil clocks/RNG");host.setModalPaused(false);
    host.handleEvent(key(SDLK_m),true);expect(host.session().museum()&&!host.session().museum()->revealing(),"Native M did not create actual manual Museum");
    const auto museumTick=host.session().museum()->ticks();const auto gameTick=host.game().ticks();const auto generation=host.session().roundGeneration();
    for(unsigned i=0;i<10;++i) { host.update(); }expect(host.game().ticks()==gameTick&&host.session().museum()->ticks()==museumTick+10,"Manual Museum did not animate independently of frozen gameplay");
    host.handleEvent(key(SDLK_SPACE),true);const auto page=host.session().museum()->page();const auto alpha=host.session().museum()->revealAlpha();const auto clock=actor->blinkClock();
    host.handleEvent(mouse(SDL_MOUSEBUTTONDOWN,{591,417,49,49}),true);for(unsigned i=0;i<3;++i) { host.update(); }host.handleEvent(mouse(SDL_MOUSEBUTTONUP,{591,417,49,49}),true);
    expect(host.game().paused()&&host.game().ticks()==gameTick&&host.session().museum()->page()==page+12&&host.session().museum()->revealAlpha()==alpha&&actor->blinkClock()==clock,"Paused Museum did not keep native held arrows live while freezing game/Sidebar/reveal");host.handleEvent(key(SDLK_SPACE),true);
    host.setModalPaused(true);const auto stopped=host.session().museum()->ticks();for(unsigned i=0;i<10;++i) { host.update(); }
    expect(host.session().museum()->ticks()==stopped&&host.game().ticks()==gameTick,"Owner modal failed to freeze actual Museum");host.setModalPaused(false);
    press(host,{98,390,25,24});expect(host.session().museum()!=nullptr,"Museum controller was destroyed inside its callback");host.update();
    expect(!host.session().museum()&&host.game().ticks()==gameTick+1&&host.session().roundGeneration()==generation,"Manual Museum close failed to resume same game without advancing campaign");
}
void ordinary(SDL_Renderer* renderer,const ImageLoader& resources,const std::filesystem::path& output,FossilMode mode) {
    EggRandom continued(51,31671);for(unsigned i=0;i<23;++i) { continued.range(20);continued.fallback(); }
    const auto config=initialFossilRound(mode);const auto mask=loadFossilFragmentImages(resources,config).footprint;auto actor=std::make_shared<ComboAnnouncements>();actor->enableBlink();
    auto scores=HighScoreTable::defaults(HighScoreMode::Fossil);Audio audio;FossilRuntime reference(config,mask,continued,false);FossilHost host(renderer,1,resources,continued,mode,actor,scores);ComboAnnouncements expectedActor=*actor;host.setAudio(&audio);host.handleEvent(key(SDLK_UNKNOWN),true);
    expect(host.mode()==mode&&host.difficulty()==2&&host.game().field().config.mode==mode&&!host.game().isTutorial()&&sameRandom(host.randomState(),reference.randomState()),"Fossil Host reseeded or chose wrong native rule/difficulty");
    for(unsigned i=0;i<120;++i) { expectedActor.update([](unsigned) {},[&] { return reference.visualRandom()->Next(); });reference.update();host.update();
        expect(sameRandom(host.randomState(),reference.randomState())&&host.game().field().grid.cells==reference.field().grid.cells&&actor->blinkClock()==expectedActor.blinkClock(),"Shared Sidebar failed to update from live MT before Fossil"); }
    expect(audio.musicEvents.empty(),"Fossil Host invented constructor music");controls(host,actor);const auto name=mode==FossilMode::Strategic?"strategic":"panic";
    for(unsigned i=0;i<3;++i) { fire(host,i==2); }expect(host.game().score()==370&&host.game().bestCombo()==2&&host.game().babiesHatched()==1,"Actual Host matches lost combo/baby score");
    fire(host,false,true);for(unsigned i=0;i<800&&!host.session().museum();++i) { host.update(); }
    expect(host.session().museum()&&host.session().museum()->revealing()&&host.game().collectionTicks()==400&&host.game().score()==1470,"Actual Host fragment did not collect and open Museum");capture(renderer,host,output,std::string(name)+"-automatic-museum.bmp");
    const auto generation=host.session().roundGeneration();press(host,{98,390,25,24});host.update();for(unsigned i=0;i<2000&&host.session().roundGeneration()==generation;++i) { host.update(); }
    expect(!host.session().museum()&&host.session().roundGeneration()==generation+1&&host.game().field().config.part==2&&host.game().score()==1470&&host.game().fragmentOrdinal()==2&&host.game().fossilsAssembled()==0,"Automatic Museum close lost authoritative next part/statistics/score");
    auto& game=host.game();game.clearScriptedGrid();game.editField().grid.originY=412;game.editField().grid.lastRow=0;game.placeScriptedEgg({0,0},3);game.setScriptedReady(true);
    for(unsigned i=1;i<=325;++i) { host.update();expect(!game.lost()&&game.dangerTicks()==i,"Fossil loss preceded strict danger326"); }host.update();expect(game.phase()==FossilRuntime::Phase::Crushing,"Natural Fossil danger did not begin crushing");
    for(unsigned i=0;i<10&&game.phase()!=FossilRuntime::Phase::GameOver;++i) { host.update(); }
    expect(game.phase()==FossilRuntime::Phase::GameOver&&game.field().grid.originY==496&&host.gameOverTicks()==0&&!host.results(),"Natural Fossil crush failed strict bottom/GameOver birth");capture(renderer,host,output,std::string(name)+"-gameover.bmp");
    const auto finalTime=game.gameTime();const auto pop=audio.count("inchypop"),voice=audio.count("xgameover");
    for(unsigned tick=1;tick<350;++tick) { host.update();expect(host.gameOverTicks()==tick&&!host.results()&&!host.takeResultsRequest(),"Fossil results appeared before post-loss350");
        if(tick==124) { expect(audio.count("inchypop")==pop,"Fossil Inchy pop started early"); }if(tick==125) { expect(audio.count("inchypop")==pop+1,"Fossil Inchy pop missed125"); }
        if(tick==174) { expect(audio.count("xgameover")==voice,"Fossil Inchy voice started early"); }if(tick==175) { expect(audio.count("xgameover")==voice+1,"Fossil Inchy voice missed175"); } }
    host.update();expect(host.gameOverTicks()==350&&host.results()&&host.resultsBegan()&&host.results()->offset()==-480&&host.takeResultsRequest()&&!host.takeResultsRequest(),"Fossil350 did not create one deferred results object");
    const auto& stats=host.results()->stats();expect(stats.time==finalTime&&stats.babies==1&&stats.assembled==0&&stats.combo==3&&stats.score==1470&&stats.rankIndex==std::optional<std::size_t>{std::size_t(game.scoreRank())},"Fossil results discarded native live statistics/stored rank");
    const auto frozen=game.ticks();host.handleEvent(key(SDLK_SPACE),true);host.update();expect(game.paused()&&!host.paused()&&host.results()->offset()==-431&&game.ticks()==frozen,"Native results easing did not precede manual pause");
    host.handleEvent(key(SDLK_m),true);expect(host.session().museum()&&!host.session().museum()->revealing(),"Native results did not allow manual Museum");
    const int behind=host.results()->offset();host.update();expect(host.results()->offset()>behind&&game.ticks()==frozen,"Result easing stopped behind manually opened Museum");
    press(host,{98,390,25,24});host.update();expect(!host.session().museum()&&host.results(),"Closing results Museum lost the existing results controller");
    host.setModalPaused(true);const auto random=host.randomState();const int offset=host.results()->offset();for(unsigned i=0;i<20;++i) { host.update(); }
    expect(host.results()->offset()==offset&&game.ticks()==frozen&&sameRandom(random,host.randomState()),"Results modal advanced panel/game/MT");host.setModalPaused(false);
    for(unsigned i=0;i<100&&host.results()->offset()!=0;++i) { host.update(); }expect(host.results()->offset()==0&&game.ticks()==frozen,"Fossil results failed to settle with manual pause");capture(renderer,host,output,std::string(name)+"-results.bmp");
    const auto replay=host.results()->replayBounds();host.handleEvent(mouse(SDL_MOUSEBUTTONDOWN,replay),true);host.suspendInput();host.handleEvent(mouse(SDL_MOUSEBUTTONUP,replay),true);expect(!host.takeReplayRequest(),"Canceled Fossil Replay capture survived");
    press(host,replay);expect(host.results()&&host.takeReplayRequest()&&!host.takeReplayRequest(),"Fossil Replay did not queue one owner request");
    const auto nextRandom=host.randomState();FossilRuntime expected(config,mask,nextRandom,false);FossilHost next(renderer,1,resources,nextRandom,mode,actor,scores);
    expect(next.game().field().config.mode==mode&&next.game().score()==0&&next.game().gameTime()==0&&!next.results()&&next.game().field().grid.cells==expected.field().grid.cells&&sameRandom(next.randomState(),expected.randomState()),"Replay did not create fresh same-rule Fossil with continued application RNG");
    expect(audio.count(MusicCue::GameStart)==0,"Fossil Host invented a Replay jingle");
}
void fullWin(SDL_Renderer* renderer,const ImageLoader& resources,const std::filesystem::path& output) {
    Audio audio;FossilHost host(renderer,1,resources,EggRandom(719,9931),FossilMode::Strategic);host.setAudio(&audio);int expectedScore=0;
    for(unsigned fragment=0;fragment<45;++fragment) {
        const auto config=host.game().field().config;expect(config.fossil==int(fragment/3+1)&&config.part==int(fragment%3+1),"Fresh Host campaign skipped native fragment order");
        fire(host,false,true);for(unsigned i=0;i<800&&!host.session().museum();++i) { host.update(); }
        expectedScore+=60+(config.part==3?2000:1000);expect(host.session().museum()&&host.session().museum()->revealing()&&host.game().score()==expectedScore,"Host campaign failed actual fragment collection/Museum/score");
        if(fragment==44) { break; }
        const auto generation=host.session().roundGeneration();press(host,{98,390,25,24});host.update();for(unsigned i=0;i<2000&&host.session().roundGeneration()==generation;++i) { host.update(); }
        expect(host.session().roundGeneration()==generation+1&&!host.results(),"Host campaign failed native nonterminal advance");
    }
    auto* museum=host.session().museum();for(unsigned i=0;i<1000&&museum->revealAlpha()<255;++i) { host.update(); }
    expect(museum->closeEnabled()&&!museum->hasRex()&&host.game().fossilsAssembled()==14&&host.game().fragmentOrdinal()==45,"Final Host Museum lost native counters/BEWARE readiness");
    press(host,museum->closeBounds());expect(museum->rexActive()&&!museum->closeEnabled(),"BEWARE did not launch actual Rex");
    for(unsigned i=0;i<2000&&!museum->rexComplete();++i) { host.update(); }
    expect(museum->rexComplete()&&museum->closeEnabled()&&host.game().completionBonusScore()==10000&&host.game().score()==expectedScore+10000,"Actual final Rex did not award native10000 once");capture(renderer,host,output,"fossil-host-final-museum.bmp");
    press(host,museum->closeBounds());expect(host.session().museum()==museum&&!host.results(),"END_GAME destroyed/finished Host inside event dispatch");host.update();
    expect(!host.session().museum()&&host.session().campaignComplete()&&!host.game().lost()&&host.results()&&host.results()->offset()==-480&&host.gameOverTicks()==1&&host.takeResultsRequest(),"END_GAME did not create results after exactly one eligible common update");
    const auto tick=host.game().ticks();const auto pop=audio.count("inchypop"),voice=audio.count("xgameover");const auto& stats=host.results()->stats();
    expect(stats.assembled==14&&stats.babies==0&&stats.combo==0&&stats.score==72700&&stats.time==host.game().gameTime(),"Completed Host results silently adjusted raw assembled14 or lost actual campaign statistics");
    host.update();expect(host.results()->offset()==-431&&host.game().ticks()==tick,"Terminal first result easing or frozen game clock differs");
    for(unsigned i=0;i<400;++i) { host.update(); }expect(host.gameOverTicks()==1&&audio.count("inchypop")==pop&&audio.count("xgameover")==voice,"Terminal Inchy incorrectly ran loss125/175 events after native single update");capture(renderer,host,output,"fossil-host-final-results.bmp");
}
}
int main(int argc,char** argv) {
    try { expect(argc==3,"Expected data directory and output directory");SDL_setenv("SDL_AUDIODRIVER","dummy",1);SDL_SetMainReady();expect(SDL_Init(0)==0,SDL_GetError());struct Quit { ~Quit() { SDL_Quit(); } } quit;
        std::unique_ptr<SDL_Surface,decltype(&SDL_FreeSurface)> surface(SDL_CreateRGBSurfaceWithFormat(0,640,480,32,SDL_PIXELFORMAT_ARGB8888),SDL_FreeSurface);expect(bool(surface),SDL_GetError());
        std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)> renderer(SDL_CreateSoftwareRenderer(surface.get()),SDL_DestroyRenderer);expect(bool(renderer),SDL_GetError());
        const ImageLoader resources(std::filesystem::u8path(argv[1]));const auto output=std::filesystem::u8path(argv[2]);std::filesystem::create_directories(output);
        ordinary(renderer.get(),resources,output,FossilMode::Strategic);ordinary(renderer.get(),resources,output,FossilMode::Panic);fullWin(renderer.get(),resources,output);
        std::cout<<"Fossil Host native controls, shared MT, actual Museum/matches, natural loss/results/Replay and full45-fragment one-tick terminal results passed\n";return 0;
    } catch(const std::exception& e) { std::cerr<<e.what()<<'\n';return 1; }
}
