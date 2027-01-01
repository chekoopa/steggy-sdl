#include "title_preview.h"
#include "native_stomped_save.h"
#include "tutorial_host.h"
#include "fossil_session.h"
#include "time_trial_runtime.h"
#include "time_trial_host.h"
#include "time_trial_end_screen.h"
#include "endless_host.h"
#include "endless_end_screen.h"
#include "fossil_host.h"
#include "fossil_end_screen.h"
#include "native_time_trial_save.h"
#include "native_endless_save.h"
#include "native_fossil_save.h"
#include "fossil_fragment.h"
#include "port_save.h"

#include <stdexcept>
#include <iostream>
#include <algorithm>
#include <cmath>

namespace {
Image saveThumbnail(SDL_Renderer* renderer)
{
    int width = 0, height = 0;
    if (SDL_GetRendererOutputSize(renderer,&width,&height) != 0 || width <= 0 || height <= 0 ||
        std::uint64_t(width)*std::uint64_t(height) > 16000000) { throw std::runtime_error("Unsupported save preview size"); }
    std::vector<std::uint32_t> pixels(std::size_t(width)*height);
    if (SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),width*4) != 0) { throw std::runtime_error(SDL_GetError()); }
    const double scale = std::min(double(width)/640.0,double(height)/480.0);
    const double left = (width-640*scale)/2, top = (height-480*scale)/2;
    Image result{60,60,std::vector<std::uint32_t>(3600)};
    for (unsigned y = 0; y < 60; ++y) {
        for (unsigned x = 0; x < 60; ++x) {
            const int px = std::clamp(int(left+(150+(double(x)+.5)*490/60)*scale),0,width-1);
            const int py = std::clamp(int(top+(double(y)+.5)*480/60*scale),0,height-1);
            result.pixels[y*60+x] = pixels[std::size_t(py)*width+px] | 0xff000000u;
        }
    }
    return result;
}
}

TitlePreview::TitlePreview(SDL_Renderer* renderer, Uint32 windowId, const ImageLoader& resources,
    const std::string& propertiesFile, GameSettings settings, ApplySettings applySettings, OpenUrl openUrl, std::filesystem::path scoresDirectory, std::filesystem::path saveFile)
    : renderer_(renderer), windowId_(windowId), resources_(resources),
      properties_(Properties::parse(resources.readText(propertiesFile))), settings_(settings), applySettings_(std::move(applySettings)), openUrl_(std::move(openUrl)),
      scoresDirectory_(std::move(scoresDirectory)), saveFile_(std::move(saveFile)), scores_(HighScores::load(resources,scoresDirectory_)),
      lastScoreName_(loadLastScoreName(scoresDirectory_)),
      title_(renderer, resources.load("images/title")), greenbar_(renderer, resources.load("images/greenbar")),
      font_(renderer, BitmapFont::load(resources, "data/whitefont.txt")), play_(1, *this), host_(windowId),
      menu_(std::make_unique<MenuPreview>(renderer, windowId, resources, properties_,saveFile_))
{
    if (title_.bounds().w != 640 || title_.bounds().h != 480) {
        throw std::runtime_error("Title preview requires the original 640x480 title image");
    }
    if (settings_.customCursors) { ensureCursors(); }
    sidebarActor_->enableBlink();
    play_.mLabel = properties_.string("CLICK_HERE_TO_PLAY");
    play_.mFont = &font_;
    play_.mColor = {255, 255, 0, 255};
    const int width = font_.StringWidth(play_.mLabel);
    // Title Resize, 0x4389F0. Play id and font from 0x438B20.
    play_.Resize((640 - width) / 2, 438, width, 24);
    play_.mVisible = false;
    host_.add(play_);
}

TitlePreview::~TitlePreview() = default;

const TutorialSession* TitlePreview::tutorial() const { return tutorial_ ? &tutorial_->session() : nullptr; }
const TimeTrialRuntime* TitlePreview::timeTrial() const { return timeTrial_ ? &timeTrial_->game() : nullptr; }
const TimeTrialEndScreen* TitlePreview::timeTrialEndScreen() const { return timeTrial_ ? timeTrial_->results() : nullptr; }
const EndlessRuntime* TitlePreview::endless() const { return endless_ ? &endless_->game() : nullptr; }
const EndlessEndScreen* TitlePreview::endlessEndScreen() const { return endless_ ? endless_->results() : nullptr; }
const FossilRuntime* TitlePreview::fossil() const { return fossil_?&fossil_->game():nullptr; }
const FossilSession* TitlePreview::fossilSession() const { return fossil_?&fossil_->session():nullptr; }
const FossilEndScreen* TitlePreview::fossilEndScreen() const { return fossil_?fossil_->results():nullptr; }
FossilCampaignState TitlePreview::fossilCampaignState() const {
    if(!fossil_) { throw std::invalid_argument("No active Fossil game"); }
    return fossil_->campaignState();
}
int TitlePreview::fossilRule() const { return fossil_?(fossil_->mode()==FossilMode::Panic?1:0):menu_->fossilRule(); }
GameMode TitlePreview::gameMode() const
{
    if(fossil_) { return GameMode::Fossil; }
    if(endless_) { return GameMode::Endless; }
    if(timeTrial_) { return GameMode::TimeTrial; }
    if(tutorial_) {
        const auto& session=tutorial_->session();
        if(session.timeTrial()) { return GameMode::TimeTrial; }
        if(session.fossil()) { return GameMode::Fossil; }
        if(session.stomped()) { return GameMode::Stomped; }
        return GameMode::Endless;
    }
    return board_ ? GameMode::Stomped : menu_->mode();
}
int TitlePreview::difficulty() const
{
    if(fossil_) { return 2; }
    if(endless_) { return endless_->difficulty(); }
    if(timeTrial_) { return timeTrial_->difficulty(); }
    if(tutorial_) { return gameMode()==GameMode::Endless ? 1 : 2; }
    return board_ ? activeDifficulty_ : menu_->difficulty();
}
bool TitlePreview::paused() const
{
    return saveNotice_ || saveDialogPending_ || saveDialog_ || savePending_ || replayPending_ || scoreName_ || newGamePending_ || newGame_ ||
        optionsPending_ || options_ || exitPending_ || exit_ || (board_ && board_->paused()) ||
        (tutorial_ && (tutorial_->modalPaused() || tutorial_->session().paused())) || (timeTrial_ && timeTrial_->paused()) || (endless_ && endless_->paused()) || (fossil_ && fossil_->paused());
}

void TitlePreview::setAudio(AudioSink* audio)
{
    audio_ = audio; host_.setAudio(audio); menu_->setAudio(audio);
    if (audio_&&!fossil_) {
        audio_->music(endless_ ? (endless_->game().motion().phase()==EndlessMotion::Phase::GameOver ? MusicCue::GameOver : endless_->game().started() ? MusicCue::Endless : MusicCue::StompedReady) :
            timeTrial_ ? (timeTrial_->game().won() ? MusicCue::TimeTrialWin : timeTrial_->game().started() ? MusicCue::TimeTrial : MusicCue::StompedReady) :
            board_ ? (board_->pressure().phase() == StompedPressure::Phase::GameOver ? MusicCue::GameOver : MusicCue::Stomped) : MusicCue::Intro);
    }
    if (board_) { board_->setAudio(audio); }
    if(tutorial_) { tutorial_->setAudio(audio); }
    if(timeTrial_) { timeTrial_->setAudio(audio); }
    if(endless_) { endless_->setAudio(audio); }
    if(fossil_) { fossil_->setAudio(audio);fossil_->resumeMusic(); }
}

