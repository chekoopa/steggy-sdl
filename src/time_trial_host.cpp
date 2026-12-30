#include "time_trial_host.h"
#include "time_trial_view.h"
#include "time_trial_end_screen.h"
#include "inchy_sidebar_view.h"
#include <stdexcept>

struct TimeTrialHost::Impl : Sexy::ButtonListener {
    SDL_Renderer* renderer;
    Uint32 windowId;
    const ImageLoader& resources;
    Properties properties;
    HighScoreTable scores;
    std::shared_ptr<ComboAnnouncements> actor;
    InchySidebarView actorView;
    TimeTrialRuntime runtime;
    TimeTrialView view;
    UiImage sidebar,buttons,pauseImages;
    AtlasButton newGame,options,exit,pause,save;
    WidgetHost controls;
    std::unique_ptr<TimeTrialEndScreen> end;
    AudioSink* audio=nullptr;
    int pointerX=250,pointerY=0;
    bool modal=false,inputActive=false,newRequest=false,exitRequest=false,optionsRequest=false,replayRequest=false,resultsRequest=false,saveRequest=false;
    Impl(SDL_Renderer* r,Uint32 id,const ImageLoader& source,EggRandom random,int skill,std::shared_ptr<ComboAnnouncements> sharedActor,HighScoreTable table)
        : Impl(r,id,source,TimeTrialRuntime(skill,std::move(random)),std::move(sharedActor),std::move(table),false) {}
    Impl(SDL_Renderer* r,Uint32 id,const ImageLoader& source,TimeTrialRuntime game,std::shared_ptr<ComboAnnouncements> sharedActor,HighScoreTable table,bool restored)
        : renderer(r),windowId(id),resources(source),properties(Properties::parse(source.readText("properties/default.xml"))),scores(std::move(table)),
          actor(sharedActor ? sharedActor : std::make_shared<ComboAnnouncements>()),actorView(r,source),runtime(std::move(game)),view(r,source),
          sidebar(r,source.load("images/sidebar")),buttons(r,source.load("images/sidebarbuttons",false)),pauseImages(r,source.load("images/pausebuttons",false)),
          newGame(0,*this,buttons,{0,0,102,52},{103,0,102,52}),options(1,*this,buttons,{207,0,89,32},{207,34,89,33}),
          exit(2,*this,buttons,{0,53,97,29},{98,53,97,29}),pause(3,*this,pauseImages,{0,0,25,24},{25,0,25,24}),
          save(4,*this,pauseImages,{100,0,25,24},{125,0,25,24}),controls(id)
    {
        if(scores.mode!=HighScoreMode::TimeTrial) { throw std::invalid_argument("Time Trial requires its own high-score table"); }
        if(runtime.isTutorial()) { throw std::invalid_argument("Ordinary Time Trial cannot restore a Tutorial game"); }
        const auto aim=runtime.aimPoint();pointerX=aim.first;pointerY=aim.second;
        if(!sharedActor) { actor->enableBlink(); }
        if(!restored) { actor->show(100); }
        pause.setCrops({runtime.paused()?50:0,0,25,24},{runtime.paused()?75:25,0,25,24});
        newGame.Resize(24,148,104,54);options.Resize(31,243,91,34);exit.Resize(26,414,97,31);
        pause.Resize(98,285,26,25);save.Resize(32,285,26,25);
        controls.add(newGame);controls.add(options);controls.add(exit);controls.add(pause);controls.add(save);
    }
    bool pending() const { return newRequest || exitRequest || optionsRequest || replayRequest || saveRequest; }
    void cancelInput() { inputActive=false;controls.setFocused(false);if(end) { end->suspendInput(); } }
    void togglePause() {
        runtime.setPaused(!runtime.paused());
        pause.setCrops({runtime.paused()?50:0,0,25,24},{runtime.paused()?75:25,0,25,24});cancelInput();
    }
    void ButtonDepress(int id) override {
        if(id==0) { newRequest=true; }else if(id==1) { optionsRequest=true; }else if(id==2) { exitRequest=true; }
        else if(id==3) { togglePause(); }
        else if(id==4) {
            if(runtime.won() || end) { if(audio) { audio->sound("whirleyhit"); } }
            else { saveRequest=true; }
        }
    }
    bool event(const SDL_Event& e,bool focused) {
        controls.setFocused(focused && !modal);
        if(!focused || modal) { cancelInput();return false; }
        inputActive=true;if(pending()) { return true; }
        if(e.type==SDL_KEYDOWN && e.key.windowID==windowId && !e.key.repeat &&
            (e.key.keysym.sym==SDLK_ESCAPE || e.key.keysym.sym==SDLK_SPACE || e.key.keysym.sym==SDLK_p)) { togglePause();return true; }
        controls.handleEvent(e);if(pending()) { return true; }
        if(end) {
            end->handleEvent(e,true);if(end->takeReplayRequest()) { replayRequest=true; }return true;
        }
        if(e.type==SDL_MOUSEMOTION && e.motion.windowID==windowId && e.motion.x>=150 && e.motion.x<640) {
            pointerX=e.motion.x-150;pointerY=e.motion.y;runtime.aim(pointerX,pointerY);return true;
        }
        if(e.type==SDL_MOUSEBUTTONDOWN && e.button.windowID==windowId && e.button.button==SDL_BUTTON_LEFT &&
            e.button.x>=150 && e.button.x<640 && e.button.y>=0 && e.button.y<480) {
            pointerX=e.button.x-150;pointerY=e.button.y;runtime.aim(pointerX,pointerY);
            const bool started=runtime.started();const auto shot=runtime.click();
            if(audio && shot.accepted && !started) { audio->music(MusicCue::TimeTrial); }
            if(audio && shot.flightId) { audio->sound("rubbershot"); }
            return true;
        }
        if(e.type==SDL_MOUSEBUTTONUP && e.button.windowID==windowId && e.button.x>=150 && e.button.x<640) { return true; }
        return controls.cursorKind()!=0;
    }
    void update();
    void draw(const SidebarPainter&);
};
void TimeTrialHost::Impl::update()
{
    if(modal || pending() || (runtime.paused() && !end)) { return; }
    const auto random=runtime.visualRandom();
    actor->update([this](unsigned rank) { if(audio) { audio->sound(ComboAnnouncements::sound(rank)); } },[&] { return random->Next(); });
    controls.update();
    // Native game306 goes straight to 405070 before the manual-pause test.
    // The game/particle clocks are stopped once the results exist.
    if(end) { end->update();if(end->takeReplayRequest()) { replayRequest=true; }return; }
    const bool won=runtime.won();const auto before=runtime.ticks();runtime.update();
    if(runtime.ticks()!=before) { view.update(false); }
    if(audio) { for(const auto& impact:runtime.impacts()) {
        // Same common projectile callbacks as Stomped::updateFlights; no
        // sound events are inferred from effect counts or Draw animation.
        if(impact.state==EggFlight::State::Detonated && impact.type==0) { audio->sound("explosion"); }
        else if(impact.state==EggFlight::State::Attached) {
            audio->sound("egglands");
            if(impact.resolution.matched.size()>=3) { audio->sound("breakegg");audio->sound("explosion"); }
        }
        for(const auto& egg:impact.resolution.matched) { if(egg.cell&0x100u) { audio->sound("mama1"); } }
    } }
    if(!won && runtime.won() && audio) { audio->music(MusicCue::TimeTrialWin); }
    if(runtime.won() && audio) {
        if(runtime.winTicks()==125) { audio->sound("inchypop"); }
        if(runtime.winTicks()==175) { audio->sound("xgameover"); }
    }
    if(runtime.won() && runtime.winTicks()>=350) {
        end=std::make_unique<TimeTrialEndScreen>(renderer,windowId,resources,properties,
            TimeTrialEndStats{runtime.elapsedTicks(),runtime.eggsBroken(),runtime.eggsDropped(),runtime.maximumRows(),runtime.field().difficulty},scores);
        end->setAudio(audio);resultsRequest=true;
        // Creation tick350 preserves native offset−480. First405070
        // easing/layout occurs on the following post-win update351.
    }
}
void TimeTrialHost::Impl::draw(const SidebarPainter& painter)
{
    view.draw(runtime,pointerX,pointerY,end ? std::function<void()>{[this] { end->drawPanel(); }} : std::function<void()>{});
    SdlUiGraphics screen(renderer);
    for(const auto r:{SDL_Rect{24,148,104,54},SDL_Rect{31,243,91,34},SDL_Rect{26,414,97,31},SDL_Rect{98,285,26,25},SDL_Rect{32,285,26,25}}) {
        screen.DrawImage(sidebar.texture(),r,r.x,r.y);
    }
    controls.draw(renderer);
    if(painter) { painter(screen); }else { actorView.draw(screen,*actor); }
    if(end) { end->drawReplay(); }
}
TimeTrialHost::TimeTrialHost(SDL_Renderer* r,Uint32 id,const ImageLoader& resources,EggRandom random,int skill,std::shared_ptr<ComboAnnouncements> actor,HighScoreTable scores)
    : impl_(std::make_unique<Impl>(r,id,resources,std::move(random),skill,std::move(actor),std::move(scores))) {}
