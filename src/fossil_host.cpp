#include "fossil_host.h"
#include "fossil_view.h"
#include "fossil_end_screen.h"
#include "fossil_snapshot.h"
#include "inchy_sidebar_view.h"
#include "inchy_intro_view.h"
#include <stdexcept>

namespace {
const FossilRoundConfig& restoredConfig(const RestoredFossil& state)
{
    if(!state.game||!state.sidebarActor||state.game->isTutorial()||state.game->campaignComplete()||
        state.game->lost()) { throw std::invalid_argument("Unsupported restored Fossil game"); }
    return state.game->field().config;
}
RestoredFossil freshFossil(const ImageLoader& resources,EggRandom random,FossilMode mode,std::shared_ptr<ComboAnnouncements> actor)
{
    const auto config=initialFossilRound(mode);
    if(!actor) { actor=std::make_shared<ComboAnnouncements>();actor->enableBlink(); }
    return {std::make_unique<FossilRuntime>(config,loadFossilFragmentImages(resources,config).footprint,std::move(random)),std::move(actor),0,{}};
}
}

struct FossilHost::Impl : Sexy::ButtonListener {
    SDL_Renderer* renderer;
    Uint32 windowId;
    const ImageLoader& resources;
    Properties properties;
    HighScoreTable scores;
    std::shared_ptr<ComboAnnouncements> actor;
    InchySidebarView actorView;
    std::unique_ptr<FossilSession> session;
    FossilRuntime& game() { return session->runtime(); }
    FossilView view;
    InchyIntroView inchy;
    UiImage sidebar,buttons,pauseImages,gameOver;
    AtlasButton newGame,options,exit,pause,save;
    WidgetHost controls;
    std::unique_ptr<FossilEndScreen> end;
    AudioSink* audio=nullptr;
    int pointerX=250,pointerY=0;
    unsigned endTicks=0;
    bool firstShot=false,terminal=false,focused=false;
    bool modal=false,inputActive=false,newRequest=false,exitRequest=false,optionsRequest=false,replayRequest=false,resultsRequest=false,saveRequest=false;
    Impl(SDL_Renderer* r,Uint32 id,const ImageLoader& source,EggRandom random,FossilMode mode,std::shared_ptr<ComboAnnouncements> sharedActor,HighScoreTable table)
        : Impl(r,id,source,freshFossil(source,std::move(random),mode,std::move(sharedActor)),std::move(table),false) {}
    Impl(SDL_Renderer* r,Uint32 id,const ImageLoader& source,RestoredFossil state,HighScoreTable table,bool restored)
        : renderer(r),windowId(id),resources(source),properties(Properties::parse(source.readText("properties/default.xml"))),scores(std::move(table)),
          actor(state.sidebarActor),actorView(r,source),view(r,source,restoredConfig(state)),inchy(r,source),
          sidebar(r,source.load("images/sidebar")),buttons(r,source.load("images/sidebarbuttons",false)),pauseImages(r,source.load("images/pausebuttons",false)),gameOver(r,source.load("images/gameover")),
          newGame(0,*this,buttons,{0,0,102,52},{103,0,102,52}),options(1,*this,buttons,{207,0,89,32},{207,34,89,33}),
          exit(2,*this,buttons,{0,53,97,29},{98,53,97,29}),pause(3,*this,pauseImages,{0,0,25,24},{25,0,25,24}),
          save(4,*this,pauseImages,{100,0,25,24},{125,0,25,24}),controls(id)
    {
        if(scores.mode!=HighScoreMode::Fossil) { throw std::invalid_argument("Fossil requires its own high-score table"); }
        session=std::make_unique<FossilSession>(std::move(state.game),
            [this](const FossilMuseumCollection& state) { auto m=std::make_unique<FossilMuseum>(renderer,windowId,resources,state);m->setAudio(audio);return m; },
            [this](const FossilRoundConfig& round) { return loadFossilFragmentImages(resources,round).footprint; });
        session->restoreCampaignState(state.campaign);firstShot=state.campaign.firstMusicStarted;
        const auto aim=game().aimPoint();pointerX=aim.first;pointerY=aim.second;
        view.configureScore(game());if(!restored) { actor->show(100); }
        pause.setCrops({game().paused()?50:0,0,25,24},{game().paused()?75:25,0,25,24});
        newGame.Resize(24,148,104,54);options.Resize(31,243,91,34);exit.Resize(26,414,97,31);pause.Resize(98,285,26,25);save.Resize(32,285,26,25);
        controls.add(newGame);controls.add(options);controls.add(exit);controls.add(pause);controls.add(save);
        game().setBeforeCommonUpdate([this] {
            if(game().phase()!=FossilRuntime::Phase::GameOver) { return; }
            ++endTicks;
            if(audio&&endTicks==125) { audio->sound("inchypop"); }
            if(audio&&endTicks==175) { audio->sound("xgameover"); }
        });
    }
    ~Impl() { game().setAudio(nullptr); }
    bool pending() const { return newRequest || exitRequest || optionsRequest || replayRequest || saveRequest; }
    bool canSave() { return !end&&!game().lost()&&!game().campaignComplete()&&!game().isTutorial(); }
    void cancelInput(bool museum=true,bool suspend=true) { inputActive=false;controls.setFocused(false);if(end) { end->suspendInput(); }if(museum) { session->handleMuseumEvent(SDL_Event{},false,true); }if(suspend) { game().suspendAudio(true); } }
    void togglePause() {
        game().setPaused(!game().paused());
        pause.setCrops({game().paused()?50:0,0,25,24},{game().paused()?75:25,0,25,24});cancelInput(false,false);
    }
    void ButtonDepress(int id) override {
        if(id==0) { newRequest=true; }else if(id==1) { optionsRequest=true; }else if(id==2) { exitRequest=true; }
        else if(id==3) { togglePause(); }
        else if(id==4) { if(canSave()) { saveRequest=true; }else if(audio) { audio->sound("whirleyhit"); } }
    }
    bool completed() { return game().phase()==FossilRuntime::Phase::GameOver||terminal; }
    void museumMusic(bool wasOpen) {
        const bool open=session->museum()!=nullptr;
        if(audio&&!completed()&&open!=wasOpen) { audio->music(open?MusicCue::FossilMuseumOpen:MusicCue::FossilMuseumClose); }
    }
    bool event(const SDL_Event& e,bool active) {
        focused=active;
        controls.setFocused(focused && !modal);
        if(!focused || modal) { cancelInput();return false; }
        if((e.type==SDL_MOUSEMOTION&&e.motion.windowID!=windowId)||
            ((e.type==SDL_MOUSEBUTTONDOWN||e.type==SDL_MOUSEBUTTONUP)&&e.button.windowID!=windowId)||
            (e.type==SDL_MOUSEWHEEL&&e.wheel.windowID!=windowId)) { return false; }
        inputActive=true;game().suspendAudio(pending());if(pending()) { return true; }
        if(e.type==SDL_KEYDOWN&&e.key.windowID==windowId&&!e.key.repeat&&e.key.keysym.sym==SDLK_m) {
            const bool open=session->museum()!=nullptr;session->openMuseum(true);museumMusic(open);return true;
        }
        if(e.type==SDL_KEYDOWN && e.key.windowID==windowId && !e.key.repeat &&
            (e.key.keysym.sym==SDLK_ESCAPE || e.key.keysym.sym==SDLK_SPACE || e.key.keysym.sym==SDLK_p)) { togglePause();return true; }
        controls.handleEvent(e);if(pending()) { game().suspendAudio(true);return true; }
        const bool wasOpen=session->museum()!=nullptr;
        if(session->handleMuseumEvent(e,true,true)) {
            museumMusic(wasOpen);
            if(session->museum()&&session->museum()->takeRexStartRequest()&&audio) { audio->music(MusicCue::FossilRex); }
            return true;
        }
        if(end) {
            end->handleEvent(e,true);if(end->takeReplayRequest()) { replayRequest=true;game().suspendAudio(true); }return true;
        }
        if(e.type==SDL_MOUSEMOTION && e.motion.windowID==windowId && e.motion.x>=150 && e.motion.x<640) {
            pointerX=e.motion.x-150;pointerY=e.motion.y;game().aim(pointerX,pointerY);return true;
        }
        if(e.type==SDL_MOUSEBUTTONDOWN && e.button.windowID==windowId && e.button.button==SDL_BUTTON_LEFT &&
            e.button.x>=150 && e.button.x<640 && e.button.y>=0 && e.button.y<480) {
            pointerX=e.button.x-150;pointerY=e.button.y;game().aim(pointerX,pointerY);
            const auto shot=game().click();
            if(shot.accepted&&!firstShot) { firstShot=true;if(audio) { audio->music(MusicCue::Fossil);audio->music(MusicCue::FossilTail); } }
            if(audio && shot.flightId) { audio->sound("rubbershot"); }
            return true;
        }
        if(e.type==SDL_MOUSEBUTTONUP && e.button.windowID==windowId && e.button.x>=150 && e.button.x<640) { return true; }
        return controls.cursorKind()!=0;
    }
    void update();
    void beginResults();
    void draw(const SidebarPainter&);
};
void FossilHost::Impl::beginResults() {
    end=std::make_unique<FossilEndScreen>(renderer,windowId,resources,properties,
        FossilEndStats{game().gameTime(),game().babiesHatched(),game().fossilsAssembled(),game().score(),game().bestCombo(),std::size_t(game().scoreRank())},scores);
    end->setAudio(audio);resultsRequest=true;game().setResultsAudio(true);
}
void FossilHost::Impl::update() {
    if(!focused||modal||pending()) { return; }
    const bool wasOpen=session->museum()!=nullptr;
    // Results306 takes precedence over manual pause336.
    if(end) {
        actor->update([this](unsigned rank) { if(audio) { audio->sound(ComboAnnouncements::sound(rank)); } },[this] { return game().visualRandom()->Next(); },[this] { return game().beginThunderbolt(); });
        session->updateMuseum(game().paused()||game().scriptGates().countdown336>0);
        controls.update();end->update();if(end->takeReplayRequest()) { replayRequest=true; }return;
    }
    if(game().paused()||game().scriptGates().countdown336>0) { session->update(true);museumMusic(wasOpen);return; }
    actor->update([this](unsigned rank) { if(audio) { audio->sound(ComboAnnouncements::sound(rank)); } },[this] { return game().visualRandom()->Next(); },[this] { return game().beginThunderbolt(); });
    controls.update();
    const auto oldPhase=game().phase();const auto before=game().ticks();session->update(true);
    if(session->campaignComplete()) {
        terminal=true;if(audio) { audio->music(MusicCue::FossilWin); }
        game().updateEnding();endTicks=1;beginResults();return;
    }
    museumMusic(wasOpen);
    if(game().ticks()==before) { return; }
    view.update((game().bonusMask()&1)!=0);
    for(const auto rank:game().comboAnnouncements()) { actor->request(rank); }
    if(oldPhase==FossilRuntime::Phase::Playing&&game().phase()!=oldPhase) { actor->hide(); }
    if(oldPhase!=FossilRuntime::Phase::GameOver&&game().phase()==FossilRuntime::Phase::GameOver) {
        endTicks=0;if(audio) { audio->sound("footlands");audio->music(MusicCue::GameOver); }
    }else if(oldPhase==FossilRuntime::Phase::GameOver) {
        if(endTicks>=350) { beginResults(); }
    }
}
void FossilHost::Impl::draw(const SidebarPainter& painter) {
    view.setMuseumButtonPose(session->museumButtonHovered(),session->museumButtonPressed());
    view.draw(game(),pointerX,pointerY,[this](SdlUiGraphics& g,SDL_Point recoil) {
        if(end) { end->drawPanel(recoil); }
        if(game().phase()==FossilRuntime::Phase::GameOver||terminal) {
            // Terminal variant2 starts with body1/timer175. Its one Update
            // leaves body1/timer174, without a mouth; results freeze that pose.
            inchy.draw(g,40,60,terminal?InchyIntroKind::Silent:InchyIntroKind::GameOver,terminal?0:endTicks);
        }
        if(!end&&game().phase()==FossilRuntime::Phase::GameOver&&game().gameOverAlpha()) {
            const auto bounds=gameOver.bounds();const int x=250-bounds.w/2,y=240-bounds.h/2;const auto alpha=Uint8(game().gameOverAlpha());
            gameOver.drawRegion(g,bounds,x+3,y+3,{0,0,0,alpha});gameOver.drawRegion(g,bounds,x,y,{255,255,255,alpha});
        }
    });
    if(session->museum()) { session->museum()->draw(); }
    SdlUiGraphics screen(renderer);
    for(const auto r:{SDL_Rect{24,148,104,54},SDL_Rect{31,243,91,34},SDL_Rect{26,414,97,31},SDL_Rect{98,285,26,25},SDL_Rect{32,285,26,25}}) { screen.DrawImage(sidebar.texture(),r,r.x,r.y); }
    controls.draw(renderer);
    if(painter) { painter(screen); }else { actorView.draw(screen,*actor); }
    if(end&&!session->museum()) { end->drawReplay(); }
}
FossilHost::FossilHost(SDL_Renderer* r,Uint32 id,const ImageLoader& data,EggRandom random,FossilMode mode,std::shared_ptr<ComboAnnouncements> actor,HighScoreTable scores)
    : impl_(std::make_unique<Impl>(r,id,data,std::move(random),mode,std::move(actor),std::move(scores))) {}