void TitlePreview::handleEvent(const SDL_Event& event, bool focused)
{
    focused_ = focused;
    if (event.type == SDL_MOUSEMOTION && event.motion.windowID == windowId_) {
        pointer_ = {event.motion.x,event.motion.y}; pointerInside_ = pointer_.x >= 0 && pointer_.x < 640 && pointer_.y >= 0 && pointer_.y < 480;
    } else if ((event.type == SDL_MOUSEBUTTONDOWN || event.type == SDL_MOUSEBUTTONUP) && event.button.windowID == windowId_) {
        pointer_ = {event.button.x,event.button.y}; pointerInside_ = pointer_.x >= 0 && pointer_.x < 640 && pointer_.y >= 0 && pointer_.y < 480;
    } else if (event.type == SDL_WINDOWEVENT && event.window.windowID == windowId_ && event.window.event == SDL_WINDOWEVENT_LEAVE) {
        pointerInside_ = false;
    }
    if (saveDialogPending_ || savePending_ || replayPending_ || highScoresPending_ || newGamePending_ || creditsPending_ || optionsPending_ || exitPending_ || quitRequested_) { return; }
    if (saveNotice_) { saveNotice_->setAudio(audio_); saveNotice_->handleEvent(event,focused); return; }
    if (saveOverwrite_) { saveOverwrite_->setAudio(audio_); saveOverwrite_->handleEvent(event,focused); return; }
    if (saveDescription_) { saveDescription_->setAudio(audio_); saveDescription_->handleEvent(event,focused); return; }
    if (saveDialog_) { saveDialog_->setAudio(audio_); saveDialog_->handleEvent(event,focused); return; }
    if (scoreName_) { scoreName_->setAudio(audio_); scoreName_->handleEvent(event,focused); return; }
    if (newGame_) { newGame_->setAudio(audio_); newGame_->handleEvent(event,focused); return; }
    if (highScores_) { highScores_->setAudio(audio_); highScores_->handleEvent(event,focused); return; }
    if (credits_) { credits_->setAudio(audio_); credits_->handleEvent(event,focused); return; }
    if (exit_) { exit_->setAudio(audio_); exit_->handleEvent(event,focused); return; }
    if (options_) {
        options_->setAudio(audio_); options_->handleEvent(event,focused);
        if (options_->takeHighScoresRequest()) { highScoresPending_ = true; options_->suspendInput(); }
        if (options_->takeCreditsRequest()) { creditsPending_ = true; options_->suspendInput(); }
        return;
    }
    if ((board_ || timeTrial_ || endless_ || fossil_) && focused && event.type == SDL_KEYDOWN && event.key.windowID == windowId_ &&
        event.key.keysym.sym == SDLK_F6 && !event.key.repeat) { requestSaveDialog(); return; }
    if ((board_ || timeTrial_ || endless_ || fossil_) && focused && event.type == SDL_KEYDOWN && event.key.windowID == windowId_ &&
        event.key.keysym.sym == SDLK_F5 && !event.key.repeat) {
        if (canSaveGame()) {
            savePending_ = true; setGameModalPaused(true); menu_->suspendInput();
        } else { status_ = "Cannot save a finished game."; statusTicks_ = 200; }
        return;
    }
    if(fossil_) {
        fossil_->handleEvent(event,focused);
        if(fossil_->takeSaveRequest()) { requestSaveDialog();return; }
        if(fossil_->takeReplayRequest()) { replayPending_=true;fossil_->setModalPaused(true);return; }
        if(fossil_->takeNewGameRequest()) { newGamePending_=true;fossil_->setModalPaused(true);return; }
        if(fossil_->takeExitRequest()) { exitPending_=true;fossil_->setModalPaused(true);return; }
        if(fossil_->takeOptionsRequest()) { optionsPending_=true;fossil_->setModalPaused(true);return; }
        return;
    }
    if(endless_) {
        endless_->handleEvent(event,focused);
        if(endless_->takeSaveRequest()) { requestSaveDialog();return; }
        if(endless_->takeReplayRequest()) { replayPending_=true;endless_->setModalPaused(true);return; }
        if(endless_->takeNewGameRequest()) { newGamePending_=true;endless_->setModalPaused(true);return; }
        if(endless_->takeExitRequest()) { exitPending_=true;endless_->setModalPaused(true);return; }
        if(endless_->takeOptionsRequest()) { optionsPending_=true;endless_->setModalPaused(true);return; }
        return;
    }
    if(timeTrial_) {
        timeTrial_->handleEvent(event,focused);
        if(timeTrial_->takeSaveRequest()) { requestSaveDialog();return; }
        if(timeTrial_->takeReplayRequest()) { replayPending_=true;timeTrial_->setModalPaused(true);return; }
        if(timeTrial_->takeNewGameRequest()) { newGamePending_=true;timeTrial_->setModalPaused(true);return; }
        if(timeTrial_->takeExitRequest()) { exitPending_=true;timeTrial_->setModalPaused(true);return; }
        if(timeTrial_->takeOptionsRequest()) { optionsPending_=true;timeTrial_->setModalPaused(true);return; }
        return;
    }
    if(tutorial_) {
        tutorial_->handleEvent(event,focused);
        if(tutorial_->takeNewGameRequest()) { newGamePending_=true;tutorial_->suspendInput();return; }
        if(tutorial_->takeExitRequest()) { exitPending_=true;tutorial_->setModalPaused(true);return; }
        if(tutorial_->takeOptionsRequest()) { optionsPending_=true;tutorial_->setModalPaused(true);return; }
        return;
    }
    if (board_) {
        board_->handleEvent(event, focused);
        if (endScreen_) {
            endScreen_->setAudio(audio_); endScreen_->handleEvent(event,focused && !board_->paused());
            if (endScreen_->takeReplayRequest()) { replayPending_ = true; endScreen_->suspendInput(); board_->setModalPaused(true); return; }
        }
    } else if (showingMenu_) {
        menu_->handleEvent(event, focused);
    } else {
        host_.setFocused(focused);
        host_.handleEvent(event);
    }
    if (board_ && board_->takeSaveRequest()) { requestSaveDialog(); return; }
    if (board_ && board_->takeNewGameRequest()) {
        newGamePending_ = true; if (endScreen_) { endScreen_->suspendInput(); } menu_->suspendInput(); board_->setModalPaused(true); return;
    }
    if ((board_ && board_->takeExitRequest()) || (showingMenu_ && menu_->takeExitRequest())) {
        exitPending_ = true; if (endScreen_) { endScreen_->suspendInput(); } menu_->suspendInput();
        if (board_) { board_->setModalPaused(true); }
        return;
    }
    if ((board_ && board_->takeOptionsRequest()) || (showingMenu_ && menu_->takeOptionsRequest())) {
        optionsPending_ = true; if (endScreen_) { endScreen_->suspendInput(); } menu_->suspendInput();
        if (board_) { board_->setModalPaused(true); }
    }
}