TimeTrialHost::TimeTrialHost(SDL_Renderer* r,Uint32 id,const ImageLoader& resources,TimeTrialRuntime game,std::shared_ptr<ComboAnnouncements> actor,HighScoreTable scores)
    : impl_(std::make_unique<Impl>(r,id,resources,std::move(game),std::move(actor),std::move(scores),true)) {}
TimeTrialHost::~TimeTrialHost()=default;
bool TimeTrialHost::handleEvent(const SDL_Event& e,bool focused) { return impl_->event(e,focused); }
void TimeTrialHost::update() { impl_->update(); }
void TimeTrialHost::draw(const SidebarPainter& painter) { impl_->draw(painter); }
void TimeTrialHost::suspendInput() { impl_->cancelInput(); }
void TimeTrialHost::setAudio(AudioSink* audio) { impl_->audio=audio;impl_->controls.setAudio(audio);if(impl_->end) { impl_->end->setAudio(audio); } }
void TimeTrialHost::setModalPaused(bool value) { impl_->modal=value;if(value) { impl_->cancelInput(); } }
bool TimeTrialHost::paused() const { return impl_->modal || (impl_->runtime.paused() && !impl_->end); }
TimeTrialRuntime& TimeTrialHost::game() { return impl_->runtime; }
const TimeTrialRuntime& TimeTrialHost::game() const { return impl_->runtime; }
const TimeTrialEndScreen* TimeTrialHost::results() const { return impl_->end.get(); }
bool TimeTrialHost::resultsBegan() const { return bool(impl_->end); }
bool TimeTrialHost::takeResultsRequest() { const bool v=impl_->resultsRequest;impl_->resultsRequest=false;return v; }
void TimeTrialHost::setScores(HighScoreTable scores) {
    if(scores.mode!=HighScoreMode::TimeTrial) { throw std::invalid_argument("Time Trial requires its own high-score table"); }
    if(impl_->end) { impl_->end->setScores(scores); }impl_->scores=std::move(scores);
}
int TimeTrialHost::difficulty() const { return impl_->runtime.field().difficulty; }
EggRandom TimeTrialHost::randomState() const { return impl_->runtime.randomState(); }
bool TimeTrialHost::takeNewGameRequest() { const bool v=impl_->newRequest;impl_->newRequest=false;return v; }
bool TimeTrialHost::takeExitRequest() { const bool v=impl_->exitRequest;impl_->exitRequest=false;return v; }
bool TimeTrialHost::takeOptionsRequest() { const bool v=impl_->optionsRequest;impl_->optionsRequest=false;return v; }
bool TimeTrialHost::takeReplayRequest() { const bool v=impl_->replayRequest;impl_->replayRequest=false;return v; }
bool TimeTrialHost::takeSaveRequest() { const bool v=impl_->saveRequest;impl_->saveRequest=false;return v; }
int TimeTrialHost::cursorKind() const {
    if(impl_->modal || !impl_->inputActive || impl_->pending()) { return 0; }
    return impl_->controls.cursorKind() || (impl_->end && impl_->end->cursorKind()) ? 1 : 0;
}