FossilHost::FossilHost(SDL_Renderer* r,Uint32 id,const ImageLoader& data,RestoredFossil state,HighScoreTable scores)
    : impl_(std::make_unique<Impl>(r,id,data,std::move(state),std::move(scores),true)) {}
FossilHost::~FossilHost()=default;
bool FossilHost::handleEvent(const SDL_Event& e,bool focused) { return impl_->event(e,focused); }
void FossilHost::update() { impl_->update(); }
void FossilHost::draw(const SidebarPainter& painter) { impl_->draw(painter); }
void FossilHost::suspendInput() { impl_->cancelInput(); }
void FossilHost::setAudio(AudioSink* audio) { impl_->game().setAudio(audio);impl_->audio=audio;impl_->controls.setAudio(audio);if(impl_->session->museum()) { impl_->session->museum()->setAudio(audio); }if(impl_->end) { impl_->end->setAudio(audio); } }
void FossilHost::resumeMusic()
{
    auto* audio=impl_->audio;if(!audio) { return; }
    if(impl_->completed()) { audio->music(impl_->terminal?MusicCue::FossilWin:MusicCue::GameOver);return; }
    if(impl_->session->museum()) {
        audio->music(MusicCue::FossilMuseumLoad);
        if(impl_->session->museum()->hasRex()) { audio->music(MusicCue::FossilRex); }
        return;
    }
    if(impl_->firstShot) { audio->music(MusicCue::Fossil);audio->music(MusicCue::FossilTail); }
    else { audio->music(MusicCue::StompedReady); }
}
void FossilHost::setModalPaused(bool value) { impl_->modal=value;impl_->game().suspendAudio(value||!impl_->focused||impl_->pending());if(value) { impl_->cancelInput(); } }
bool FossilHost::paused() const { return impl_->modal||(impl_->session->paused()&&!impl_->end); }
FossilSession& FossilHost::session() { return *impl_->session; }
const FossilSession& FossilHost::session() const { return *impl_->session; }
FossilRuntime& FossilHost::game() { return impl_->game(); }
const FossilRuntime& FossilHost::game() const { return impl_->game(); }
FossilMode FossilHost::mode() const { return game().field().config.mode; }
EggRandom FossilHost::randomState() const { return game().randomState(); }
FossilCampaignState FossilHost::campaignState() const { auto state=impl_->session->campaignState();state.firstMusicStarted=impl_->firstShot;return state; }
bool FossilHost::canSave() const { return impl_->canSave(); }
bool FossilHost::takeSaveRequest() { const bool value=impl_->saveRequest;impl_->saveRequest=false;return value; }
unsigned FossilHost::gameOverTicks() const { return impl_->endTicks; }
const FossilEndScreen* FossilHost::results() const { return impl_->end.get(); }
bool FossilHost::resultsBegan() const { return bool(impl_->end); }
bool FossilHost::takeResultsRequest() { const bool value=impl_->resultsRequest;impl_->resultsRequest=false;return value; }
void FossilHost::setScores(HighScoreTable scores) { if(scores.mode!=HighScoreMode::Fossil) { throw std::invalid_argument("Fossil requires its own high-score table"); }if(impl_->end) { impl_->end->setScores(scores); }impl_->scores=std::move(scores); }
bool FossilHost::takeNewGameRequest() { const bool value=impl_->newRequest;impl_->newRequest=false;return value; }
bool FossilHost::takeExitRequest() { const bool value=impl_->exitRequest;impl_->exitRequest=false;return value; }
bool FossilHost::takeOptionsRequest() { const bool value=impl_->optionsRequest;impl_->optionsRequest=false;return value; }
bool FossilHost::takeReplayRequest() { const bool value=impl_->replayRequest;impl_->replayRequest=false;return value; }
int FossilHost::cursorKind() const {
    if(impl_->modal||!impl_->inputActive||impl_->pending()) { return 0; }
    return impl_->controls.cursorKind()||(impl_->end&&!impl_->session->museum()&&impl_->end->cursorKind())||impl_->session->museumButtonHovered()||
        (impl_->session->museum()&&impl_->session->museum()->cursorKind())?1:0;
}