void TitlePreview::requestSaveDialog()
{
    if (!canSaveGame()) { status_ = "Cannot save a finished game."; statusTicks_ = 200; return; }
    status_.clear(); statusTicks_ = 0;
    saveDialogPending_ = true; setGameModalPaused(true); menu_->suspendInput();
}
bool TitlePreview::canSaveGame() const
{
    if(fossil_) { return fossil_->canSave(); }
    if(endless_) { return endless_->canSave(); }
    if(timeTrial_) { return !timeTrial_->game().won() && !timeTrial_->results(); }
    return board_ && !board_->pressure().lost() && !endScreen_;
}
void TitlePreview::setGameModalPaused(bool paused)
{
    if(fossil_) { fossil_->setModalPaused(paused); }
    if(endless_) { endless_->setModalPaused(paused); }
    if(board_) { board_->setModalPaused(paused); }
    if(timeTrial_) { timeTrial_->setModalPaused(paused); }
    if(tutorial_) { tutorial_->setModalPaused(paused); }
}
void TitlePreview::openSaveDescription()
{
    const auto& entry = saveDialog_->entry();
    saveDescription_ = std::make_unique<ScoreNameDialog>(renderer_,windowId_,resources_,properties_,
        entry.occupied ? entry.description : properties_.string("SAVED_GAME"),ScoreNameDialog::Purpose::SaveDescription,
        fossilSlotSnapshot_ ? fossilSlotSnapshot_->thumbnail : endlessSlotSnapshot_ ? endlessSlotSnapshot_->thumbnail : timeTrialSlotSnapshot_ ? timeTrialSlotSnapshot_->thumbnail : slotSnapshot_->thumbnail);
}

void TitlePreview::ButtonDepress(int id)
{
    if (id == 1 && ready()) { playRequested_ = true; }
}

void TitlePreview::returnToMenu()
{
    const bool wasTutorial=bool(tutorial_);
    if(fossil_) { applicationRandom_=fossil_->randomState();sidebarRandom_=applicationRandom_.visualRandom();fossil_->suspendInput(); }
    else if(endless_) { endlessWidthPhase_=endless_->game().widthPhase();applicationRandom_=endless_->randomState();sidebarRandom_=applicationRandom_.visualRandom();endless_->suspendInput(); }
    else if(timeTrial_) { applicationRandom_=timeTrial_->randomState();sidebarRandom_=applicationRandom_.visualRandom();timeTrial_->suspendInput(); }
    else if(tutorial_) { applicationRandom_=tutorial_->randomState();sidebarRandom_=applicationRandom_.visualRandom();tutorial_->suspendInput(); }
    else if(board_) { applicationRandom_=board_->randomState();sidebarRandom_=applicationRandom_.visualRandom(); }
    sidebarActor_->hide();
    introTicks_ = 0; introGreeting_ = false;
    if (audio_ && !wasTutorial) { audio_->music(MusicCue::Intro); }
    endScreen_.reset(); board_.reset(); tutorial_.reset(); timeTrial_.reset(); endless_.reset();fossil_.reset(); menu_->suspendInput(); menu_->returnToMain(); menu_->update();
    newGamePending_=false;status_.clear();statusTicks_=0;
}

void TitlePreview::startTutorial()
{
    applicationRandom_.bindVisualRandom(sidebarRandom_);
    auto tutorial=std::make_unique<TutorialHost>(renderer_,windowId_,resources_,applicationRandom_,sidebarActor_);
    tutorial->setAudio(audio_);
    tutorial->handleEvent(SDL_Event{},focused_);
    menu_->suspendInput();endScreen_.reset();board_.reset();timeTrial_.reset();endless_.reset();fossil_.reset();tutorial_=std::move(tutorial);
    introTicks_=0;introGreeting_=false;gameOverTicks_=0;scoreChecked_=false;
    status_.clear();statusTicks_=0;
}

void TitlePreview::startTimeTrial(bool replay)
{
    const int difficulty=replay ? timeTrial_->difficulty() : menu_->difficulty();
    auto random=replay ? timeTrial_->randomState() : applicationRandom_;
    random.bindVisualRandom(sidebarRandom_);
    auto game=std::make_unique<TimeTrialHost>(renderer_,windowId_,resources_,random,difficulty,sidebarActor_,scores_.tables[3]);
    game->setAudio(audio_);
    game->handleEvent(SDL_Event{},focused_);
    const auto tag=SDL_GetTicks();
    timeTrialScoreTag_=std::int32_t(tag<=0x7fffffffu ? std::int64_t(tag) : std::int64_t(tag)-0x100000000ll);
    menu_->suspendInput();endScreen_.reset();board_.reset();tutorial_.reset();endless_.reset();fossil_.reset();timeTrial_=std::move(game);
    activeDifficulty_=difficulty;sidebarRandom_=timeTrial_->game().visualRandom();
    introTicks_=0;introGreeting_=false;gameOverTicks_=0;scoreChecked_=false;
    status_.clear();statusTicks_=0;
    if(audio_) { audio_->music(replay ? MusicCue::StompedReady : MusicCue::GameStart); }
}

void TitlePreview::startEndless(bool replay)
{
    const int difficulty=replay ? endless_->difficulty() : menu_->difficulty();
    auto random=replay ? endless_->randomState() : applicationRandom_;
    random.bindVisualRandom(sidebarRandom_);
    auto game=std::make_unique<EndlessHost>(renderer_,windowId_,resources_,random,difficulty,sidebarActor_,scores_.tables[1]);
    game->game().continueWidthPhase(replay ? endless_->game().widthPhase() : endlessWidthPhase_);
    const auto tag=SDL_GetTicks();
    endlessScoreTag_=std::int32_t(tag<=0x7fffffffu ? std::int64_t(tag) : std::int64_t(tag)-0x100000000ll);
    menu_->suspendInput();endScreen_.reset();board_.reset();tutorial_.reset();timeTrial_.reset();fossil_.reset();endless_=std::move(game);
    endless_->handleEvent(SDL_Event{},focused_);endless_->setAudio(audio_);
    activeDifficulty_=difficulty;sidebarRandom_=endless_->game().visualRandom();
    introTicks_=0;introGreeting_=false;gameOverTicks_=0;scoreChecked_=false;
    status_.clear();statusTicks_=0;
    if(audio_) { audio_->music(replay ? MusicCue::StompedReady : MusicCue::GameStart); }
}

void TitlePreview::startFossil(bool replay)
{
    const auto mode=replay?fossil_->mode():(menu_->fossilRule()==1?FossilMode::Panic:FossilMode::Strategic);
    auto random=replay?fossil_->randomState():applicationRandom_;
    random.bindVisualRandom(sidebarRandom_);
    auto game=std::make_unique<FossilHost>(renderer_,windowId_,resources_,random,mode,sidebarActor_,scores_.tables[2]);
    const auto tag=SDL_GetTicks();
    fossilScoreTag_=std::int32_t(tag<=0x7fffffffu?std::int64_t(tag):std::int64_t(tag)-0x100000000ll);
    menu_->suspendInput();endScreen_.reset();board_.reset();tutorial_.reset();timeTrial_.reset();endless_.reset();fossil_.reset();fossil_=std::move(game);
    fossil_->handleEvent(SDL_Event{},focused_);fossil_->setAudio(audio_);
    activeDifficulty_=2;sidebarRandom_=fossil_->game().visualRandom();
    introTicks_=0;introGreeting_=false;gameOverTicks_=0;scoreChecked_=false;
    status_.clear();statusTicks_=0;
    if(audio_) { audio_->music(replay?MusicCue::StompedReady:MusicCue::GameStart); }
}
void TitlePreview::startBoard(bool replay)
{
    const auto resource = replay ? activeResource_ : menu_->stompedResource();
    const int difficulty = replay ? activeDifficulty_ : menu_->difficulty();
    auto actor = std::make_shared<ComboAnnouncements>(*sidebarActor_);
    auto visual = std::make_shared<Sexy::LegacyMTRand>(*sidebarRandom_);
    auto board = std::make_unique<StompedBoardPreview>(renderer_,windowId_,resources_,
        StompedLevels::load(resources_,resource),difficulty,SDL_GetTicks(),StompedBoardPreview::Start::Arrival,actor,visual);
    activeResource_ = resource; activeDifficulty_ = difficulty;
    menu_->suspendInput(); endScreen_.reset(); endless_.reset();fossil_.reset(); timeTrial_.reset(); tutorial_.reset(); board_ = std::move(board);
    adoptSidebar();
    introTicks_ = 0; introGreeting_ = false;
    if (audio_) { audio_->music(replay ? MusicCue::StompedReady : MusicCue::GameStart); board_->setAudio(audio_); board_->startMusicOnShot(); }
    gameOverTicks_ = 0; scoreChecked_ = false;
}
void TitlePreview::adoptSidebar()
{
    board_->setDangerLineShake(settings_.dangerLineShake);
    sidebarActor_ = board_->sidebarActor(); sidebarRandom_ = board_->visualRandom();
    board_->bindSidebar(sidebarActor_,sidebarRandom_);
}

