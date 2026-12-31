#include "title_preview.h"
#include "endless_runtime.h"
#include "endless_end_screen.h"
#include "platform_loop.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
namespace {
void expect(bool v,const char* s) { if(!v) { throw std::runtime_error(s); } }
SDL_Event mouse(Uint32 t,int x,int y) {
    SDL_Event e{};e.type=t;if(t==SDL_MOUSEMOTION) { e.motion.windowID=7;e.motion.x=x;e.motion.y=y; }
    else { e.button.windowID=7;e.button.button=SDL_BUTTON_LEFT;e.button.clicks=1;e.button.x=x;e.button.y=y; }return e;
}
SDL_Event key(SDL_Keycode k,Uint16 mod=KMOD_NONE) { SDL_Event e{};e.type=SDL_KEYDOWN;e.key.windowID=7;e.key.keysym.sym=k;e.key.keysym.mod=mod;return e; }
SDL_Event focus(bool v) { SDL_Event e{};e.type=SDL_WINDOWEVENT;e.window.windowID=7;e.window.event=v?SDL_WINDOWEVENT_FOCUS_GAINED:SDL_WINDOWEVENT_FOCUS_LOST;return e; }
struct RecordedAudio : AudioSink {
    std::vector<std::string> sounds;std::vector<MusicCue> cues;
    void sound(const char* s) override { sounds.emplace_back(s); }void music(MusicCue c) override { cues.push_back(c); }
    std::size_t count(MusicCue c) const { return std::size_t(std::count(cues.begin(),cues.end(),c)); }
    std::size_t count(const char* s) const { return std::size_t(std::count(sounds.begin(),sounds.end(),s)); }
};
std::filesystem::path prepareScores(const std::filesystem::path& out) {
    const auto path=out/std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());auto table=HighScoreTable::defaults(HighScoreMode::Endless);
    for(auto& row:table.entries) { row={-1,"Baseline",0}; }saveHighScoreTable(path,table);return path;
}
class Preview {
    SDL_Renderer* renderer_;std::filesystem::path output_,scores_;PlatformState platform_{7,true};
public:
    RecordedAudio audio;TitlePreview app;
    Preview(SDL_Renderer* r,const ImageLoader& resources,std::filesystem::path out)
        : renderer_(r),output_(std::move(out)),scores_(prepareScores(output_)),
          app(r,7,resources,"properties/default.xml",{}, {}, {},scores_,output_/"unused.dsv") {
        app.setAudio(&audio);for(unsigned i=0;i<20&&!app.ready();++i) { tick(); }
        expect(app.ready()&&!app.showingMenu(),"Endless fixture bypassed title loading");
        click(320,450);expect(app.showingMenu(),"Title Play did not enter Main");tick(350);
    }
    void event(const SDL_Event& e) { platform_.handleEvent(e);app.handleEvent(e,platform_.focused()); }
    void tick(unsigned n=1) { for(unsigned i=0;i<n;++i) { if(platform_.running()&&platform_.focused()) { app.update(); } } }
    void rawClick(int x,int y) { event(mouse(SDL_MOUSEBUTTONDOWN,x,y));event(mouse(SDL_MOUSEBUTTONUP,x,y)); }
    void click(int x,int y) { rawClick(x,y);tick(); }void click(SDL_Rect r) { click(r.x+r.w/2,r.y+r.h/2); }
    const EndlessRuntime& game() const { expect(app.endless()!=nullptr,"Missing ordinary Endless runtime");return *app.endless(); }
    const std::filesystem::path& scoreDirectory() const { return scores_; }
    std::filesystem::path savePath() const { return output_/"unused.dsv"; }
    void start(int difficulty);void scoreAndLose();
    void capture(const std::string& name) {
        SDL_RenderSetClipRect(renderer_,nullptr);SDL_SetRenderDrawColor(renderer_,24,28,32,255);SDL_RenderClear(renderer_);app.draw();
        std::vector<std::uint32_t> pixels(640*480);
        expect(SDL_RenderReadPixels(renderer_,nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),640*4)==0,SDL_GetError());
        auto* surface=SDL_CreateRGBSurfaceWithFormatFrom(pixels.data(),640,480,32,640*4,SDL_PIXELFORMAT_ARGB8888);
        expect(surface!=nullptr,SDL_GetError());const int result=SDL_SaveBMP(surface,(output_/name).u8string().c_str());
        SDL_FreeSurface(surface);expect(result==0,SDL_GetError());
    }
};
void Preview::start(int difficulty) {
    expect(app.showingMenu()&&!app.showingEndless()&&app.menuPage()==IntroPage::Main&&app.menuSelection()==0,"Endless launch did not begin at Main New Game");
    click(490,430);expect(app.menuPage()==IntroPage::Modes,"New Game did not open mode selection");
    if(app.gameMode()!=GameMode::Endless) { click(430,160); }
    expect(app.gameMode()==GameMode::Endless&&!app.showingEndless(),"Endless choice started before confirmation");
    click(490,430);expect(app.menuPage()==IntroPage::Difficulty,"Endless did not open difficulty selection");
    constexpr int y[]={0,195,265,335};if(app.difficulty()!=difficulty) { click(430,y[difficulty]); }
    rawClick(490,430);expect(!app.showingEndless(),"Difficulty callback constructed Endless inline");tick();
    expect(app.showingEndless()&&!app.showingBoard()&&!app.showingTutorial()&&!app.showingTimeTrial()&&app.gameMode()==GameMode::Endless&&app.difficulty()==difficulty,"Main menu did not create an ordinary Endless host");
    const unsigned palettes[]={0,3,4,6};
    expect(!game().isTutorial()&&game().field().grid.eggTypeLimit()==palettes[difficulty]&&game().score()==0,"Endless selected the wrong initial palette or retained score");
    capture("endless-menu-start-"+std::to_string(difficulty)+".bmp");
    for(unsigned i=0;i<2000&&(!game().motion().ready()||!game().shots().loaded());++i) { tick(); }
    expect(game().motion().ready()&&game().shots().loaded()&&!game().started()&&game().gameTime()==0,"Endless entrance/start clock changed");
}
void Preview::scoreAndLose() {
    auto& r=const_cast<EndlessRuntime&>(game());r.clearScriptedGrid();r.setGates({});r.editMotion().setReady(true);
    // Keep this small field above the native row-insertion boundary for the
    // short score flight; later danger/crushing still uses the normal clocks.
    auto& grid=r.editField().grid;grid.originY=-100;grid.lastRow=5;
    r.placeScriptedEgg({0,0},3);r.placeScriptedEgg({4,0},2);r.placeScriptedEgg({5,0},2);r.shots().reset(QueuedEgg{2,0},QueuedEgg{3,0});int pointer=-1;
    for(int x=100;x<=400;++x) {
        const auto landing=EggFlight::launch(250,EggFlight::aimAngle(250,x,30),2).predictLanding(grid,r.field().width);
        if(!landing) { continue; }auto copy=grid;copy.cells[std::size_t(landing->column*100+landing->row)]=2;
        copy.lastRow=std::max(copy.lastRow,float(landing->row));
        if(resolveEggMatch(copy,*landing,2).matched.size()==3&&(pointer<0||std::abs(x-250)<std::abs(pointer-250))) { pointer=x; }
    }
    expect(pointer>=0,"No genuine Endless score/loss trajectory");event(mouse(SDL_MOUSEMOTION,150+pointer,30));rawClick(150+pointer,30);
    expect(r.started()&&r.shots().acceptedClicks()==1,"Actual SDL field click did not launch Endless shot");
    for(unsigned i=0;i<160&&r.impacts().empty();++i) { tick(); }
    // The predictor chooses input; only the real collision callback earns score.
    if(r.impacts().size()!=1||r.impacts()[0].resolution.matched.size()<3||r.score()<=0) {
        std::cerr<<"score fixture: skill="<<app.difficulty()<<" pointer="<<pointer<<" ticks="<<r.ticks()<<" origin="<<grid.originY<<" last="<<grid.lastRow
            <<" flights="<<r.shots().flights().size()<<" impacts="<<r.impacts().size()<<" score="<<r.score()<<" angle="<<r.aimAngle()<<" phase="<<int(r.motion().phase())<<'\n';
        if(!r.impacts().empty()) { const auto& hit=r.impacts()[0];std::cerr<<"hit: type="<<hit.type<<" state="<<int(hit.state)<<" cell="<<hit.cell.column<<","<<hit.cell.row<<" matched="<<hit.resolution.matched.size()<<'\n'; }
        throw std::runtime_error("Actual Endless shot did not earn its native match score");
    }
    r.clearScriptedGrid();grid.originY=412;grid.lastRow=0;r.placeScriptedEgg({0,0},3);
    // The completed real shot already left no flights. Retain its started flag;
    // resetting the shot owner would clear it and restart first-shot audio.
    expect(r.shots().flights().empty(),"Completed score shot retained an unexpected flight");
    bool crushing=false;
    for(unsigned i=0;i<400&&r.motion().phase()!=EndlessMotion::Phase::GameOver;++i) {
        tick();crushing=crushing||r.motion().phase()==EndlessMotion::Phase::Crushing;
    }
    expect(crushing&&r.motion().phase()==EndlessMotion::Phase::GameOver&&r.gameOverTicks()==0&&r.dangerTicks()>325,"Endless did not pass genuine danger326/crushing into native GameOver birth0");
}
void controls(Preview& p) {
    const auto* r=p.app.endless();const auto tick=r->ticks();
    auto foreign=key(SDLK_ESCAPE);foreign.key.windowID=8;p.event(foreign);auto repeat=key(SDLK_p);repeat.key.repeat=1;p.event(repeat);
    expect(!p.app.paused(),"Foreign/repeated keyboard input paused Endless");
    for(const auto symbol:{SDLK_ESCAPE,SDLK_SPACE,SDLK_p}) {
        p.event(key(symbol));p.tick(5);expect(p.app.paused()&&r->ticks()==tick,"Native keyboard Pause did not freeze Endless");
        p.event(key(symbol));expect(!p.app.paused(),"Native keyboard did not resume Endless");
    }
    p.event(mouse(SDL_MOUSEBUTTONDOWN,110,297));p.event(focus(false));p.tick(20);p.event(focus(true));
    p.event(mouse(SDL_MOUSEBUTTONUP,110,297));expect(!p.app.paused()&&r->ticks()==tick,"Focus recovery activated captured Pause or advanced simulation");
    p.click(110,297);expect(p.app.paused(),"Sidebar Pause did not pause Endless");p.click(110,297);expect(!p.app.paused(),"Sidebar Pause did not resume Endless");
    p.click(44,297);expect(p.app.saveDialog()&&p.app.paused(),"Endless disk did not open shared save slots");
    const auto saveTick=r->ticks();p.tick(10);p.event(key(SDLK_F5));p.event(key(SDLK_F6));p.tick();
    expect(r->ticks()==saveTick&&!p.app.saveNotice(),"Endless save modal advanced the game or accepted a quicksave");
    p.event(key(SDLK_ESCAPE));p.tick();
    expect(!p.app.saveDialog()&&!p.app.paused()&&!std::filesystem::exists(p.savePath()),"Cancelling Endless disk slots wrote a file or retained modal pause");
    p.event(key(SDLK_F6));p.tick();expect(p.app.saveDialog()!=nullptr,"Endless F6 did not open shared save slots");
    p.event(key(SDLK_ESCAPE));p.tick();
    p.click(80,260);expect(p.app.showingOptions()&&p.app.paused(),"Endless Options did not open");
    const auto optionsTick=r->ticks();p.tick(10);p.capture("endless-menu-options.bmp");p.event(key(SDLK_ESCAPE));p.tick();
    expect(!p.app.showingOptions()&&!p.app.paused()&&r->ticks()==optionsTick,"Options close lost same game/modal boundary");
    p.tick();expect(r->ticks()==optionsTick+1,"Options close left Endless suspended");
    p.click(60,430);expect(p.app.exitConfirmation()&&p.app.paused(),"Endless Exit did not confirm");
    const auto exitTick=r->ticks();p.tick(10);p.click(p.app.exitConfirmation()->noBounds());
    expect(!p.app.showingExitConfirmation()&&!p.app.quitRequested()&&!p.app.paused()&&p.app.endless()==r&&r->ticks()==exitTick,"Exit No lost or failed to resume the same Endless");
}
void newGameBeforeWin(Preview& p) {
    const auto* r=p.app.endless();p.click(60,170);expect(p.app.newGameConfirmation()&&p.app.paused(),"Playing Endless New Game skipped confirmation");
    p.click(p.app.newGameConfirmation()->noBounds());expect(p.app.endless()==r&&!p.app.paused(),"New Game No lost Endless");
    p.click(60,170);p.click(p.app.newGameConfirmation()->yesBounds());
    expect(!p.app.showingEndless()&&p.app.showingMenu()&&p.app.menuPage()==IntroPage::Main&&p.app.menuSelection()==0,"New Game Yes did not restore Main");
}
void enterName(Preview& p,const char* name) {
    expect(p.app.showingScoreName(),"Missing native qualifying Endless name dialog");p.event(key(SDLK_a,KMOD_CTRL));
    SDL_Event text{};text.type=SDL_TEXTINPUT;text.text.windowID=7;SDL_strlcpy(text.text.text,name,sizeof(text.text.text));p.event(text);
    expect(p.app.scoreName()->name()==name,"Endless name editor did not replace selected name");p.event(key(SDLK_RETURN));p.tick();
    expect(!p.app.showingScoreName()&&!p.app.paused(),"Endless score acceptance did not release modal pause");
}
void scenario(SDL_Renderer* renderer,const ImageLoader& resources,const std::filesystem::path& output) {
    Preview p(renderer,resources,output);const auto* actor=&p.app.sidebarAnnouncer();
    for(int difficulty=1;difficulty<=3;++difficulty) {
        const auto starts=p.audio.count(MusicCue::GameStart);p.start(difficulty);
        expect(p.audio.count(MusicCue::GameStart)==starts+1&&&p.app.sidebarAnnouncer()==actor,"Endless start omitted GameStart or recreated shared Sidebar actor");
        if(difficulty==1) { controls(p); }if(difficulty<3) { newGameBeforeWin(p); }
    }
    const auto playing=p.audio.count(MusicCue::Endless),over=p.audio.count(MusicCue::GameOver);p.scoreAndLose();
    expect(p.audio.count(MusicCue::Endless)==playing+1&&p.audio.count(MusicCue::GameOver)==over+1,"Endless first shot/GameOver music transition differs from native");
    expect(!p.app.endlessEndScreen()&&!p.app.endScreen()&&!p.app.showingScoreName(),"Endless fabricated early or another mode's results");
    p.capture("endless-menu-game-over-born.bmp");const auto pop=p.audio.count("inchypop"),voice=p.audio.count("xgameover");
    p.tick(124);expect(p.game().gameOverTicks()==124&&p.audio.count("inchypop")==pop,"Endless Inchy popped before post-loss125");
    p.tick();expect(p.audio.count("inchypop")==pop+1,"Endless Inchy omitted tick125 pop");p.tick(49);
    expect(p.audio.count("xgameover")==voice,"Endless voice preceded tick175");p.tick();expect(p.audio.count("xgameover")==voice+1,"Endless voice omitted tick175");
    p.event(key(SDLK_p));p.tick(10);expect(p.game().gameOverTicks()==175,"Pause advanced Endless GameOver countdown");p.event(key(SDLK_p));
    p.tick(174);expect(p.game().gameOverTicks()==349&&!p.app.endlessEndScreen()&&!p.app.showingScoreName(),"Endless results appeared before tick350");
    p.tick();expect(p.app.endlessEndScreen()&&p.app.endlessEndScreen()->offset()==-480&&p.app.showingScoreName(),"Endless tick350 did not create offscreen results before qualifying name dialog");
    expect(p.game().resultScore()>0,"Native result-score capture lost actual earned score");
    const auto liveScore=p.game().score();
    expect(p.app.endlessEndScreen()->stats().score==liveScore&&p.app.endlessEndScreen()->stats().combo==p.game().bestCombo()&&
        p.app.endlessEndScreen()->stats().rankIndex==std::size_t(p.game().scoreRank()),"Endless results discarded live score, best combo or stored rank");
    p.capture("endless-menu-score-name.bmp");const auto frozen=p.game().ticks();p.tick(30);
    expect(p.app.endlessEndScreen()->offset()==-480&&p.game().ticks()==frozen,"Endless name modal advanced panel/game clocks");enterName(p,"End Pilot");
    const auto entry=p.app.scores().tables[1].entries[0];
    expect(entry.name=="End Pilot"&&entry.score==liveScore&&entry.tag!=-1,"Endless name insertion used another mode, frozen qualification score or stale tag");
    std::ifstream file(p.scoreDirectory()/"endless.hs",std::ios::binary);const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(file)),{});
    const auto saved=HighScoreTable::parse(HighScoreMode::Endless,bytes);
    expect(bytes.size()==140&&saved.entries[0].name==entry.name&&saved.entries[0].score==entry.score&&loadLastScoreName(p.scoreDirectory())==entry.name,"Endless record/name did not persist native HS records");
    p.tick();expect(p.app.endlessEndScreen()->offset()==-431,"Endless panel slid during creation/modal-removal update or rounded incorrectly");
    p.event(key(SDLK_ESCAPE));p.tick();expect(p.game().paused()&&p.app.endlessEndScreen()->offset()==-387&&p.game().ticks()==frozen,"Endless results branch did not precede manual pause");p.event(key(SDLK_ESCAPE));
    p.click(80,260);expect(p.app.showingOptions(),"Endless results Options did not open");const auto bounds=p.app.options()->bounds();p.click(bounds.x+100,bounds.y+185);
    expect(p.app.highScores()&&p.app.highScores()->scores().tables[1].entries[0].name=="End Pilot","Options High Scores omitted accepted Endless record");
    p.capture("endless-menu-high-scores.bmp");p.event(key(SDLK_ESCAPE));p.tick();p.event(key(SDLK_ESCAPE));p.tick();
    expect(!p.app.showingOptions()&&!p.app.showingHighScores()&&!p.app.paused(),"High Scores/Options closure left Endless results suspended");
    p.tick(100);expect(p.app.endlessEndScreen()->offset()==0,"Endless results did not settle at native origin");p.capture("endless-menu-results.bmp");
    const auto replay=p.app.endlessEndScreen()->replayBounds();const auto starts=p.audio.count(MusicCue::GameStart);
    p.event(mouse(SDL_MOUSEBUTTONDOWN,replay.x+5,replay.y+5));p.event(focus(false));p.tick(10);p.event(focus(true));
    p.event(mouse(SDL_MOUSEBUTTONUP,replay.x+5,replay.y+5));p.tick();expect(p.app.endlessEndScreen()!=nullptr,"Focus recovery activated captured Endless Replay");
    const auto continuedPhase=p.game().widthPhase();auto continued=p.game().randomState();EndlessRuntime expected(3,continued,false);
    SDL_Delay(2);p.rawClick(replay.x+5,replay.y+5);expect(p.app.endlessEndScreen()!=nullptr,"Replay constructed Endless inside callback");p.tick();
    expect(p.app.showingEndless()&&p.game().motion().phase()==EndlessMotion::Phase::Playing&&!p.game().started()&&p.game().gameTime()==0&&
        p.game().score()==0&&p.app.difficulty()==3&&!p.app.endlessEndScreen()&&p.audio.count(MusicCue::GameStart)==starts,"Endless Replay retained old state or restarted Intro jingle");
    expect(p.game().widthPhase()==continuedPhase&&p.game().field().grid.cells==expected.field().grid.cells&&p.game().randomPreview()==expected.randomPreview(),"Replay reseeded or failed to continue both application RNG streams");
    p.capture("endless-menu-replay.bmp");for(unsigned i=0;i<2000&&(!p.game().motion().ready()||!p.game().shots().loaded());++i) { p.tick(); }
    expect(p.game().motion().ready()&&p.game().shots().loaded(),"Replayed Endless entrance did not finish");p.scoreAndLose();p.tick(350);
    expect(p.app.showingScoreName(),"Fresh replay score tag was incorrectly deduplicated against prior result");p.event(key(SDLK_ESCAPE));p.tick();
    expect(!p.app.showingScoreName()&&p.app.scores().tables[1].entries[0].name=="End Pilot"&&p.app.scores().tables[1].entries[0].tag==entry.tag,"Cancelled Endless score name changed previous record");
    p.click(60,170);expect(!p.app.showingEndless()&&!p.app.showingNewGameConfirmation()&&p.app.menuPage()==IntroPage::Main&&p.app.menuSelection()==0,"GameOver Endless New Game did not return directly to Main");
    p.event(mouse(SDL_MOUSEBUTTONUP,replay.x+5,replay.y+5));p.tick();expect(p.app.menuSelection()==0&&!p.app.showingEndless(),"Retired result release activated the new Main scene");
    p.start(1);p.click(60,430);expect(p.app.exitConfirmation()!=nullptr,"Fresh Endless Exit omitted confirmation");p.click(p.app.exitConfirmation()->yesBounds());
    expect(p.app.quitRequested(),"Endless Exit Yes did not request application quit");
    expect(!std::filesystem::exists(p.savePath()),"Cancelled Endless slot dialogs wrote a quicksave");
}
}
int main(int argc,char** argv) {
    try {
        expect(argc==3,"Expected data directory and output directory");SDL_SetMainReady();expect(SDL_Init(0)==0,SDL_GetError());struct Quit { ~Quit() { SDL_Quit(); } } quit;
        std::unique_ptr<SDL_Surface,decltype(&SDL_FreeSurface)> surface(SDL_CreateRGBSurfaceWithFormat(0,640,480,32,SDL_PIXELFORMAT_ARGB8888),SDL_FreeSurface);
        expect(bool(surface),SDL_GetError());std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)> renderer(SDL_CreateSoftwareRenderer(surface.get()),SDL_DestroyRenderer);expect(bool(renderer),SDL_GetError());
        const ImageLoader resources(std::filesystem::u8path(argv[1]));const auto output=std::filesystem::u8path(argv[2]);std::filesystem::create_directories(output);scenario(renderer.get(),resources,output);
        std::cout<<"Ordinary Endless main-menu difficulties, real match/danger/loss, native clocks, persisted records, modals and continued-RNG Replay passed\n";return 0;
    } catch(const std::exception& e) { std::cerr<<e.what()<<'\n';return 1; }
}
