#include "endless_host.h"
#include "endless_view.h"
#include "endless_end_screen.h"
#include "inchy_sidebar_view.h"
#include <stdexcept>

struct EndlessHost::Impl : Sexy::ButtonListener {
    SDL_Renderer* renderer;
    Uint32 windowId;
    const ImageLoader& resources;
    Properties properties;
    HighScoreTable scores;
    std::shared_ptr<ComboAnnouncements> actor;
    InchySidebarView actorView;
    EndlessRuntime runtime;
    EndlessView view;
    UiImage sidebar,buttons,pauseImages;
    AtlasButton newGame,options,exit,pause,save;
    WidgetHost controls;
    std::unique_ptr<EndlessEndScreen> end;
    AudioSink* audio=nullptr;
    int pointerX=250,pointerY=0,skill;
    bool modal=false,inputActive=false,focused=true,newRequest=false,exitRequest=false,optionsRequest=false,replayRequest=false,resultsRequest=false,saveRequest=false;
    Impl(SDL_Renderer* r,Uint32 id,const ImageLoader& source,EggRandom random,int difficulty,std::shared_ptr<ComboAnnouncements> sharedActor,HighScoreTable table)
        : Impl(r,id,source,EndlessRuntime(difficulty,std::move(random),false),std::move(sharedActor),std::move(table),false) {}
    Impl(SDL_Renderer* r,Uint32 id,const ImageLoader& source,EndlessRuntime game,std::shared_ptr<ComboAnnouncements> sharedActor,HighScoreTable table,bool restored)
        : renderer(r),windowId(id),resources(source),properties(Properties::parse(source.readText("properties/default.xml"))),scores(std::move(table)),
          actor(sharedActor ? sharedActor : std::make_shared<ComboAnnouncements>()),actorView(r,source),runtime(std::move(game)),view(r,source),
          sidebar(r,source.load("images/sidebar")),buttons(r,source.load("images/sidebarbuttons",false)),pauseImages(r,source.load("images/pausebuttons",false)),
          newGame(0,*this,buttons,{0,0,102,52},{103,0,102,52}),options(1,*this,buttons,{207,0,89,32},{207,34,89,33}),
          exit(2,*this,buttons,{0,53,97,29},{98,53,97,29}),pause(3,*this,pauseImages,{0,0,25,24},{25,0,25,24}),
          save(4,*this,pauseImages,{100,0,25,24},{125,0,25,24}),controls(id),skill(runtime.difficulty())
    {
        if(scores.mode!=HighScoreMode::Endless) { throw std::invalid_argument("Endless requires its own high-score table"); }
        if(runtime.isTutorial() || runtime.motion().phase()==EndlessMotion::Phase::GameOver) { throw std::invalid_argument("Cannot restore finished/Tutorial Endless"); }
        runtime.setAudio(nullptr);
        const auto aim=runtime.aimPoint();pointerX=aim.first;pointerY=aim.second;
        view.configureScore(runtime);
        if(!sharedActor) { actor->enableBlink(); }
        if(!restored) { actor->show(100); }
        pause.setCrops({runtime.paused()?50:0,0,25,24},{runtime.paused()?75:25,0,25,24});
        newGame.Resize(24,148,104,54);options.Resize(31,243,91,34);exit.Resize(26,414,97,31);
        pause.Resize(98,285,26,25);save.Resize(32,285,26,25);
        controls.add(newGame);controls.add(options);controls.add(exit);controls.add(pause);controls.add(save);
    }
    ~Impl() { runtime.setAudio(nullptr); }
    bool canSave() const { return !end && !runtime.isTutorial() && runtime.motion().phase()!=EndlessMotion::Phase::GameOver; }
    bool pending() const { return newRequest || exitRequest || optionsRequest || replayRequest || saveRequest; }
    void cancelInput(bool suspend=true) {
        inputActive=false;controls.setFocused(false);if(end) { end->suspendInput(); }
        if(suspend) { runtime.suspendAudio(true); }
    }
    void togglePause() {
        runtime.setPaused(!runtime.paused());
        pause.setCrops({runtime.paused()?50:0,0,25,24},{runtime.paused()?75:25,0,25,24});cancelInput(false);
    }
    void ButtonDepress(int id) override {
        if(id==0) { newRequest=true; }else if(id==1) { optionsRequest=true; }else if(id==2) { exitRequest=true; }
        else if(id==3) { togglePause(); }
        else if(id==4) {
            if(canSave()) { saveRequest=true; }
            else if(audio) { audio->sound("whirleyhit"); }
        }

    }
    bool event(const SDL_Event& e,bool active) {
        focused=active;
        controls.setFocused(focused && !modal);
        if(!focused || modal) { cancelInput();return false; }
        inputActive=true;runtime.suspendAudio(pending());if(pending()) { return true; }
        if(e.type==SDL_KEYDOWN && e.key.windowID==windowId && !e.key.repeat &&
            (e.key.keysym.sym==SDLK_ESCAPE || e.key.keysym.sym==SDLK_SPACE || e.key.keysym.sym==SDLK_p)) { togglePause();return true; }
        controls.handleEvent(e);if(pending()) { runtime.suspendAudio(true);return true; }
        if(end) {
            end->handleEvent(e,true);if(end->takeReplayRequest()) { replayRequest=true;runtime.suspendAudio(true); }return true;
        }
        if(e.type==SDL_MOUSEMOTION && e.motion.windowID==windowId && e.motion.x>=150 && e.motion.x<640) {
            pointerX=e.motion.x-150;pointerY=e.motion.y;runtime.aim(pointerX,pointerY);return true;
        }
        if(e.type==SDL_MOUSEBUTTONDOWN && e.button.windowID==windowId && e.button.button==SDL_BUTTON_LEFT &&
            e.button.x>=150 && e.button.x<640 && e.button.y>=0 && e.button.y<480) {
            pointerX=e.button.x-150;pointerY=e.button.y;runtime.aim(pointerX,pointerY);
            const bool started=runtime.shots().started();const auto shot=runtime.click();
            if(audio && shot.accepted && !started) { audio->music(MusicCue::Endless); }
            if(audio && shot.flightId) { audio->sound("rubbershot"); }
            return true;
        }
        if(e.type==SDL_MOUSEBUTTONUP && e.button.windowID==windowId && e.button.x>=150 && e.button.x<640) { return true; }
        return controls.cursorKind()!=0;
    }
    void update();
    void draw(const SidebarPainter&);
};
void EndlessHost::Impl::update()
{
    if(!focused || modal || pending() || (runtime.paused() && !end)) { return; }
    const auto random=runtime.visualRandom();
    actor->update([this](unsigned rank) { if(audio) { audio->sound(ComboAnnouncements::sound(rank)); } },
        [&] { return random->Next(); },[this] { return runtime.beginThunderbolt(); });
    controls.update();
    // Native game306 branches before the manual-pause test.
    if(end) { end->update();if(end->takeReplayRequest()) { replayRequest=true; }return; }
    const auto phase=runtime.motion().phase();const auto before=runtime.ticks();runtime.update();
    if(runtime.ticks()==before) { return; }
    view.update((runtime.bonusMask()&1)!=0);
    for(auto rank:runtime.comboAnnouncements()) { actor->request(rank); }
    if(phase==EndlessMotion::Phase::Playing && runtime.motion().phase()!=phase) { actor->hide(); }
    if(phase!=EndlessMotion::Phase::GameOver && runtime.motion().phase()==EndlessMotion::Phase::GameOver && audio) {
        audio->sound("footlands");audio->music(MusicCue::GameOver);
    }
    if(runtime.motion().phase()==EndlessMotion::Phase::GameOver) {
        if(runtime.gameOverTicks()>=350) {
            end=std::make_unique<EndlessEndScreen>(renderer,windowId,resources,properties,
                EndlessEndStats{runtime.gameTime(),runtime.babiesHatched(),runtime.whirleysShot(),runtime.score(),runtime.bestCombo(),std::size_t(runtime.scoreRank())},scores);
            end->setAudio(audio);resultsRequest=true;runtime.setResultsAudio(true);
        }
    }
}
void EndlessHost::Impl::draw(const SidebarPainter& painter)
{
    view.draw(runtime,pointerX,pointerY,end ? std::function<void(SDL_Point)>{[this](SDL_Point p) { end->drawPanel(p); }} : std::function<void(SDL_Point)>{});
    SdlUiGraphics screen(renderer);
    for(const auto r:{SDL_Rect{24,148,104,54},SDL_Rect{31,243,91,34},SDL_Rect{26,414,97,31},SDL_Rect{98,285,26,25},SDL_Rect{32,285,26,25}}) {
        screen.DrawImage(sidebar.texture(),r,r.x,r.y);
    }
    controls.draw(renderer);
    if(painter) { painter(screen); }else { actorView.draw(screen,*actor); }
    if(end) { end->drawReplay(); }
}
EndlessHost::EndlessHost(SDL_Renderer* r,Uint32 id,const ImageLoader& resources,EggRandom random,int skill,std::shared_ptr<ComboAnnouncements> actor,HighScoreTable scores)
    : impl_(std::make_unique<Impl>(r,id,resources,std::move(random),skill,std::move(actor),std::move(scores))) {}