void TitlePreview::loadNativeSave(const std::string& resource)
{
    const auto header=NativeSaveHeader::parse(resources_.readPrefix(resource,NativeSaveHeader::byteSize));
    if(header.mode=="Fossil Puzzle") {
        const auto save=NativeFossilSave::parse(resources_.readBinary(resource,32*1024*1024));
        auto restored=importNativeFossil(save,[this](const FossilRoundConfig& config) { return loadFossilFragmentImages(resources_,config).footprint; },
            [this](const std::string& value) {
                constexpr const char* labels[]={"CLOSE_MUSEUM","CONTINUE_TO_NEXT_FRAGMENT","CONTINUE_TO_NEXT_FOSSIL","BEWARE","END_GAME"};
                for(unsigned i=0;i<5;++i) { if(value==properties_.string(labels[i])) { return FossilMuseumState::Label(i); } }
                throw std::invalid_argument("Unsupported native Museum button label");
            });
        while(!menu_->ready()) { menu_->loadNext(); }
        adoptFossil(std::move(restored));
        if(audio_&&save.common.flash) { audio_->sound("thunderbolt"); }
        return;
    }
    if(header.mode=="Endless Puzzle") {
        const auto save=NativeEndlessSave::parse(resources_.readBinary(resource,32*1024*1024));
        auto restored=importNativeEndless(save);
        while(!menu_->ready()) { menu_->loadNext(); }
        adoptEndless(std::move(restored));
        if(audio_ && save.common.globalFlag) { audio_->music(MusicCue::Endless); }
        if(audio_ && save.common.flash) { audio_->sound("thunderbolt"); }
        return;
    }
    if(header.mode=="Time Trial") {
        const auto save=NativeTimeTrialSave::parse(resources_.readBinary(resource,32*1024*1024));
        auto restored=importNativeTimeTrial(save);
        while(!menu_->ready()) { menu_->loadNext(); }
        adoptTimeTrial(std::move(restored));
        if(audio_ && save.common.globalFlag) { audio_->music(MusicCue::TimeTrial); }
        return;
    }
    auto imported = importNativeStomped(renderer_,windowId_,resources_,
        NativeStompedSave::parse(resources_.readBinary(resource,32*1024*1024)));
    std::unique_ptr<StompedEndScreen> endScreen;
    if (imported.resultOffset) {
        const auto& b = *imported.board;
        endScreen = std::make_unique<StompedEndScreen>(renderer_,windowId_,resources_,properties_,
            StompedEndStats{b.gameTime(),b.babiesHatched(),b.roundNumber()-1,b.score(),b.bestCombo()},scores_.tables[0],*imported.resultOffset);
    }
    while (!menu_->ready()) { menu_->loadNext(); } // F5/New Game must have a drawable destination.
    activeResource_ = std::move(imported.resource); activeDifficulty_ = imported.difficulty;
    board_ = std::move(imported.board);timeTrial_.reset();tutorial_.reset();endless_.reset();fossil_.reset();showingMenu_ = true;
    board_->setDangerLineShake(settings_.dangerLineShake);
    board_->bindSidebar(sidebarActor_,sidebarRandom_);
    if (board_->pressure().lost()) { sidebarActor_->hide(); }
    else { sidebarActor_->show(100); }
    introTicks_ = 0; introGreeting_ = false;
    menu_->suspendInput(); host_.setFocused(false); playRequested_ = false;
    endScreen_ = std::move(endScreen); gameOverTicks_ = imported.gameOverTicks; scoreChecked_ = imported.resultOffset.has_value();
    scoreName_.reset(); // A modal name-entry dialog is not part of the SAV payload.
    if (audio_) { audio_->music(board_->pressure().phase() == StompedPressure::Phase::GameOver ? MusicCue::GameOver : MusicCue::Stomped); board_->setAudio(audio_); }
    status_.clear(); statusTicks_ = 0;
}

void TitlePreview::adoptTimeTrial(RestoredTimeTrial restored)
{
    if(!restored.game || !restored.sidebarActor) { throw std::invalid_argument("Missing restored Time Trial state"); }
    // Validate/load the new host before replacing the active application state.
    auto game=std::make_unique<TimeTrialHost>(renderer_,windowId_,resources_,std::move(*restored.game),sidebarActor_,scores_.tables[3]);
    game->setAudio(audio_);game->handleEvent(SDL_Event{},focused_);
    *sidebarActor_=*restored.sidebarActor;
    sidebarRandom_=game->game().visualRandom();timeTrialScoreTag_=restored.scoreTag;
    activeDifficulty_=game->difficulty();
    menu_->suspendInput();host_.setFocused(false);playRequested_=false;showingMenu_=true;
    endScreen_.reset();board_.reset();tutorial_.reset();endless_.reset();fossil_.reset();timeTrial_=std::move(game);
    scoreName_.reset();gameOverTicks_=0;scoreChecked_=false;introTicks_=0;introGreeting_=false;
    status_.clear();statusTicks_=0;
}

void TitlePreview::adoptEndless(RestoredEndless restored)
{
    if(!restored.game || !restored.sidebarActor) { throw std::invalid_argument("Missing restored Endless state"); }
    // Load and validate resources with an inert sink before changing ownership.
    auto game=std::make_unique<EndlessHost>(renderer_,windowId_,resources_,std::move(*restored.game),sidebarActor_,scores_.tables[1]);
    *sidebarActor_=*restored.sidebarActor;
    const auto tag=restored.scoreTag;const auto skill=game->difficulty();
    menu_->suspendInput();host_.setFocused(false);playRequested_=false;showingMenu_=true;
    // Detach old loops before the replacement publishes its desired state.
    endScreen_.reset();board_.reset();tutorial_.reset();timeTrial_.reset();endless_.reset();fossil_.reset();endless_=std::move(game);
    endlessScoreTag_=tag;activeDifficulty_=skill;endlessWidthPhase_=endless_->game().widthPhase();
    sidebarRandom_=endless_->game().visualRandom();applicationRandom_=endless_->randomState();applicationRandom_.bindVisualRandom(sidebarRandom_);
    endless_->handleEvent(SDL_Event{},focused_);endless_->setAudio(audio_);
    scoreName_.reset();gameOverTicks_=0;scoreChecked_=false;introTicks_=0;introGreeting_=false;
    status_.clear();statusTicks_=0;
}

