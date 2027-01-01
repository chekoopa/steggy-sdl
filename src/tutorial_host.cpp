#include "tutorial_host.h"
#include "tutorial_overlay.h"
#include "endless_view.h"
#include "stomped_board_preview.h"
#include "fossil_session.h"
#include "fossil_museum.h"
#include "fossil_view.h"
#include "time_trial_view.h"
#include "inchy_sidebar_view.h"
#include <stdexcept>

namespace {
bool contains(SDL_Rect bounds,int x,int y) { const SDL_Point p{x,y};return SDL_PointInRect(&p,&bounds)!=0; }
}
struct TutorialHost::Impl : Sexy::ButtonListener {
    struct GameAudio : AudioSink {
        AudioSink* target=nullptr;
        void sound(const char* name) override { if(target) { target->sound(name); } }
        void loop(SoundLoop kind,bool active) override { if(target) { target->loop(kind,active); } }
        void music(MusicCue) override {} // Tutorial leaves the existing app music alone.
    } gameAudio;
    SDL_Renderer* renderer;
    Uint32 windowId;
    const ImageLoader& resources;
    std::shared_ptr<ComboAnnouncements> actor;
    InchySidebarView actorView;
    UiImage sidebar,buttons;
    AtlasButton newGame,options,exit;
    WidgetHost controls;
    TutorialOverlay overlay;
    std::unique_ptr<TutorialSession> teaching;
    std::unique_ptr<EndlessView> endlessView;
    std::unique_ptr<FossilView> fossilView;
    std::unique_ptr<TimeTrialView> timeTrialView;
    AudioSink* audio=nullptr;
    int pointerX=305,pointerY=300,screenX=455,screenY=300;
    bool audioSuspended=false;
    bool modal=false,inputActive=false,newGameRequest=false,exitRequest=false,optionsRequest=false;
    Impl(SDL_Renderer* r,Uint32 id,const ImageLoader& source,EggRandom random,std::shared_ptr<ComboAnnouncements> sharedActor)
        : renderer(r),windowId(id),resources(source),actor(sharedActor ? sharedActor : std::make_shared<ComboAnnouncements>()),
          actorView(r,source),sidebar(r,source.load("images/sidebar")),buttons(r,source.load("images/sidebarbuttons",false)),
          newGame(0,*this,buttons,{0,0,102,52},{103,0,102,52}),
          options(1,*this,buttons,{207,0,89,32},{207,34,89,33}),
          exit(2,*this,buttons,{0,53,97,29},{98,53,97,29}),controls(id),overlay(r,id,source)
    {
        if(!sharedActor) { actor->enableBlink(); }actor->show(100);
        newGame.Resize(24,148,104,54);options.Resize(31,243,91,34);exit.Resize(26,414,97,31);
        // 0x418BA0 allows the Options modal during Tutorial. Pause/Save have
        // no callbacks here; Tutorial does not toggle diagnostic controls.
        controls.add(newGame);controls.add(options);controls.add(exit);
        teaching=std::make_unique<TutorialSession>(std::move(random),[this](EggRandom continued) {
            const auto visual=continued.visualRandom();
            auto board=std::make_unique<StompedBoardPreview>(renderer,windowId,resources,StompedLevels::load(resources,"default.egg"),2,
                12345,StompedBoardPreview::Start::Arrival,actor,visual,std::optional<EggRandom>{std::move(continued)},true);
            board->setAudio(audio ? &gameAudio : nullptr);return board;
        },[this](EggRandom continued) {
            const auto config=initialFossilRound(FossilMode::Strategic);const auto images=loadFossilFragmentImages(resources,config);
            auto game=std::make_unique<FossilRuntime>(config,images.footprint,std::move(continued),true);
            game->suspendAudio(audioSuspended);game->setAudio(audio ? &gameAudio : nullptr);
            return std::make_unique<FossilSession>(std::move(game),
                [this](const FossilMuseumCollection& collection) { auto museum=std::make_unique<FossilMuseum>(renderer,windowId,resources,collection);museum->setAudio(audio ? &gameAudio : nullptr);return museum; },
                [this](const FossilRoundConfig& round) { return loadFossilFragmentImages(resources,round).footprint; });
        },[this](EggRandom continued) { if(teaching->fossil()) { teaching->fossil()->runtime().setAudio(nullptr); }return std::make_unique<TimeTrialRuntime>(2,std::move(continued),true); });
        endlessView=std::make_unique<EndlessView>(renderer,resources);overlay.sync(*teaching);
    }
    ~Impl() {
        teaching->runtime().setAudio(nullptr);
        if(teaching->fossil()) { teaching->fossil()->runtime().setAudio(nullptr); }
        if(audio) { audio->loop(SoundLoop::Grind,false);audio->loop(SoundLoop::Rumble,false);audio->loop(SoundLoop::TickTock,false); }
    }
    bool pending() const { return newGameRequest || exitRequest || optionsRequest; }
    void ButtonDepress(int id) override {
        if(id==0) { newGameRequest=true; }else if(id==1) { optionsRequest=true; }else if(id==2) { exitRequest=true; }
    }
    void cancelInput() {
        inputActive=false;
        audioSuspended=true;teaching->runtime().suspendAudio(true);
        if(teaching->fossil()) { teaching->fossil()->runtime().suspendAudio(true); }
        controls.setFocused(false);overlay.handleEvent(SDL_Event{},false);
        if(teaching->fossil() && !teaching->timeTrial()) { teaching->fossil()->handleMuseumEvent(SDL_Event{},false); }
    }
    bool overOverlay() const {
        if(!overlay.visible() || overlay.transitionPending() || !teaching->step()) { return false; }
        const auto& s=*teaching->step();
        if(!s.waitForGame && contains(overlay.continueBounds(),screenX,screenY)) { return true; }
        if(s.modeLinks) { for(int i=0;i<4;++i) { if(contains({s.x+10,s.y+120+i*19,140,18},screenX,screenY)) { return true; } } }
        return false;
    }
    int cursor() const {
        if(!inputActive || modal || teaching->completed() || pending()) { return 0; }
        if(overOverlay() || controls.cursorKind()) { return 1; }
        if(!teaching->timeTrial() && teaching->fossil()) {
            const auto& game=*teaching->fossil();
            if(contains(FossilSession::museumButtonBounds(),screenX,screenY)) { return 1; }
            if(const auto* museum=game.museum();museum && (contains(museum->closeBounds(),screenX,screenY) ||
                contains(museum->leftBounds(),screenX,screenY) || contains(museum->rightBounds(),screenX,screenY))) { return 1; }
        }return 0;
    }
    bool event(const SDL_Event& e,bool focused) {
        controls.setFocused(focused && !modal);
        if(!focused || modal) { cancelInput();return false; }
        inputActive=true;audioSuspended=false;teaching->runtime().suspendAudio(false);
        if(teaching->fossil()) { teaching->fossil()->runtime().suspendAudio(false); }
        if(teaching->completed() || pending()) { return true; }
        if(e.type==SDL_MOUSEMOTION && e.motion.windowID==windowId) { screenX=e.motion.x;screenY=e.motion.y; }
        else if((e.type==SDL_MOUSEBUTTONDOWN || e.type==SDL_MOUSEBUTTONUP) && e.button.windowID==windowId) { screenX=e.button.x;screenY=e.button.y; }
        if(overlay.handleEvent(e,!teaching->paused())) { return true; }
        // Museum owns the field while open; Sidebar controls retain their app
        // callbacks and the M button remains available despite game+580.
        if(!teaching->timeTrial() && teaching->fossil() && teaching->fossil()->handleMuseumEvent(e,true)) { return true; }
        controls.handleEvent(e);
        if(pending()) { cancelInput();return true; }
        if(e.type==SDL_MOUSEMOTION && e.motion.windowID==windowId && e.motion.x>=150 && e.motion.x<640) {
            pointerX=e.motion.x-150;pointerY=e.motion.y;teaching->aim(pointerX,pointerY);return true;
        }
        if(e.type==SDL_MOUSEBUTTONDOWN && e.button.windowID==windowId && e.button.button==SDL_BUTTON_LEFT &&
            e.button.x>=150 && e.button.x<640 && e.button.y>=0 && e.button.y<480) {
            pointerX=e.button.x-150;pointerY=e.button.y;teaching->aim(pointerX,pointerY);
            if(teaching->click() && audio && (teaching->fossil() || teaching->timeTrial() || !teaching->stomped())) { audio->sound("rubbershot"); }
            return true;
        }
        if(e.type==SDL_MOUSEBUTTONUP && e.button.windowID==windowId && e.button.x>=150 && e.button.x<640) { return true; }
        return controls.cursorKind()!=0;
    }
    void update() {
        if(modal || pending() || teaching->paused() || teaching->completed() || teaching->unsupportedEntry()) { return; }
        const int request=overlay.takeRequest();
        if(request>=0) {
            if(teaching->button(request) && audio) { audio->sound("click"); }
            overlay.sync(*teaching);
        }
        const auto beforeTicks=teaching->activeTicks(),generation=teaching->gameGeneration();
        const bool wasTime=teaching->timeTrial()!=nullptr,wasFossil=teaching->fossil()!=nullptr,wasStomped=teaching->stomped()!=nullptr;
        const int beforeState=teaching->flow().enteredState();
        const auto visual=teaching->activeVisualRandom();
        actor->update([this](unsigned rank) { if(audio) { audio->sound(ComboAnnouncements::sound(rank)); } },
            [&] { return visual->Next(); },[this] {
                if(!teaching->timeTrial()&&teaching->fossil()) { return teaching->fossil()->runtime().beginThunderbolt(); }
                return !teaching->stomped() && !teaching->fossil() && !teaching->timeTrial() && teaching->runtime().beginThunderbolt();
            });
        teaching->update();overlay.sync(*teaching);controls.update();
        if(teaching->stomped() || teaching->fossil() || teaching->timeTrial()) {
            teaching->runtime().setAudio(nullptr);
        } else {
            teaching->runtime().setAudio(audio ? &gameAudio : nullptr);
        }
        if(generation!=teaching->gameGeneration()) {
            // Stomped's native Init already calls show(100). The headless
            // game constructors have no Sidebar owner, so supply that call.
            if(teaching->timeTrial() || teaching->fossil() || !teaching->stomped()) { actor->show(100); }
            if(wasStomped && !wasFossil && !wasTime && (teaching->fossil() || teaching->timeTrial())) {
                teaching->stomped()->setAudio(nullptr);
                if(audio) { audio->loop(SoundLoop::Grind,false);audio->loop(SoundLoop::Rumble,false); }
            }
        }
        if(teaching->timeTrial()) {
            if(!timeTrialView) { timeTrialView=std::make_unique<TimeTrialView>(renderer,resources); }
            if(!wasTime) { timeTrialView->reset(); }else if(teaching->activeTicks()!=beforeTicks) { timeTrialView->update(false); }
        } else if(teaching->fossil()) {
            if(!fossilView) { fossilView=std::make_unique<FossilView>(renderer,resources); }
            fossilView->configureScore(teaching->fossil()->runtime());
            if(wasFossil&&teaching->activeTicks()!=beforeTicks) { for(const auto rank:teaching->fossil()->runtime().comboAnnouncements()) { actor->request(rank); } }
            if(!wasFossil) { fossilView->reset(); }else if(teaching->activeTicks()!=beforeTicks) { fossilView->update((teaching->fossil()->runtime().bonusMask()&1)!=0); }
        } else if(!teaching->stomped()) {
            if(generation!=teaching->gameGeneration()) { endlessView->reset(); }
            else if(!wasStomped && teaching->activeTicks()!=beforeTicks) { endlessView->update((teaching->runtime().bonusMask()&1)!=0); }
        }
        if(audio && teaching->step() && beforeState!=teaching->flow().enteredState()) {
            audio->sound("inchypop");if(teaching->step()->state==110) { audio->sound("chime"); }
        }
    }
    void draw(const SidebarPainter& painter) {
        if(teaching->timeTrial()) { timeTrialView->draw(*teaching->timeTrial(),pointerX,pointerY); }
        else if(teaching->fossil()) {
            auto& game=*teaching->fossil();fossilView->setMuseumButtonPose(game.museumButtonHovered(),game.museumButtonPressed());
            fossilView->draw(game.runtime(),pointerX,pointerY);if(game.museum()) { game.museum()->draw(); }
        } else if(teaching->stomped()) { teaching->stomped()->draw(); }
        else { endlessView->draw(teaching->runtime(),pointerX,pointerY); }
        SdlUiGraphics screen(renderer);
        // Replace the diagnostic views' fixed controls with their native
        // hover/held poses. Restore the underlying Sidebar before shifted art.
        for(const auto rectangle:{SDL_Rect{24,148,104,54},SDL_Rect{26,414,97,31}}) {
            screen.DrawImage(sidebar.texture(),rectangle,rectangle.x,rectangle.y);
        }
        if(!options.mDisabled) { const SDL_Rect r{31,243,91,34};screen.DrawImage(sidebar.texture(),r,r.x,r.y); }
        controls.draw(renderer);
        if(painter) { painter(screen); }else { actorView.draw(screen,*actor); }
        if(!overlay.transitionPending()) { overlay.draw(); }
    }
};
TutorialHost::TutorialHost(SDL_Renderer* r,Uint32 id,const ImageLoader& resources,EggRandom random,std::shared_ptr<ComboAnnouncements> actor)
    : impl_(std::make_unique<Impl>(r,id,resources,std::move(random),std::move(actor))) {}
