#include "title_preview.h"
#include "time_trial_runtime.h"
#include "time_trial_end_screen.h"
#include "platform_loop.h"
#include <algorithm>
#include <chrono>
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
class Preview {
    SDL_Renderer* renderer_;std::filesystem::path output_,scores_;PlatformState platform_{7,true};
public:
    RecordedAudio audio;TitlePreview app;
    Preview(SDL_Renderer* r,const ImageLoader& resources,std::filesystem::path out)
        : renderer_(r),output_(std::move(out)),scores_(output_/std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())),
          app(r,7,resources,"properties/default.xml",{}, {}, {},scores_,output_/"unused.dsv") {
        app.setAudio(&audio);for(unsigned i=0;i<20&&!app.ready();++i) { tick(); }
        expect(app.ready()&&!app.showingMenu(),"Time Trial fixture bypassed title loading");
        click(320,450);expect(app.showingMenu(),"Title Play did not enter Main");tick(350);
    }
    void event(const SDL_Event& e) { platform_.handleEvent(e);app.handleEvent(e,platform_.focused()); }
    void tick(unsigned n=1) { for(unsigned i=0;i<n;++i) { if(platform_.running()&&platform_.focused()) { app.update(); } } }
    void rawClick(int x,int y) { event(mouse(SDL_MOUSEBUTTONDOWN,x,y));event(mouse(SDL_MOUSEBUTTONUP,x,y)); }
    void click(int x,int y) { rawClick(x,y);tick(); }void click(SDL_Rect r) { click(r.x+r.w/2,r.y+r.h/2); }
    const TimeTrialRuntime& game() const { expect(app.timeTrial()!=nullptr,"Missing ordinary Time Trial runtime");return *app.timeTrial(); }
    const std::filesystem::path& scoreDirectory() const { return scores_; }
    void start(int difficulty);void clearWithRealShot();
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
    expect(app.showingMenu()&&!app.showingTimeTrial()&&app.menuPage()==IntroPage::Main&&app.menuSelection()==0,"Time Trial launch did not begin at Main New Game");
    click(490,430);expect(app.menuPage()==IntroPage::Modes,"New Game did not open mode selection");
    if(app.gameMode()!=GameMode::TimeTrial) { click(430,350); }
    expect(app.gameMode()==GameMode::TimeTrial&&!app.showingTimeTrial(),"Time Trial choice started before confirmation");
    click(490,430);expect(app.menuPage()==IntroPage::Difficulty,"Time Trial did not open difficulty selection");
    constexpr int y[]={0,195,265,335};if(app.difficulty()!=difficulty) { click(430,y[difficulty]); }
    rawClick(490,430);expect(!app.showingTimeTrial(),"Difficulty callback constructed Time Trial inline");tick();
    expect(app.showingTimeTrial()&&!app.showingBoard()&&!app.showingTutorial()&&app.gameMode()==GameMode::TimeTrial&&app.difficulty()==difficulty,
        "Main menu did not create an ordinary Time Trial host");
    expect(!game().isTutorial()&&game().field().difficulty==difficulty&&game().field().width==416&&
        game().field().rows==(difficulty==1?60:difficulty==2?30:15)&&game().field().grid.eggTypeLimit()==unsigned(3+2*difficulty),
        "Ordinary Time Trial selected the wrong finite field/palette");
    capture("time-trial-menu-start-"+std::to_string(difficulty)+".bmp");
    for(unsigned i=0;i<2000&&(!game().ready()||!game().shots().loaded());++i) { tick(); }
    expect(game().ready()&&game().shots().loaded()&&!game().started()&&game().gameTime()==0,"Time Trial entrance/start clock changed");
}
void Preview::clearWithRealShot() {
    // Field-only preparation: loaded egg, SDL input and all win paths stay real.
    auto& r=const_cast<TimeTrialRuntime&>(game());r.clearScriptedGrid();auto& grid=r.editField().grid;grid.originY=31;grid.lastRow=0;
    const auto color=r.shots().loaded()->type();expect(color>0,"Clear fixture needs an ordinary loaded egg");
    r.placeScriptedEgg({6,0},color);r.placeScriptedEgg({7,0},color);int pointer=-1;
    for(int x=100;x<=400;++x) {
        const auto landing=EggFlight::launch(250,EggFlight::aimAngle(250,x,30),color).predictLanding(grid,r.field().width);
        if(!landing) { continue; }auto copy=grid;copy.cells[std::size_t(landing->column*100+landing->row)]=color;
        copy.lastRow=std::max(copy.lastRow,float(landing->row));if(resolveEggMatch(copy,*landing,color).matched.size()==3) { pointer=x;break; }
    }
    expect(pointer>=0,"No genuine ordinary Time Trial clear trajectory");event(mouse(SDL_MOUSEMOTION,150+pointer,30));rawClick(150+pointer,30);
    expect(r.shots().acceptedClicks()==1&&r.started(),"Actual SDL field click did not launch first shot");
    for(unsigned i=0;i<200&&!r.won();++i) { tick(); }
    expect(r.won()&&r.winTicks()==0&&r.eggsBroken()==3&&r.eggsDropped()==0&&r.elapsedTicks()<0,"Real match did not create native ordinary Time Trial victory");
}
void controls(Preview& p) {
    const auto* r=p.app.timeTrial();const auto tick=r->ticks();
    auto foreign=key(SDLK_ESCAPE);foreign.key.windowID=8;p.event(foreign);auto repeat=key(SDLK_p);repeat.key.repeat=1;p.event(repeat);
    expect(!p.app.paused(),"Foreign/repeated keyboard input paused Time Trial");
    for(const auto symbol:{SDLK_ESCAPE,SDLK_SPACE,SDLK_p}) {
        p.event(key(symbol));p.tick(5);expect(p.app.paused()&&r->ticks()==tick,"Native keyboard Pause did not freeze Time Trial");
        p.event(key(symbol));expect(!p.app.paused(),"Native keyboard did not resume Time Trial");
    }
    p.event(mouse(SDL_MOUSEBUTTONDOWN,110,297));p.event(focus(false));p.tick(20);p.event(focus(true));
    p.event(mouse(SDL_MOUSEBUTTONUP,110,297));expect(!p.app.paused()&&r->ticks()==tick,"Focus recovery activated captured Pause or advanced simulation");
    p.click(110,297);expect(p.app.paused(),"Sidebar Pause did not pause Time Trial");p.click(110,297);expect(!p.app.paused(),"Sidebar Pause did not resume Time Trial");
    p.click(44,297);
    expect(p.app.saveDialog()&&p.app.paused()&&!p.app.showingBoard(),"Time Trial Save did not open its modal slot dialog");
    p.event(key(SDLK_ESCAPE));p.tick();
    expect(!p.app.saveDialog()&&!p.app.paused()&&p.app.timeTrial()==r,"Cancel Save did not resume the same Time Trial");
    p.click(80,260);expect(p.app.showingOptions()&&p.app.paused(),"Time Trial Options did not open");
    const auto optionsTick=r->ticks();p.tick(10);p.capture("time-trial-menu-options.bmp");p.event(key(SDLK_ESCAPE));p.tick();
    expect(!p.app.showingOptions()&&!p.app.paused()&&r->ticks()==optionsTick,"Options close lost same game/modal boundary");
    p.tick();expect(r->ticks()==optionsTick+1,"Options close left Time Trial suspended");
    p.click(60,430);expect(p.app.exitConfirmation()&&p.app.paused(),"Time Trial Exit did not confirm");
    const auto exitTick=r->ticks();p.tick(10);p.click(p.app.exitConfirmation()->noBounds());
    expect(!p.app.showingExitConfirmation()&&!p.app.quitRequested()&&!p.app.paused()&&p.app.timeTrial()==r&&r->ticks()==exitTick,"Exit No lost or failed to resume the same Time Trial");
}
void newGameBeforeWin(Preview& p) {
    const auto* r=p.app.timeTrial();p.click(60,170);expect(p.app.newGameConfirmation()&&p.app.paused(),"Playing Time Trial New Game skipped confirmation");
    p.click(p.app.newGameConfirmation()->noBounds());expect(p.app.timeTrial()==r&&!p.app.paused(),"New Game No lost Time Trial");
    p.click(60,170);p.click(p.app.newGameConfirmation()->yesBounds());
    expect(!p.app.showingTimeTrial()&&p.app.showingMenu()&&p.app.menuPage()==IntroPage::Main&&p.app.menuSelection()==0,"New Game Yes did not restore Main");
}
void enterName(Preview& p,const char* name) {
    expect(p.app.showingScoreName(),"Missing native qualifying Time Trial name dialog");p.event(key(SDLK_a,KMOD_CTRL));
    SDL_Event text{};text.type=SDL_TEXTINPUT;text.text.windowID=7;SDL_strlcpy(text.text.text,name,sizeof(text.text.text));p.event(text);
    expect(p.app.scoreName()->name()==name,"Time Trial name editor did not replace selected name");p.event(key(SDLK_RETURN));p.tick();
    expect(!p.app.showingScoreName()&&!p.app.paused(),"Time Trial score acceptance did not release modal pause");
}
void scenario(SDL_Renderer* renderer,const ImageLoader& resources,const std::filesystem::path& output) {
    Preview p(renderer,resources,output);const auto* actor=&p.app.sidebarAnnouncer();
    for(int difficulty=1;difficulty<=3;++difficulty) {
        const auto starts=p.audio.count(MusicCue::GameStart);p.start(difficulty);
        expect(p.audio.count(MusicCue::GameStart)==starts+1&&&p.app.sidebarAnnouncer()==actor,"Ordinary start omitted GameStart or recreated shared Sidebar actor");
        if(difficulty==1) { controls(p); }if(difficulty<3) { newGameBeforeWin(p); }
    }
    const auto winMusic=p.audio.count(MusicCue::TimeTrialWin),playingMusic=p.audio.count(MusicCue::TimeTrial);
    p.clearWithRealShot();const auto elapsed=p.game().elapsedTicks();
    expect(p.audio.count(MusicCue::TimeTrialWin)==winMusic+1&&p.audio.count(MusicCue::TimeTrial)==playingMusic+1,"Time Trial first shot/win used the wrong native music transition");
    expect(!p.app.endScreen()&&!p.app.timeTrialEndScreen()&&!p.app.showingScoreName(),"Time Trial fabricated early or Stomped results");
    const auto pop=p.audio.count("inchypop"),voice=p.audio.count("xgameover");
    p.tick(124);expect(p.game().winTicks()==124&&p.audio.count("inchypop")==pop,"Win Inchy popped before 125 postwin updates");
    p.tick();expect(p.audio.count("inchypop")==pop+1,"Win Inchy omitted tick125 pop");p.tick(49);
    expect(p.audio.count("xgameover")==voice,"Win voice preceded tick175");p.tick();expect(p.audio.count("xgameover")==voice+1,"Win voice omitted tick175");
    p.event(key(SDLK_p));p.tick(10);expect(p.game().winTicks()==175,"Pause advanced native win countdown");p.event(key(SDLK_p));
    p.tick(174);expect(p.game().winTicks()==349&&!p.app.timeTrialEndScreen()&&!p.app.showingScoreName(),"Time Trial results appeared before tick350");
    p.tick();expect(p.app.timeTrialEndScreen()&&p.app.timeTrialEndScreen()->offset()==-480&&p.app.showingScoreName(),"Tick350 did not create offscreen results before qualifying name entry");
    expect(p.app.timeTrialEndScreen()->stats().score()==elapsed&&p.app.timeTrialEndScreen()->stats().broken==3&&
        p.app.timeTrialEndScreen()->stats().maxRows==15&&p.game().elapsedTicks()==elapsed,"Time Trial results lost native signed time/row high-water statistics");
    p.capture("time-trial-menu-score-name.bmp");p.tick(30);
    expect(p.app.timeTrialEndScreen()->offset()==-480&&p.game().winTicks()==350,"Score name modal advanced result slide or gameplay");enterName(p,"TT Pilot");
    const auto entry=p.app.scores().tables[3].entries[0];
    expect(entry.name=="TT Pilot"&&entry.score==elapsed&&entry.tag!=-1,"Time Trial high score used another table, unsigned score or stale tag");
    std::ifstream file(p.scoreDirectory()/"timetrial.hs",std::ios::binary);const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(file)),{});
    const auto saved=HighScoreTable::parse(HighScoreMode::TimeTrial,bytes);
    expect(bytes.size()==140&&saved.entries[0].name==entry.name&&saved.entries[0].score==entry.score&&loadLastScoreName(p.scoreDirectory())==entry.name,"Time Trial accepted score/name did not persist native HS records");
    p.tick();expect(p.app.timeTrialEndScreen()->offset()==-431,"Result panel slid on its creation/modal-removal update or used wrong float rounding");
    const auto endTicks=p.game().ticks();p.event(key(SDLK_ESCAPE));p.tick();
    expect(p.game().paused()&&p.app.timeTrialEndScreen()->offset()==-387&&p.game().ticks()==endTicks,"Native results branch did not precede manual pause");p.event(key(SDLK_ESCAPE));
    p.click(80,260);expect(p.app.showingOptions(),"Results Options did not open");const auto bounds=p.app.options()->bounds();p.click(bounds.x+100,bounds.y+185);
    expect(p.app.highScores()&&p.app.highScores()->scores().tables[3].entries[0].name=="TT Pilot","Options High Scores omitted accepted Time Trial result");
    p.capture("time-trial-menu-high-scores.bmp");p.event(key(SDLK_ESCAPE));p.tick();p.event(key(SDLK_ESCAPE));p.tick();
    expect(!p.app.showingOptions()&&!p.app.showingHighScores()&&!p.app.paused(),"High Scores/Options closure left results suspended");
    p.tick(100);expect(p.app.timeTrialEndScreen()->offset()==0,"Time Trial results did not settle at native origin");p.capture("time-trial-menu-results.bmp");
    const auto replay=p.app.timeTrialEndScreen()->replayBounds();const auto starts=p.audio.count(MusicCue::GameStart);
    p.event(mouse(SDL_MOUSEBUTTONDOWN,replay.x+5,replay.y+5));p.event(focus(false));p.tick(10);p.event(focus(true));
    p.event(mouse(SDL_MOUSEBUTTONUP,replay.x+5,replay.y+5));p.tick();expect(p.game().won(),"Focus recovery activated captured Replay");
    SDL_Delay(2);p.rawClick(replay.x+5,replay.y+5);expect(p.game().won(),"Replay constructed a game inside callback");p.tick();
    expect(p.app.showingTimeTrial()&&!p.game().won()&&!p.game().started()&&p.game().gameTime()==0&&p.app.difficulty()==3&&
        p.game().field().rows==15&&!p.app.timeTrialEndScreen()&&p.audio.count(MusicCue::GameStart)==starts,"Replay did not create fresh same-difficulty game without Intro jingle");
    p.capture("time-trial-menu-replay.bmp");for(unsigned i=0;i<2000&&(!p.game().ready()||!p.game().shots().loaded());++i) { p.tick(); }
    expect(p.game().ready()&&p.game().shots().loaded(),"Replay did not finish native entrance");p.clearWithRealShot();p.tick(350);
    expect(p.app.showingScoreName(),"Fresh replay tag was incorrectly deduplicated against prior result");p.event(key(SDLK_ESCAPE));p.tick();
    expect(!p.app.showingScoreName()&&p.app.scores().tables[3].entries[0].name=="TT Pilot","Cancelled replay name changed saved high scores");
    p.click(60,170);expect(!p.app.showingTimeTrial()&&!p.app.showingNewGameConfirmation()&&p.app.menuPage()==IntroPage::Main&&p.app.menuSelection()==0,"Won Time Trial New Game did not return directly to Main");
    p.start(1);p.click(60,430);expect(p.app.exitConfirmation()!=nullptr,"Fresh Time Trial Exit omitted confirmation");p.click(p.app.exitConfirmation()->yesBounds());
    expect(p.app.quitRequested(),"Time Trial Exit Yes did not request application quit");
    expect(!std::filesystem::exists(output/"unused.dsv"),"Unsupported Time Trial Save wrote a Stomped file");
}
}
int main(int argc,char** argv) {
    try {
        expect(argc==3,"Expected data directory and output directory");SDL_SetMainReady();expect(SDL_Init(0)==0,SDL_GetError());
        struct Quit { ~Quit() { SDL_Quit(); } } quit;
        std::unique_ptr<SDL_Surface,decltype(&SDL_FreeSurface)> surface(SDL_CreateRGBSurfaceWithFormat(0,640,480,32,SDL_PIXELFORMAT_ARGB8888),SDL_FreeSurface);
        expect(bool(surface),SDL_GetError());std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)> renderer(SDL_CreateSoftwareRenderer(surface.get()),SDL_DestroyRenderer);
        expect(bool(renderer),SDL_GetError());const ImageLoader resources(std::filesystem::u8path(argv[1]));
        const auto output=std::filesystem::u8path(argv[2]);std::filesystem::create_directories(output);scenario(renderer.get(),resources,output);
        std::cout<<"Ordinary Time Trial main-menu difficulties, real clear/win, audio, results, persisted name, modals and replay passed\n";return 0;
    } catch(const std::exception& e) { std::cerr<<e.what()<<'\n';return 1; }
}