void TitlePreview::adoptFossil(RestoredFossil restored)
{
    if(!restored.game||!restored.sidebarActor) { throw std::invalid_argument("Missing restored Fossil state"); }
    auto actor=restored.sidebarActor;const auto tag=restored.scoreTag;
    // Load every resource before changing the active game or app actor.
    auto game=std::make_unique<FossilHost>(renderer_,windowId_,resources_,std::move(restored),scores_.tables[2]);
    menu_->suspendInput();host_.setFocused(false);playRequested_=false;showingMenu_=true;
    endScreen_.reset();board_.reset();tutorial_.reset();timeTrial_.reset();endless_.reset();fossil_.reset();fossil_=std::move(game);
    sidebarActor_=std::move(actor);fossilScoreTag_=tag;activeDifficulty_=2;
    sidebarRandom_=fossil_->game().visualRandom();applicationRandom_=fossil_->randomState();applicationRandom_.bindVisualRandom(sidebarRandom_);
    fossil_->handleEvent(SDL_Event{},focused_);fossil_->setAudio(audio_);fossil_->resumeMusic();
    scoreName_.reset();gameOverTicks_=0;scoreChecked_=false;introTicks_=0;introGreeting_=false;
    status_.clear();statusTicks_=0;
}
void TitlePreview::update()
{
    if (quitRequested_) { return; }
    if (ready() && showingMenu_ && !tutorial_ && !timeTrial_ && !endless_ && !fossil_ && focused_ && !paused()) {
        sidebarActor_->update([&](unsigned rank) { if (audio_) { audio_->sound(ComboAnnouncements::sound(rank)); } },
            [&] { return sidebarRandom_->Next(); });
    }
    if (showingMenu_ && !board_ && !tutorial_ && !timeTrial_ && !endless_ && !fossil_ && !paused() && focused_ && introTicks_ < 350) {
        ++introTicks_;
        if (audio_ && introTicks_ == 125) { audio_->sound("inchypop"); }
        if (audio_ && introTicks_ == 175 && introGreeting_) { audio_->sound("xwelcometodynomite"); }
    }
    if (statusTicks_ && !--statusTicks_) { status_.clear(); }
    if (saveNotice_) {
        saveNotice_->update();
        if (saveNotice_->result() != ConfirmationDialog::Result::Pending) { saveNotice_.reset(); returnToMenu(); }
        return;
    }
    if (saveDialogPending_) {
        try {
            if(fossil_) {
                auto snapshot=captureFossil(fossil_->game(),sidebarActor_,fossilScoreTag_,fossil_->campaignState());
                snapshot.thumbnail=saveThumbnail(renderer_);fossilSlotSnapshot_=std::move(snapshot);slotSnapshot_.reset();timeTrialSlotSnapshot_.reset();endlessSlotSnapshot_.reset();
            } else if(endless_) {
                auto snapshot=captureEndless(endless_->game(),sidebarActor_,endlessScoreTag_);
                snapshot.thumbnail=saveThumbnail(renderer_);endlessSlotSnapshot_=std::move(snapshot);slotSnapshot_.reset();timeTrialSlotSnapshot_.reset();fossilSlotSnapshot_.reset();
            } else if(timeTrial_) {
                auto snapshot=captureTimeTrial(timeTrial_->game(),sidebarActor_,timeTrialScoreTag_);
                snapshot.thumbnail=saveThumbnail(renderer_);timeTrialSlotSnapshot_=std::move(snapshot);slotSnapshot_.reset();endlessSlotSnapshot_.reset();fossilSlotSnapshot_.reset();
            } else {
                auto snapshot = captureStomped(*board_,resources_,activeResource_,activeDifficulty_);
                snapshot.thumbnail = saveThumbnail(renderer_);slotSnapshot_ = std::move(snapshot);timeTrialSlotSnapshot_.reset();endlessSlotSnapshot_.reset();fossilSlotSnapshot_.reset();
            }
            auto dialog = std::make_unique<SaveGameDialog>(renderer_,windowId_,resources_,properties_,SaveGameCatalog::slots(saveFile_));
            saveDialog_ = std::move(dialog);
        } catch (const std::exception& e) {
            std::cerr << "Could not open save slots: " << e.what() << '\n';setGameModalPaused(false);
            slotSnapshot_.reset();timeTrialSlotSnapshot_.reset();endlessSlotSnapshot_.reset();fossilSlotSnapshot_.reset();
        }
        saveDialogPending_ = false; return;
    }
    if (saveOverwrite_) {
        saveOverwrite_->update();
        if (saveOverwrite_->result() == ConfirmationDialog::Result::No) { saveOverwrite_.reset(); saveDialog_->resume(); }
        else if (saveOverwrite_->result() == ConfirmationDialog::Result::Yes) {
            try { openSaveDescription(); }
            catch (const std::exception& e) { std::cerr << "Could not open save description: " << e.what() << '\n'; saveDialog_->resume(); }
            saveOverwrite_.reset();
        }
        return;
    }
    if (saveDescription_) {
        saveDescription_->update();
        if (saveDescription_->result() == ScoreNameDialog::Result::Cancel) { saveDescription_.reset(); saveDialog_->resume(); }
        else if (saveDescription_->result() == ScoreNameDialog::Result::Okay) {
            try {
                auto notice = std::make_unique<ConfirmationDialog>(renderer_,windowId_,resources_,properties_,
                    properties_.string("GAME_SAVED"),properties_.string("YOUR_GAME_HAS_BEEN_SAVED__"),ConfirmationDialog::Buttons::Okay);
                const auto path=SaveGameCatalog::slotPath(saveFile_,unsigned(saveDialog_->selected()));
                if(fossilSlotSnapshot_) {
                    fossilSlotSnapshot_->description=saveDescription_->name();saveFossil(path,*fossilSlotSnapshot_);
                } else if(endlessSlotSnapshot_) {
                    endlessSlotSnapshot_->description=saveDescription_->name();saveEndless(path,*endlessSlotSnapshot_);
                } else if(timeTrialSlotSnapshot_) {
                    timeTrialSlotSnapshot_->description=saveDescription_->name();saveTimeTrial(path,*timeTrialSlotSnapshot_);
                } else {
                    slotSnapshot_->description=saveDescription_->name();saveStomped(path,*slotSnapshot_);
                }
                saveNotice_ = std::move(notice);
                saveDescription_.reset(); saveDialog_.reset(); slotSnapshot_.reset();timeTrialSlotSnapshot_.reset();endlessSlotSnapshot_.reset();fossilSlotSnapshot_.reset();
                status_.clear(); statusTicks_ = 0;
            } catch (const std::exception& e) { std::cerr << "Could not save slot: " << e.what() << '\n'; saveDescription_->saveFailed(); }
        }
        return;
    }
    if (saveDialog_) {
        saveDialog_->update();
        if (saveDialog_->result() == SaveGameDialog::Result::Cancel) {
            saveDialog_.reset();slotSnapshot_.reset();timeTrialSlotSnapshot_.reset();endlessSlotSnapshot_.reset();fossilSlotSnapshot_.reset();setGameModalPaused(false);
        } else if (saveDialog_->result() == SaveGameDialog::Result::Save) {
            try {
                if (saveDialog_->entry().occupied) {
                    saveOverwrite_ = std::make_unique<ConfirmationDialog>(renderer_,windowId_,resources_,properties_,
                        properties_.string("OVERWRITE_SAVED_GAME"),properties_.string("THIS_GAME_SLOT_ALREADY_HAS_A_SAVED_GAME__"));
                } else { openSaveDescription(); }
            } catch (const std::exception& e) { std::cerr << "Could not prepare save: " << e.what() << '\n'; saveDialog_->resume(); }
        }
        return;
    }
    if (savePending_) {
        try {
            auto notice = std::make_unique<ConfirmationDialog>(renderer_,windowId_,resources_,properties_,
                properties_.string("GAME_SAVED"),properties_.string("YOUR_GAME_HAS_BEEN_SAVED__"),ConfirmationDialog::Buttons::Okay);
            if(fossil_) { saveFossil(saveFile_,captureFossil(fossil_->game(),sidebarActor_,fossilScoreTag_,fossil_->campaignState())); }
            else if(endless_) { saveEndless(saveFile_,captureEndless(endless_->game(),sidebarActor_,endlessScoreTag_)); }
            else if(timeTrial_) { saveTimeTrial(saveFile_,captureTimeTrial(timeTrial_->game(),sidebarActor_,timeTrialScoreTag_)); }
            else { saveStomped(saveFile_,captureStomped(*board_,resources_,activeResource_,activeDifficulty_)); }
            saveNotice_ = std::move(notice); status_.clear(); statusTicks_ = 0;
        } catch (const std::exception& e) {
            std::cerr << "Could not save game: " << e.what() << '\n';
            setGameModalPaused(false); status_ = "Could not save game."; statusTicks_ = 200;
        }
        savePending_ = false; return;
    }
    if (replayPending_) {
        try { if(fossil_) { startFossil(true); } else if(endless_) { startEndless(true); } else if(timeTrial_) { startTimeTrial(true); } else { startBoard(true); } }
        catch (const std::exception& e) {
            std::cerr << "Could not replay game: " << e.what() << '\n';
            if(board_) { board_->setModalPaused(false); }
            if(timeTrial_) { timeTrial_->setModalPaused(false); }
            if(endless_) { endless_->setModalPaused(false); }
            if(fossil_) { fossil_->setModalPaused(false); }
        }
        replayPending_ = false; return;
    }
    if (scoreName_) {
        scoreName_->update();
        if (scoreName_->result() == ScoreNameDialog::Result::Okay) {
            try {
                auto name = scoreName_->name().substr(0,15);
                const unsigned mode=fossil_?2:endless_ ? 1 : timeTrial_ ? 3 : 0;
                auto table = scores_.tables[mode];
                const auto raw = board_ ? std::uint32_t(board_->score()) : 0u;
                const auto value = fossil_?fossil_->game().score():endless_ ? endless_->game().score() : timeTrial_ ? timeTrial_->results()->stats().score() :
                    std::int32_t(raw <= 0x7fffffffu ? std::int64_t(raw) : std::int64_t(raw)-0x100000000ll);
                const auto tag=fossil_?fossilScoreTag_:endless_ ? endlessScoreTag_ : timeTrial_ ? timeTrialScoreTag_ : board_->scoreTag();
                if (!table.insert({tag,scoreName_->name(),value})) { throw std::runtime_error("Result no longer qualifies"); }
                auto displayTable = table;
                saveHighScoreTable(scoresDirectory_,table);
                scores_.tables[mode] = std::move(table);
                if (endScreen_) { endScreen_->setScores(displayTable); }
                if (fossil_) { fossil_->setScores(displayTable); }
                if (timeTrial_) { timeTrial_->setScores(displayTable); }
                if (endless_) { endless_->setScores(std::move(displayTable)); }
                lastScoreName_ = std::move(name);
                try { saveLastScoreName(scoresDirectory_,lastScoreName_); }
                catch (const std::exception& e) { std::cerr << "Could not save last score name: " << e.what() << '\n'; }
                scoreName_.reset();
                if(board_) { board_->setModalPaused(false); }
                if(timeTrial_) { timeTrial_->setModalPaused(false); }
                if(endless_) { endless_->setModalPaused(false); }
                if(fossil_) { fossil_->setModalPaused(false); }
            } catch (const std::exception& e) { std::cerr << "Could not save high score: " << e.what() << '\n'; scoreName_->saveFailed(); }
        } else if (scoreName_->result() == ScoreNameDialog::Result::Cancel) {
            scoreName_.reset();
            if(board_) { board_->setModalPaused(false); }
            if(timeTrial_) { timeTrial_->setModalPaused(false); }
            if(endless_) { endless_->setModalPaused(false); }
            if(fossil_) { fossil_->setModalPaused(false); }
        }
        return;
    }
    if (newGamePending_) {
        if(tutorial_) { returnToMenu();return; } // Native app+4244 bypasses confirmation.
        // 0x41E770 bypasses confirmation only once game+305 is set.
        if ((fossil_ && (fossil_->game().phase()==FossilRuntime::Phase::GameOver||fossil_->game().campaignComplete())) || (endless_ && endless_->game().motion().phase()==EndlessMotion::Phase::GameOver) || (timeTrial_ && timeTrial_->game().won()) || (board_ && board_->pressure().phase() == StompedPressure::Phase::GameOver)) { returnToMenu(); }
        else {
            try {
                newGame_ = std::make_unique<ConfirmationDialog>(renderer_,windowId_,resources_,properties_,
                    properties_.string("FOSSAPP_NEW_GAME"),properties_.string("ARE_YOU_SURE_YOU_WANT_TO_QUIT_THE_CURRENT_GAME"));
            } catch (const std::exception& e) {
                std::cerr << "Could not open New Game: " << e.what() << '\n';
                if(board_) { board_->setModalPaused(false); }
                if(timeTrial_) { timeTrial_->setModalPaused(false); }
                if(endless_) { endless_->setModalPaused(false); }
                if(fossil_) { fossil_->setModalPaused(false); }
            }
        }
        newGamePending_ = false; return;
    }
    if (newGame_) {
        newGame_->update();
        const auto result = newGame_->result();
        if (result != ConfirmationDialog::Result::Pending) {
            newGame_.reset();
            if (result == ConfirmationDialog::Result::Yes) { returnToMenu(); }
            else {
                if(board_) { board_->setModalPaused(false); }
                if(timeTrial_) { timeTrial_->setModalPaused(false); }
                if(endless_) { endless_->setModalPaused(false); }
                if(fossil_) { fossil_->setModalPaused(false); }
            }
        }
        return;
    }
    if (highScoresPending_) {
        try { highScores_ = std::make_unique<HighScoresDialog>(renderer_,windowId_,resources_,properties_,scores_); }
        catch (const std::exception& e) { std::cerr << "Could not open High Scores: " << e.what() << '\n'; }
        highScoresPending_ = false; return;
    }
    if (highScores_) {
        highScores_->update();
        if (highScores_->closeRequested()) { highScores_.reset(); options_->suspendInput(); }
        return;
    }
    if (creditsPending_) {
        try { credits_ = std::make_unique<CreditsDialog>(renderer_,windowId_,resources_); }
        catch (const std::exception& e) { std::cerr << "Could not open Credits: " << e.what() << '\n'; }
        creditsPending_ = false; return;
    }
    if (credits_) {
        credits_->update();
        const auto url = credits_->takeUrlRequest();
        if (!url.empty()) {
            try {
                if (!openUrl_ || !openUrl_(url)) { std::cerr << "Could not open Credits link: " << url << '\n'; }
            } catch (const std::exception& e) { std::cerr << "Could not open Credits link: " << e.what() << '\n'; }
        }
        if (credits_->closeRequested()) { credits_.reset(); options_->suspendInput(); }
        return;
    }
    if (exitPending_) {
        try {
            exit_ = std::make_unique<ConfirmationDialog>(renderer_,windowId_,resources_,properties_,
                properties_.string("EXIT_GAME"),properties_.string("ARE_YOU_SURE_YOU_WANT_TO_EXIT_DYNOMITE"));
        } catch (const std::exception& e) {
            std::cerr << "Could not open Exit Game: " << e.what() << '\n';
            if (board_) { board_->setModalPaused(false); }
            if(tutorial_) { tutorial_->setModalPaused(false); }
            if(timeTrial_) { timeTrial_->setModalPaused(false); }
            if(endless_) { endless_->setModalPaused(false); }
            if(fossil_) { fossil_->setModalPaused(false); }
        }
        exitPending_ = false;
        return;
    }
    if (exit_) {
        exit_->update();
        if (exit_->result() == ConfirmationDialog::Result::Yes) { quitRequested_ = true; }
        else if (exit_->result() == ConfirmationDialog::Result::No) {
            exit_.reset(); menu_->suspendInput();
            if (board_) { board_->setModalPaused(false); }
            if(tutorial_) { tutorial_->setModalPaused(false); }
            if(timeTrial_) { timeTrial_->setModalPaused(false); }
            if(endless_) { endless_->setModalPaused(false); }
            if(fossil_) { fossil_->setModalPaused(false); }
        }
        return;
    }
    if (optionsPending_) {
        try { options_ = std::make_unique<OptionsDialog>(renderer_,windowId_,resources_,properties_,settings_); }
        catch (const std::exception& e) {
            std::cerr << "Could not open Options: " << e.what() << '\n';
            if (board_) { board_->setModalPaused(false); }
            if(tutorial_) { tutorial_->setModalPaused(false); }
            if(timeTrial_) { timeTrial_->setModalPaused(false); }
            if(endless_) { endless_->setModalPaused(false); }
            if(fossil_) { fossil_->setModalPaused(false); }
        }
        optionsPending_ = false;
        return;
    }
    if (options_) {
        options_->update();
        if (options_->closeRequested()) {
            if (options_->cancelled()) {
                options_.reset(); menu_->suspendInput();
                if (board_) { board_->setModalPaused(false); }
                if(tutorial_) { tutorial_->setModalPaused(false); }
                if(timeTrial_) { timeTrial_->setModalPaused(false); }
                if(endless_) { endless_->setModalPaused(false); }
                if(fossil_) { fossil_->setModalPaused(false); }
                return;
            }
            try {
                if (options_->settings().customCursors) { ensureCursors(); }
                if (applySettings_ && !applySettings_(options_->settings())) { options_->applyFailed(); return; }
                settings_ = options_->settings(); options_.reset(); menu_->suspendInput();
                if (board_) { board_->setDangerLineShake(settings_.dangerLineShake); board_->setModalPaused(false); }
                if(tutorial_) { tutorial_->setModalPaused(false); }
                if(timeTrial_) { timeTrial_->setModalPaused(false); }
                if(endless_) { endless_->setModalPaused(false); }
                if(fossil_) { fossil_->setModalPaused(false); }
            } catch (const std::exception& e) { std::cerr << "Could not apply Options: " << e.what() << '\n'; options_->applyFailed(); }
        }
        return;
    }
    if(tutorial_) {
        if(focused_) {
            tutorial_->update();
            if(tutorial_->completed()) { returnToMenu(); }
        }
        return;
    }
    if(fossil_) {
        if(!focused_) { return; }
        fossil_->update();
        if(fossil_->takeResultsRequest()&&scores_.tables[2].qualifies(fossil_->game().score(),fossilScoreTag_)) {
            try {
                scoreName_=std::make_unique<ScoreNameDialog>(renderer_,windowId_,resources_,properties_,lastScoreName_);
                fossil_->setModalPaused(true);menu_->suspendInput();
            } catch(const std::exception& e) { std::cerr<<"Could not open score name dialog: "<<e.what()<<'\n'; }
        }
        return;
    }
    if(endless_) {
        if(!focused_) { return; }
        endless_->update();
        if(endless_->takeResultsRequest()) {
            if(scores_.tables[1].qualifies(endless_->game().resultScore(),endlessScoreTag_)) {
                try {
                    scoreName_=std::make_unique<ScoreNameDialog>(renderer_,windowId_,resources_,properties_,lastScoreName_);
                    endless_->setModalPaused(true);menu_->suspendInput();
                } catch(const std::exception& e) { std::cerr<<"Could not open score name dialog: "<<e.what()<<'\n'; }
            }
        }
        return;
    }
    if(timeTrial_) {
        if(!focused_) { return; }
        timeTrial_->update();
        if(timeTrial_->takeResultsRequest()) {
            const auto value=timeTrial_->results()->stats().score();
            if(scores_.tables[3].qualifies(value,timeTrialScoreTag_)) {
                try {
                    scoreName_=std::make_unique<ScoreNameDialog>(renderer_,windowId_,resources_,properties_,lastScoreName_);
                    timeTrial_->setModalPaused(true);menu_->suspendInput();
                } catch(const std::exception& e) { std::cerr<<"Could not open score name dialog: "<<e.what()<<'\n'; }
            }
        }
        return;
    }
    if (board_) {
        const bool endedTick = !board_->paused() && board_->pressure().phase() == StompedPressure::Phase::GameOver;
        board_->update();
        if (endedTick && !scoreChecked_ && gameOverTicks_ == 124 && audio_) { audio_->sound("inchypop"); }
        if (endScreen_ && !board_->paused()) { endScreen_->update(); }
        if (endedTick && !scoreChecked_ && ++gameOverTicks_ >= 350) {
            scoreChecked_ = true;
            try {
                endScreen_ = std::make_unique<StompedEndScreen>(renderer_,windowId_,resources_,properties_,
                    StompedEndStats{board_->gameTime(),board_->babiesHatched(),board_->roundNumber()-1,board_->score(),board_->bestCombo()},scores_.tables[0]);
                board_->showEndScreen();
            } catch (const std::exception& e) { std::cerr << "Could not open Stomped results: " << e.what() << '\n'; }
            const auto raw = std::uint32_t(board_->score());
            const auto value = std::int32_t(raw <= 0x7fffffffu ? std::int64_t(raw) : std::int64_t(raw)-0x100000000ll);
            if (scores_.tables[0].qualifies(value,board_->scoreTag())) {
                try {
                    scoreName_ = std::make_unique<ScoreNameDialog>(renderer_,windowId_,resources_,properties_,lastScoreName_);
                    board_->setModalPaused(true); menu_->suspendInput();
                } catch (const std::exception& e) { std::cerr << "Could not open score name dialog: " << e.what() << '\n'; }
            }
        }
        return;
    }
    if (!ready()) {
        menu_->loadNext();
        play_.mVisible = ready();
    }
    if (playRequested_) {
        // After the complete event batch, not from a widget callback.
        host_.setFocused(false);
        showingMenu_ = true;
        introTicks_ = 0;
        playRequested_ = false;
    }
    if (showingMenu_) {
        menu_->update();
        if(menu_->takeTutorialRequest()) {
            try { startTutorial(); }
            catch(const std::exception& error) { menu_->suspendInput();std::cerr<<"Could not start Tutorial: "<<error.what()<<'\n';status_="Could not start Tutorial.";statusTicks_=200; }
            return;
        }
        if(menu_->takeEndlessStart()) {
            try { startEndless(); }
            catch(const std::exception& error) {
                menu_->suspendInput();std::cerr<<"Could not start Endless: "<<error.what()<<'\n';
                status_="Could not start Endless.";statusTicks_=200;
            }
            return;
        }
        if(menu_->takeFossilStart()) {
            try { startFossil(); }
            catch(const std::exception& error) { menu_->suspendInput();std::cerr<<"Could not start Fossil: "<<error.what()<<'\n';status_="Could not start Fossil.";statusTicks_=200; }
            return;
        }
        if(menu_->takeTimeTrialStart()) {
            try { startTimeTrial(); }
            catch(const std::exception& error) {
                menu_->suspendInput();std::cerr<<"Could not start Time Trial: "<<error.what()<<'\n';
                status_="Could not start Time Trial.";statusTicks_=200;
            }
            return;
        }
        if (menu_->takeContinueRequest()) {
            try {
                const int index = menu_->saveGame();
                if (index < 0 || std::size_t(index) >= menu_->saves().entries.size()) { throw std::runtime_error("No save selected"); }
                const auto& entry = menu_->saves().entries[std::size_t(index)];
                if (entry.source == SaveGameEntry::Source::Native) {
                    if (!entry.error.empty()) { throw std::runtime_error(entry.error); }
                    if (entry.mode != "Stomped Puzzle" && entry.mode != "Time Trial" && entry.mode != "Endless Puzzle" && entry.mode != "Fossil Puzzle") {
                        menu_->suspendInput(); status_ = "This game mode is not available yet."; statusTicks_ = 200; return;
                    }
                    loadNativeSave(entry.resource); return;
                }
                const auto path=entry.source==SaveGameEntry::Source::PortSlot ? entry.path : saveFile_;
                if(readPortSaveMode(path)==PortSaveMode::Fossil) {
                    adoptFossil(restoreFossil(readFossil(path)));return;
                }
                if(readPortSaveMode(path)==PortSaveMode::Endless) {
                    adoptEndless(restoreEndless(readEndless(path)));
                    if(audio_) { audio_->music(endless_->game().started() ? MusicCue::Endless : MusicCue::StompedReady); }
                    return;
                }
                if(readPortSaveMode(path)==PortSaveMode::TimeTrial) {
                    adoptTimeTrial(restoreTimeTrial(readTimeTrial(path)));
                    if(audio_) { audio_->music(timeTrial_->game().started() ? MusicCue::TimeTrial : MusicCue::StompedReady); }
                    return;
                }
                const auto snapshot = readStomped(path);
                auto board = restoreStomped(renderer_,windowId_,resources_,snapshot);
                activeResource_ = snapshot.resource; activeDifficulty_ = snapshot.difficulty;
                menu_->suspendInput(); endScreen_.reset(); endless_.reset();fossil_.reset(); timeTrial_.reset(); tutorial_.reset(); board_ = std::move(board);
                adoptSidebar();
                if (snapshot.stateVersion < 10) { sidebarActor_->enableBlink(); }
                introTicks_ = 0; introGreeting_ = false;
                if (audio_) { audio_->music(MusicCue::Stomped); board_->setAudio(audio_); }
                gameOverTicks_ = 0; scoreChecked_ = false; status_.clear(); statusTicks_ = 0;
            } catch (const std::exception& e) {
                menu_->suspendInput(); std::cerr << "Could not continue game: " << e.what() << '\n';
                status_ = "Could not open saved game."; statusTicks_ = 200;
            }
            return;
        }
        if (menu_->takeStompedStart()) {
            try {
                startBoard();
            } catch (const std::exception& error) {
                menu_->suspendInput();
                std::cerr << "Could not open Stomped snapshot: " << error.what() << '\n';
            }
        }
    }
    else { host_.update(); }
}

