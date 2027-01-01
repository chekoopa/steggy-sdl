#include "title_preview.h"
#include "fossil_session.h"
#include "fossil_fragment.h"
#include "fossil_end_screen.h"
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
    else { e.button.windowID=7;e.button.button=SDL_BUTTON_LEFT;e.button.clicks=1;e.button.x=x;e.button.y=y; }return e; }
SDL_Event key(SDL_Keycode k,Uint16 mod=KMOD_NONE) { SDL_Event e{};e.type=SDL_KEYDOWN;e.key.windowID=7;e.key.keysym.sym=k;e.key.keysym.mod=mod;return e; }
SDL_Event focus(bool v) { SDL_Event e{};e.type=SDL_WINDOWEVENT;e.window.windowID=7;e.window.event=v?SDL_WINDOWEVENT_FOCUS_GAINED:SDL_WINDOWEVENT_FOCUS_LOST;return e; }
bool sameRandom(EggRandom a,EggRandom b) { for(unsigned i=0;i<64;++i) { if(a.range(20)!=b.range(20)||a.fallback()!=b.fallback()) { return false; } }return true; }
struct Audio : AudioSink {
    std::vector<std::string> sounds;std::vector<MusicCue> cues;void sound(const char* s) override { sounds.emplace_back(s); }void music(MusicCue cue) override { cues.push_back(cue); }
    std::size_t count(const char* name) const { return std::size_t(std::count(sounds.begin(),sounds.end(),name)); }
    std::size_t count(MusicCue cue) const { return std::size_t(std::count(cues.begin(),cues.end(),cue)); }
};
std::filesystem::path prepareScores(const std::filesystem::path& out) {
    const auto path=out/std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());auto table=HighScoreTable::defaults(HighScoreMode::Fossil);
    for(auto& row:table.entries) { row={-1,"Baseline",0}; }saveHighScoreTable(path,table);return path;
}
struct Preview {
    SDL_Renderer* renderer;const ImageLoader& resources;std::filesystem::path output,scores;PlatformState platform{7,true};Audio audio;TitlePreview app;
    Preview(SDL_Renderer* r,const ImageLoader& data,std::filesystem::path out):renderer(r),resources(data),output(std::move(out)),scores(prepareScores(output)),
        app(r,7,data,"properties/default.xml",{}, {}, {},scores,output/"unused.dsv") {
        app.setAudio(&audio);for(unsigned i=0;i<20&&!app.ready();++i) { tick(); }expect(app.ready()&&!app.showingMenu(),"Fossil fixture bypassed title loading");
        click(320,450);expect(app.showingMenu(),"Title Play did not enter Main");tick(350);
    }
    void event(const SDL_Event& e) { platform.handleEvent(e);app.handleEvent(e,platform.focused()); }
    void tick(unsigned n=1) { for(unsigned i=0;i<n;++i) { if(platform.running()&&platform.focused()) { app.update(); } } }
    void rawClick(int x,int y) { event(mouse(SDL_MOUSEBUTTONDOWN,x,y));event(mouse(SDL_MOUSEBUTTONUP,x,y)); }
    void click(int x,int y) { rawClick(x,y);tick(); }void click(SDL_Rect r) { click(r.x+r.w/2,r.y+r.h/2); }
    const FossilRuntime& game() const { expect(app.fossil()!=nullptr,"Missing ordinary Fossil runtime");return *app.fossil(); }
    void capture(const std::string& name) {
        SDL_RenderSetClipRect(renderer,nullptr);SDL_SetRenderDrawColor(renderer,24,28,32,255);SDL_RenderClear(renderer);app.draw();std::vector<std::uint32_t> pixels(640*480);
        expect(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),640*4)==0,SDL_GetError());auto* image=SDL_CreateRGBSurfaceWithFormatFrom(pixels.data(),640,480,32,640*4,SDL_PIXELFORMAT_ARGB8888);
        expect(image!=nullptr,SDL_GetError());const auto result=SDL_SaveBMP(image,(output/name).u8string().c_str());SDL_FreeSurface(image);expect(result==0,SDL_GetError());
    }
    void start(int rule) {
        expect(app.showingMenu()&&app.menuPage()==IntroPage::Main&&app.menuSelection()==0&&!app.showingFossil(),"Fossil launch did not begin at Main New Game");click(490,430);
        expect(app.menuPage()==IntroPage::Modes,"New Game did not open mode selection");if(app.gameMode()!=GameMode::Fossil) { click(430,295); }
        expect(app.gameMode()==GameMode::Fossil&&!app.showingFossil(),"Fossil choice launched before confirmation");click(490,430);expect(app.menuPage()==IntroPage::FossilRules,"Fossil opened difficulty instead of native rule page");
        if(app.fossilRule()!=rule) { click(430,rule?280:215); }rawClick(490,430);expect(!app.showingFossil(),"Fossil rule callback created a host inline");tick();
        expect(app.showingFossil()&&!app.showingBoard()&&!app.showingTimeTrial()&&!app.showingEndless()&&!app.showingTutorial()&&app.gameMode()==GameMode::Fossil&&app.difficulty()==2&&app.fossilRule()==rule,
            "Native menu did not create same-rule fixed-Normal Fossil host");
        expect(game().field().config.mode==(rule?FossilMode::Panic:FossilMode::Strategic)&&game().field().config.fossil==1&&game().field().config.part==1&&game().score()==0&&!game().isTutorial(),"Fossil menu selected wrong native initial field");
        for(unsigned i=0;i<2000&&(!game().ready()||!game().shots().loaded());++i) { tick(); }expect(game().ready()&&game().shots().loaded()&&!game().shots().started()&&game().gameTime()==0,"Fossil entrance or accepted-click clock changed");
        capture(rule?"fossil-menu-panic.bmp":"fossil-menu-strategic.bmp");
    }
    void scoreAndLose();
};
void Preview::scoreAndLose() {
    auto& r=const_cast<FossilRuntime&>(game());r.clearScriptedGrid();r.setGates({});r.setScriptedReady(true);r.editKroney().setDuration(100000);
    auto& grid=r.editField().grid;grid.originY=-20;grid.lastRow=0;grid.serializedTail[23]=0;const auto color=r.shots().loaded()->type();expect(color>0&&color<18,"Fossil first charge is not an ordinary color");
    r.placeScriptedEgg({0,0},color%4+1);r.placeScriptedEgg({4,0},color);r.placeScriptedEgg({5,0},color);r.setScriptedHatch({4,0},100000000);int pointer=-1;
    for(int x=100;x<=400;++x) { const auto p=EggFlight::launch(250,EggFlight::aimAngle(250,x,30),color).predictLanding(grid,r.field().config.width);if(!p) { continue; }auto copy=grid;
        copy.cells[std::size_t(p->column*100+p->row)]=color;copy.lastRow=std::max(copy.lastRow,float(p->row));if(resolveEggMatch(copy,*p,color).matched.size()==3) { pointer=x;break; } }
    expect(pointer>=0,"No genuine Fossil menu match trajectory");event(mouse(SDL_MOUSEMOTION,150+pointer,30));rawClick(150+pointer,30);expect(r.shots().acceptedClicks()==1&&r.shots().started(),"SDL Fossil field click did not launch its first actual egg");
    for(unsigned i=0;i<200;++i) { tick();if(!r.impacts().empty()) { break; } }expect(r.impacts().size()==1&&r.impacts().front().resolution.matched.size()==3&&r.score()==280&&r.babiesHatched()==1,"Actual Fossil menu shot lost baby/match score");
    r.clearScriptedGrid();grid.originY=412;grid.lastRow=0;r.placeScriptedEgg({0,0},color%4+1);bool crushed=false;
    for(unsigned i=0;i<400&&r.phase()!=FossilRuntime::Phase::GameOver;++i) { tick();crushed=crushed||r.phase()==FossilRuntime::Phase::Crushing; }
    expect(crushed&&r.phase()==FossilRuntime::Phase::GameOver&&r.field().grid.originY==496&&!app.fossilEndScreen()&&!app.showingScoreName(),"Fossil menu did not reach natural strict danger/crush/GameOver without early results");
}
void controls(Preview& p) {
    const auto* game=p.app.fossil();const auto tick=game->ticks();auto foreign=key(SDLK_ESCAPE);foreign.key.windowID=8;p.event(foreign);auto repeated=key(SDLK_p);repeated.key.repeat=1;p.event(repeated);
    expect(!p.app.paused(),"Foreign/repeated keyboard paused Fossil");for(const auto symbol:{SDLK_ESCAPE,SDLK_SPACE,SDLK_p}) { p.event(key(symbol));p.tick(5);expect(p.app.paused()&&game->ticks()==tick,"Fossil native Pause failed to freeze gameplay");p.event(key(symbol)); }
    p.event(mouse(SDL_MOUSEBUTTONDOWN,110,297));p.event(focus(false));p.tick(20);p.event(focus(true));p.event(mouse(SDL_MOUSEBUTTONUP,110,297));expect(!p.app.paused()&&game->ticks()==tick,"Focus recovery activated captured Fossil Pause or advanced simulation");
    p.click(44,297);expect(p.app.saveDialog()&&!p.app.saveDescription()&&!p.app.showingBoard()&&!std::filesystem::exists(p.output/"unused.dsv"),"Fossil Save did not open its shared slots");p.event(key(SDLK_ESCAPE));p.tick();expect(!p.app.saveDialog()&&!p.app.paused(),"Cancel Fossil Save did not resume the same game");
    p.event(key(SDLK_m));expect(p.app.fossilSession()->museum()!=nullptr,"Main-menu Fossil did not route native M to actual Museum");const auto gameTick=game->ticks();p.tick(10);
    expect(game->ticks()==gameTick&&p.app.fossilSession()->museum()->ticks()>0,"Museum failed to freeze only Fossil gameplay");
    p.click(80,260);expect(p.app.showingOptions()&&p.app.paused(),"Museum Sidebar Options did not open modal");const auto museumTick=p.app.fossilSession()->museum()->ticks();p.tick(10);p.capture("fossil-menu-museum-options.bmp");
    expect(p.app.fossilSession()->museum()->ticks()==museumTick&&game->ticks()==gameTick,"Options modal advanced actual Museum/game");p.event(key(SDLK_ESCAPE));p.tick();expect(!p.app.showingOptions()&&p.app.fossilSession()->museum()&&game->ticks()==gameTick,"Options closure lost Museum or advanced game");
    p.click(60,170);expect(p.app.newGameConfirmation()&&p.app.paused(),"New Game during Museum skipped native confirmation");p.click(p.app.newGameConfirmation()->noBounds());expect(p.app.fossil()==game&&p.app.fossilSession()->museum()&&!p.app.paused(),"New Game No lost existing Museum/game");
    p.event(key(SDLK_m));p.tick();expect(!p.app.fossilSession()->museum()&&game->ticks()==gameTick+1,"Manual Museum close did not resume the same runtime");
    p.click(60,430);expect(p.app.exitConfirmation()&&p.app.paused(),"Fossil Exit omitted confirmation");const auto stopped=game->ticks();p.tick(10);p.click(p.app.exitConfirmation()->noBounds());expect(!p.app.showingExitConfirmation()&&!p.app.quitRequested()&&p.app.fossil()==game&&game->ticks()==stopped,"Exit No changed current game or modal boundary");
}
void newGameBeforeLoss(Preview& p) {
    const auto* game=p.app.fossil();p.click(60,170);expect(p.app.newGameConfirmation()&&p.app.paused(),"Playing Fossil New Game skipped confirmation");p.click(p.app.newGameConfirmation()->noBounds());expect(p.app.fossil()==game&&!p.app.paused(),"New Game No lost Fossil");
    p.click(60,170);p.click(p.app.newGameConfirmation()->yesBounds());expect(!p.app.showingFossil()&&p.app.showingMenu()&&p.app.menuPage()==IntroPage::Main&&p.app.menuSelection()==0,"New Game Yes failed to restore Main");
}
void enterName(Preview& p,const char* name) {
    expect(p.app.showingScoreName(),"Missing native qualifying Fossil name dialog");p.event(key(SDLK_a,KMOD_CTRL));SDL_Event text{};text.type=SDL_TEXTINPUT;text.text.windowID=7;SDL_strlcpy(text.text.text,name,sizeof(text.text.text));p.event(text);
    expect(p.app.scoreName()->name()==name,"Fossil score editor failed to replace selected name");p.event(key(SDLK_RETURN));p.tick();expect(!p.app.showingScoreName()&&!p.app.paused(),"Fossil score acceptance retained modal pause");
}
void scenario(SDL_Renderer* renderer,const ImageLoader& resources,const std::filesystem::path& output) {
    Preview p(renderer,resources,output);const auto* actor=&p.app.sidebarAnnouncer();
    for(int rule=0;rule<2;++rule) { const auto starts=p.audio.count(MusicCue::GameStart);p.start(rule);expect(p.audio.count(MusicCue::GameStart)==starts+1&&&p.app.sidebarAnnouncer()==actor,"Fossil launch omitted GameStart or recreated Sidebar actor");
        if(rule==0) { controls(p);newGameBeforeLoss(p); } }
    const auto other0=p.app.scores().tables[0].serialize(),other1=p.app.scores().tables[1].serialize(),other3=p.app.scores().tables[3].serialize();p.scoreAndLose();p.capture("fossil-menu-gameover-born.bmp");
    const auto pop=p.audio.count("inchypop"),voice=p.audio.count("xgameover");p.tick(124);expect(p.audio.count("inchypop")==pop&&!p.app.fossilEndScreen(),"Fossil Inchy/results appeared before125");p.tick();expect(p.audio.count("inchypop")==pop+1,"Fossil Inchy pop missed125");
    p.tick(49);expect(p.audio.count("xgameover")==voice,"Fossil Inchy voice preceded175");p.tick();expect(p.audio.count("xgameover")==voice+1,"Fossil Inchy voice missed175");
    p.event(key(SDLK_p));const auto paused=p.game().ticks();p.tick(10);expect(p.game().ticks()==paused&&!p.app.fossilEndScreen(),"Manual pause advanced pre-results Fossil");p.event(key(SDLK_p));
    p.tick(174);expect(!p.app.fossilEndScreen()&&!p.app.showingScoreName(),"Fossil results appeared before350");p.tick();expect(p.app.fossilEndScreen()&&p.app.fossilEndScreen()->offset()==-480&&p.app.showingScoreName(),"Fossil350 did not create offscreen results before qualifying name dialog");
    const auto liveScore=p.game().score();const auto& stats=p.app.fossilEndScreen()->stats();expect(stats.score==liveScore&&stats.babies==1&&stats.assembled==0&&stats.combo==0&&stats.rankIndex==std::optional<std::size_t>{std::size_t(p.game().scoreRank())},"Fossil menu results lost authoritative native statistics");
    p.capture("fossil-menu-score-name.bmp");const auto frozen=p.game().ticks();p.tick(30);expect(p.app.fossilEndScreen()->offset()==-480&&p.game().ticks()==frozen,"Fossil name modal advanced panel/game");enterName(p,"Fossil Pilot");
    const auto entry=p.app.scores().tables[2].entries[0];expect(entry.name=="Fossil Pilot"&&entry.score==liveScore&&entry.tag!=-1&&p.app.scores().tables[0].serialize()==other0&&p.app.scores().tables[1].serialize()==other1&&p.app.scores().tables[3].serialize()==other3,"Fossil result inserted into wrong native table or lost live score/tag");
    std::ifstream file(p.scores/"fossil.hs",std::ios::binary);const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(file)),{});const auto saved=HighScoreTable::parse(HighScoreMode::Fossil,bytes);
    expect(bytes.size()==140&&saved.entries[0].name==entry.name&&saved.entries[0].score==entry.score&&loadLastScoreName(p.scores)==entry.name,"Fossil record/name did not persist native HS records");
    p.tick();expect(p.app.fossilEndScreen()->offset()==-431,"Fossil results slid during name-removal tick or rounded incorrectly");p.event(key(SDLK_ESCAPE));p.tick();expect(p.game().paused()&&p.app.fossilEndScreen()->offset()==-387&&p.game().ticks()==frozen,"Fossil result easing incorrectly obeyed manual pause");p.event(key(SDLK_ESCAPE));
    p.click(80,260);expect(p.app.showingOptions(),"Fossil results Options did not open");const auto bounds=p.app.options()->bounds();p.click(bounds.x+100,bounds.y+185);expect(p.app.highScores()&&p.app.highScores()->scores().tables[2].entries[0].name=="Fossil Pilot","Options High Scores omitted accepted Fossil table2 record");
    p.capture("fossil-menu-high-scores.bmp");p.event(key(SDLK_ESCAPE));p.tick();p.event(key(SDLK_ESCAPE));p.tick();expect(!p.app.showingOptions()&&!p.app.showingHighScores()&&!p.app.paused(),"High Scores/Options closure left Fossil suspended");
    p.tick(100);expect(p.app.fossilEndScreen()->offset()==0,"Fossil results did not settle");p.capture("fossil-menu-results.bmp");
    const auto replay=p.app.fossilEndScreen()->replayBounds();p.event(mouse(SDL_MOUSEBUTTONDOWN,replay.x+5,replay.y+5));p.event(focus(false));p.tick(10);p.event(focus(true));p.event(mouse(SDL_MOUSEBUTTONUP,replay.x+5,replay.y+5));p.tick();expect(p.app.fossilEndScreen()!=nullptr,"Focus recovery activated captured Fossil Replay");
    auto continued=p.game().randomState();const auto config=initialFossilRound(FossilMode::Panic);FossilRuntime expected(config,loadFossilFragmentImages(resources,config).footprint,continued,false);const auto starts=p.audio.count(MusicCue::GameStart);
    SDL_Delay(2);p.rawClick(replay.x+5,replay.y+5);expect(p.app.fossilEndScreen()!=nullptr,"Replay constructed Fossil inline");p.tick();
    expect(p.app.showingFossil()&&!p.app.fossilEndScreen()&&p.game().field().config.mode==FossilMode::Panic&&p.app.fossilRule()==1&&p.app.difficulty()==2&&p.game().score()==0&&p.game().gameTime()==0&&!p.game().shots().started()&&p.audio.count(MusicCue::GameStart)==starts,
        "Fossil Replay lost same rule/fixed difficulty or retained old state/Intro jingle");expect(p.game().field().grid.cells==expected.field().grid.cells&&sameRandom(p.game().randomState(),expected.randomState()),"Fossil Replay reseeded application RNG");
    for(unsigned i=0;i<2000&&(!p.game().ready()||!p.game().shots().loaded());++i) { p.tick(); }p.scoreAndLose();p.tick(350);expect(p.app.showingScoreName(),"Fresh Fossil replay score tag was deduplicated incorrectly");p.event(key(SDLK_ESCAPE));p.tick();
    expect(!p.app.showingScoreName()&&p.app.scores().tables[2].entries[0].name==entry.name&&p.app.scores().tables[2].entries[0].tag==entry.tag,"Cancelled Fossil name changed existing record");p.click(60,170);
    expect(!p.app.showingFossil()&&!p.app.showingNewGameConfirmation()&&p.app.menuPage()==IntroPage::Main&&p.app.menuSelection()==0,"GameOver Fossil New Game did not return Main directly");
    p.start(0);p.click(60,430);expect(p.app.exitConfirmation()!=nullptr,"Fresh Fossil Exit omitted confirmation");p.click(p.app.exitConfirmation()->yesBounds());expect(p.app.quitRequested(),"Fossil Exit Yes did not request application quit");
    expect(!std::filesystem::exists(p.output/"unused.dsv"),"Unsupported Fossil saving wrote another mode's file");
}
}
int main(int argc,char** argv) {
    try { expect(argc==3,"Expected data directory and output directory");SDL_setenv("SDL_AUDIODRIVER","dummy",1);SDL_SetMainReady();expect(SDL_Init(0)==0,SDL_GetError());struct Quit { ~Quit() { SDL_Quit(); } } quit;
        std::unique_ptr<SDL_Surface,decltype(&SDL_FreeSurface)> surface(SDL_CreateRGBSurfaceWithFormat(0,640,480,32,SDL_PIXELFORMAT_ARGB8888),SDL_FreeSurface);expect(bool(surface),SDL_GetError());
        std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)> renderer(SDL_CreateSoftwareRenderer(surface.get()),SDL_DestroyRenderer);expect(bool(renderer),SDL_GetError());
        const ImageLoader resources(std::filesystem::u8path(argv[1]));const auto output=std::filesystem::u8path(argv[2]);std::filesystem::create_directories(output);scenario(renderer.get(),resources,output);
        std::cout<<"Fossil native rule menu, ordinary controls/Museum, actual loss/results, persisted table2/name and continued-RNG Replay passed\n";return 0;
    } catch(const std::exception& e) { std::cerr<<e.what()<<'\n';return 1; }
}