TutorialHost::~TutorialHost()=default;
bool TutorialHost::handleEvent(const SDL_Event& event,bool focused) { return impl_->event(event,focused); }
void TutorialHost::update() { impl_->update(); }
void TutorialHost::draw(const SidebarPainter& painter) { impl_->draw(painter); }
void TutorialHost::suspendInput() { impl_->cancelInput(); }
void TutorialHost::setAudio(AudioSink* audio) {
    impl_->teaching->runtime().setAudio(nullptr);
    if(impl_->teaching->fossil()) { impl_->teaching->fossil()->runtime().setAudio(nullptr); }
    impl_->audio=audio;impl_->gameAudio.target=audio;impl_->controls.setAudio(audio);
    if(!impl_->teaching->stomped() && !impl_->teaching->fossil() && !impl_->teaching->timeTrial()) {
        impl_->teaching->runtime().setAudio(audio ? &impl_->gameAudio : nullptr);
    }
    if(impl_->teaching->fossil()&&!impl_->teaching->timeTrial()) {
        impl_->teaching->fossil()->runtime().setAudio(audio ? &impl_->gameAudio : nullptr);
        if(impl_->teaching->fossil()->museum()) { impl_->teaching->fossil()->museum()->setAudio(audio ? &impl_->gameAudio : nullptr); }
    }
    if(impl_->teaching->stomped() && !impl_->teaching->fossil() && !impl_->teaching->timeTrial()) {
        impl_->teaching->stomped()->setAudio(audio ? &impl_->gameAudio : nullptr);
    }
}
void TutorialHost::setModalPaused(bool value)
{
    impl_->modal=value;impl_->audioSuspended=value;
    if(impl_->teaching->fossil()) { impl_->teaching->fossil()->runtime().suspendAudio(value); }
    impl_->teaching->runtime().suspendAudio(value);
    if(impl_->teaching->stomped() && !impl_->teaching->fossil() && !impl_->teaching->timeTrial()) {
        impl_->teaching->stomped()->setModalPaused(value);
    }
    if(value) {
        impl_->cancelInput();
        if(impl_->audio) { impl_->audio->loop(SoundLoop::Grind,false);impl_->audio->loop(SoundLoop::Rumble,false);impl_->audio->loop(SoundLoop::TickTock,false); }
    }
}
bool TutorialHost::modalPaused() const { return impl_->modal; }
TutorialSession& TutorialHost::session() { return *impl_->teaching; }
const TutorialSession& TutorialHost::session() const { return *impl_->teaching; }
bool TutorialHost::completed() const { return impl_->teaching->completed(); }
bool TutorialHost::takeNewGameRequest() { const bool value=impl_->newGameRequest;impl_->newGameRequest=false;return value; }
bool TutorialHost::takeExitRequest() { const bool value=impl_->exitRequest;impl_->exitRequest=false;return value; }
bool TutorialHost::takeOptionsRequest() { const bool value=impl_->optionsRequest;impl_->optionsRequest=false;return value; }
int TutorialHost::cursorKind() const { return impl_->cursor(); }
EggRandom TutorialHost::randomState() const { return impl_->teaching->randomState(); }