void TitlePreview::draw()
{
    if(fossil_) { fossil_->draw([&](SdlUiGraphics& screen) { menu_->drawSidebar(screen,*sidebarActor_); }); }
    else if(endless_) { endless_->draw([&](SdlUiGraphics& screen) { menu_->drawSidebar(screen,*sidebarActor_); }); }
    else if(timeTrial_) { timeTrial_->draw([&](SdlUiGraphics& screen) { menu_->drawSidebar(screen,*sidebarActor_); }); }
    else if(tutorial_) { tutorial_->draw([&](SdlUiGraphics& screen) { menu_->drawSidebar(screen,*sidebarActor_); }); }
    else if (board_) { board_->draw(); }
    else if (showingMenu_) { menu_->draw(introTicks_,introGreeting_); }
    else {
        SdlUiGraphics graphics(renderer_);
        title_.draw(graphics, 0, 0);
        auto bar = greenbar_.bounds();
        bar.w = int(bar.w * progress());
        if (bar.w > 0) { graphics.DrawImage(greenbar_.texture(), bar, 152, 406); }
        if (play_.mVisible) {
            graphics.SetColor({0,0,0,150});
            graphics.FillRect(190, 432, 260, 40);
        }
        host_.draw(renderer_);
    }
    if (endScreen_) { endScreen_->drawPanel(board_->fieldDrawOffset()); }
    if (showingMenu_ && !tutorial_ && !timeTrial_ && !endless_ && !fossil_) {
        if (board_) { board_->drawSidebar(); }
        else { SdlUiGraphics screen(renderer_); menu_->drawSidebar(screen,*sidebarActor_); }
    }
    if (board_ && board_->pressure().phase() == StompedPressure::Phase::GameOver) {
        const auto offset = board_->fieldDrawOffset();
        SdlUiGraphics field(renderer_,150+offset.x,offset.y); field.ClipRect(-offset.x,-offset.y,490,480);
        menu_->drawInchy(field,40,60,InchyIntroKind::GameOver,gameOverTicks_);
    }
    if (board_) { board_->drawGameOver(); }
    if (endScreen_) { endScreen_->drawReplay(); }
    if (options_) { options_->draw(); }
    if (exit_) { exit_->draw(); }
    if (newGame_) { newGame_->draw(); }
    if (credits_) { credits_->draw(); }
    if (highScores_) { highScores_->draw(); }
    if (scoreName_) { scoreName_->draw(); }
    if (saveDialog_) { saveDialog_->draw(); }
    if (saveDescription_) { saveDescription_->draw(); }
    if (saveOverwrite_) { saveOverwrite_->draw(); }
    if (saveNotice_) { saveNotice_->draw(); }
    if (!status_.empty()) {
        SdlUiGraphics g(renderer_); g.SetFont(&font_); g.SetColor({255,255,255,255}); g.DrawString(status_,160,468);
    }
    drawCursor();
}