EndlessHost::EndlessHost(SDL_Renderer* r,Uint32 id,const ImageLoader& resources,EndlessRuntime game,std::shared_ptr<ComboAnnouncements> actor,HighScoreTable scores)
    : impl_(std::make_unique<Impl>(r,id,resources,std::move(game),std::move(actor),std::move(scores),true)) {}
EndlessHost::~EndlessHost()=default;
bool EndlessHost::handleEvent(const SDL_Event& e,bool focused) { return impl_->event(e,focused); }
void EndlessHost::update() { impl_->update(); }
void EndlessHost::draw(const SidebarPainter& painter) { impl_->draw(painter); }
void EndlessHost::suspendInput() { impl_->cancelInput(); }
void EndlessHost::setAudio(AudioSink* audio) { impl_->runtime.setAudio(audio);impl_->audio=audio;impl_->controls.setAudio(audio);if(impl_->end) { impl_->end->setAudio(audio); } }
void EndlessHost::setModalPaused(bool value) {
    impl_->modal=value;impl_->runtime.suspendAudio(value || !impl_->focused || impl_->pending());
    if(value) { impl_->cancelInput(); }
}
bool EndlessHost::paused() const { return impl_->modal || (impl_->runtime.paused() && !impl_->end); }
EndlessRuntime& EndlessHost::game() { return impl_->runtime; }
const EndlessRuntime& EndlessHost::game() const { return impl_->runtime; }
const EndlessEndScreen* EndlessHost::results() const { return impl_->end.get(); }
bool EndlessHost::resultsBegan() const { return bool(impl_->end); }
bool EndlessHost::takeResultsRequest() { const bool v=impl_->resultsRequest;impl_->resultsRequest=false;return v; }
void EndlessHost::setScores(HighScoreTable scores) {
    if(scores.mode!=HighScoreMode::Endless) { throw std::invalid_argument("Endless requires its own high-score table"); }
    if(impl_->end) { impl_->end->setScores(scores); }impl_->scores=std::move(scores);
}
int EndlessHost::difficulty() const { return impl_->skill; }
EggRandom EndlessHost::randomState() const { return impl_->runtime.randomState(); }
bool EndlessHost::takeNewGameRequest() { const bool v=impl_->newRequest;impl_->newRequest=false;return v; }
bool EndlessHost::takeExitRequest() { const bool v=impl_->exitRequest;impl_->exitRequest=false;return v; }
bool EndlessHost::takeOptionsRequest() { const bool v=impl_->optionsRequest;impl_->optionsRequest=false;return v; }
bool EndlessHost::takeReplayRequest() { const bool v=impl_->replayRequest;impl_->replayRequest=false;return v; }
bool EndlessHost::canSave() const { return impl_->canSave(); }
bool EndlessHost::takeSaveRequest() { const bool v=impl_->saveRequest;impl_->saveRequest=false;return v; }
int EndlessHost::cursorKind() const {
    if(impl_->modal || !impl_->inputActive || impl_->pending()) { return 0; }
    return impl_->controls.cursorKind() || (impl_->end && impl_->end->cursorKind()) ? 1 : 0;
}