void TitlePreview::ensureCursors()
{
    const char* names[] = {"images/cursor1","images/pointer2","images/overhand"};
    for (unsigned i = 0; i < cursors_.size(); ++i) {
        if (!cursors_[i]) { cursors_[i] = std::make_unique<UiImage>(renderer_,resources_.load(names[i])); }
    }
}
void TitlePreview::drawCursor()
{
    if (!settings_.customCursors || !focused_ || !pointerInside_) { return; }
    const int kind = saveNotice_ ? saveNotice_->cursorKind() : saveOverwrite_ ? saveOverwrite_->cursorKind() : saveDescription_ ? saveDescription_->cursorKind() : saveDialog_ ? saveDialog_->cursorKind() : scoreName_ ? scoreName_->cursorKind() : highScores_ ? highScores_->cursorKind() : newGame_ ? newGame_->cursorKind() : credits_ ? credits_->cursorKind() : exit_ ? exit_->cursorKind() : options_ ? options_->cursorKind() : endScreen_ && endScreen_->cursorKind() ? endScreen_->cursorKind() : fossil_ ? fossil_->cursorKind() : endless_ ? endless_->cursorKind() : timeTrial_ ? timeTrial_->cursorKind() : tutorial_ ? tutorial_->cursorKind() : board_ ? board_->cursorKind() : showingMenu_ ? menu_->cursorKind() : host_.cursorKind();
    const auto& cursor = *cursors_[std::size_t(std::clamp(kind,0,2))];
    SdlUiGraphics g(renderer_);
    cursor.draw(g,pointer_.x-cursor.bounds().w/2,pointer_.y-cursor.bounds().h/2);
}
