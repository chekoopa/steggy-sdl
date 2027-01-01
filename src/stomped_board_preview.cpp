#include "tank_voice.h"
#include "stomped_board_preview.h"

#include <cmath>
#include <utility>
#include <stdexcept>
#include <iostream>
#include <algorithm>
#include <variant>
#include <type_traits>
#include "properties.h"
#include "field_shake.h"

namespace {
EggRandom boardRandom(std::uint32_t seed, std::shared_ptr<Sexy::LegacyMTRand> visual,
    const std::optional<EggRandom>& continued)
{
    if (continued) { return *continued; } // Copy both application streams before the first EGG read.
    // C++17 elides this prvalue into random_, retaining the supplied shared MT identity.
    return EggRandom(seed>>1,seed,std::move(visual));
}
PreparedStompedGrid prepareBoardGrid(const StompedGrid& source, EggRandomSource& random, bool tutorial)
{
    auto prepared = prepareStompedGrid(source,random);
    if (!tutorial) { return prepared; }
    // 0x40EF4F..0x40EFE7 runs AFTER the complete 0x4171C0 read, including its
    // attachment/type20 RNG. 0x416800 clears type/baby bits, retaining bonuses.
    for (int row = 4; row < 10; ++row) {
        for (int col = 0; col < 10; ++col) {
            prepared.dynamites.take({col,row});
            prepared.grid.cells[std::size_t(col*StompedGrid::rows+row)] &= 0xfffffe00u;
        }
    }
    auto& attachments = prepared.grid.attachments;
    attachments.erase(std::remove_if(attachments.begin(),attachments.end(),[](EggCellPosition p) {
        return p.column < 10 && p.row >= 4 && p.row < 10;
    }),attachments.end());
    // 0x416800 retains lastRow. The following 0x4159F0 only positions the
    // existing rows offscreen; it does not trim the grid a second time.
    return prepared;
}
}

StompedBoardPreview::StompedBoardPreview(SDL_Renderer* renderer, Uint32 windowId,
    const ImageLoader& resources, StompedLevels levels, int difficulty, std::uint32_t randomSeed, Start start,
    std::shared_ptr<ComboAnnouncements> announcer, std::shared_ptr<Sexy::LegacyMTRand> visual,
    std::optional<EggRandom> continuedRandom, bool tutorial)
    : renderer_(renderer), windowId_(windowId), scoreTag_(randomSeed), levels_(std::move(levels)),
      progress_(levels_,difficulty), scoring_(difficulty), grid_(round().grid), eggShake_(randomSeed),
      pressure_(progress_.interval(round().intervalParameter),grid_),
      arrival_(round().targetWidth,round().horizontalOffset),
      queue_(round()), random_(boardRandom(randomSeed,std::move(visual),continuedRandom)),
      sidebar_(renderer, resources.load("images/sidebar")), background_(renderer, resources.load("images/jungleback")),
      eggs_(renderer, resources.load("images/eggsheet")), bomb_(renderer, resources.load("images/bomb")),
      sparks_(renderer, resources.load("images/sparksheet")), buttons_(renderer, resources.load("images/sidebarbuttons")),
      score_(renderer, resources.load("images/scorefont")), leftWall_(renderer, resources.load("images/leftwall")),
      rightWall_(renderer, resources.load("images/rightwall")), overlap_(renderer, resources.load("images/menuoverlap")),
      sling_(renderer, resources.load("images/slingshot")),
      cleared_(renderer, resources.load("images/cleared")),
      dynamiteSheet_(renderer, resources.load("images/dynamitesheet")),
      bonusEggs_(renderer, resources.load("images/bonus(egg)sheet")),
      bonusViews_(renderer, resources.load("images/bonus(view)sheet")), aimX_(renderer, resources.load("images/aimx")),
      pauseButtons_(renderer, resources.load("images/pausebuttons",false)),
      gameOver_(renderer, resources.load("images/gameover")), mamaMeter_(renderer, resources.load("images/mamameter")),
      mamaPortrait_(renderer, resources.load("images/mamaportrait")),
      thermoGlow_(renderer, resources.load("images/thermoglow")),
      booms_(renderer, resources.load("images/boomsheet")),
      yolkSheet_(renderer, resources.load("images/yolksheet")), eggWhite_(renderer, resources.load("images/eggwhite")),
      wowStars_(renderer, resources.load("images/wowstarsheet")),
      babySheet_(renderer, resources.load("images/babysheet")),
      rubberBand_(renderer, resources.load("images/rubberband")), handSheet_(renderer, resources.load("images/handsheet")), steggy_(renderer, resources.load("images/steggy")),
      steggyTerror_(renderer, resources.load("images/steggyterror")), alert_(renderer, resources.load("images/alert")),
      eggPiles_(renderer, resources.load("images/eggpilesheet")), rope_(renderer, resources.load("images/rope")),
      ceiling_(renderer, resources.load("images/ceiling")), foot_(renderer, resources.load("images/foot")),
      tankSheet_(renderer, resources.load("images/tanksheet")), tankEyes_(renderer, resources.load("images/tankeyesheet")),
      tankMouth_(renderer, resources.load("images/tankmouthsheet")), tankTerror_(renderer, resources.load("images/tankterror")),
      tankSweat_(renderer, resources.load("images/tanksweat")), textBalloons_(renderer, resources.load("images/textballoons")),
      textWords_(renderer, resources.load("images/textwords")),
      inchyView_(renderer,resources),
      popupFont_(BitmapFont::load(resources,"data/AnnounceFont.txt")), popupText_(renderer,popupFont_),
      newGame_(0, *this, buttons_, {0,0,102,52}, {103,0,102,52}),
      optionsButton_(1, *this, buttons_, {207,0,89,32}, {207,34,89,33}),
      exitButton_(2, *this, buttons_, {0,53,97,29}, {98,53,97,29}),
      pauseButton_(3, *this, pauseButtons_, {0,0,25,24}, {25,0,25,24}),
      saveButton_(4, *this, pauseButtons_, {100,0,25,24}, {125,0,25,24}),
      host_(windowId), tutorial_(tutorial)
{
    if (eggs_.bounds().w != 700 || eggs_.bounds().h != 39 || background_.bounds().w != 490 ||
        background_.bounds().h != 480 || bonusEggs_.bounds().w != 260 || bonusEggs_.bounds().h != 29 ||
        bonusViews_.bounds().w != 330 || bonusViews_.bounds().h != 34 || pauseButtons_.bounds().w != 202 || pauseButtons_.bounds().h != 24 ||
        score_.bounds().w != 187 || score_.bounds().h != 39 || mamaMeter_.bounds().w != 78 || mamaMeter_.bounds().h != 185 ||
        dynamiteSheet_.bounds().w != 144 || dynamiteSheet_.bounds().h != 48 ||
        thermoGlow_.bounds().w != 91 || thermoGlow_.bounds().h != 93 ||
        bomb_.bounds().w != 79 || bomb_.bounds().h != 101 || sparks_.bounds().w != 33 || sparks_.bounds().h != 11 ||
        booms_.bounds().w != 704 || booms_.bounds().h != 246 || yolkSheet_.bounds().w != 74 || yolkSheet_.bounds().h != 60 ||
        eggWhite_.bounds().w != 10 || eggWhite_.bounds().h != 10 || wowStars_.bounds().w != 60 || wowStars_.bounds().h != 11 ||
        babySheet_.bounds().w != 192 || babySheet_.bounds().h != 64 || rubberBand_.bounds().w != 1 ||
        rubberBand_.bounds().h != 12 || handSheet_.bounds().w != 729 || handSheet_.bounds().h != 118 || steggy_.bounds().w != 99 || steggy_.bounds().h != 114 ||
        steggyTerror_.bounds().w != 99 || steggyTerror_.bounds().h != 114 || alert_.bounds().w != 27 || alert_.bounds().h != 17) {
        throw std::runtime_error("Unsupported Stomped snapshot geometry or egg atlas");
    }
    validateRound(round());
    if (eggPiles_.bounds().w != 434 || eggPiles_.bounds().h != 95 || rope_.bounds().w != 26 || rope_.bounds().h != 8 ||
        ceiling_.bounds().w != 49 || ceiling_.bounds().h != 22 || foot_.bounds().w != 291 || foot_.bounds().h != 480 ||
        tankSheet_.bounds().w != 324 || tankSheet_.bounds().h != 122 || tankEyes_.bounds().w != 56 || tankEyes_.bounds().h != 13 ||
        tankMouth_.bounds().w != 68 || tankMouth_.bounds().h != 19 || tankTerror_.bounds().w != 108 || tankTerror_.bounds().h != 122 ||
        tankSweat_.bounds().w != 19 || tankSweat_.bounds().h != 34 || textBalloons_.bounds().w != 360 || textBalloons_.bounds().h != 71 ||
        textWords_.bounds().w != 498 || textWords_.bounds().h != 32) { throw std::runtime_error("Unsupported Stomped scenery atlas"); }
    const auto properties = Properties::parse(resources.readText("properties/default.xml"));
    roundCaptionTemplate_ = properties.string("ROUND_D");
    pausedCaption_ = properties.string("PAUSED");
    const auto eggPixels = resources.load("images/eggsheet");
    for (unsigned i = 1; i <= 4; ++i) {
        shellAtlases_.emplace_back(renderer,makeEggShellAtlas(eggPixels,resources.load("images/crackmask"+std::to_string(i),false)));
    }
    newGame_.Resize(24, 148, 104, 54);
    host_.add(newGame_);
    optionsButton_.Resize(31,243,91,34); optionsButton_.mDisabled = tutorial_; host_.add(optionsButton_);
    exitButton_.Resize(26,414,97,31); host_.add(exitButton_);
    pauseButton_.Resize(98,285,26,25); // Sidebar Resize, 0x4351B2.
    host_.add(pauseButton_);
    saveButton_.Resize(32,285,26,25); host_.add(saveButton_);
    auto prepared = prepareStompedGrid(round().grid,random_); // 0x40FF67: first read precedes Tutorial trimming.
    grid_ = std::move(prepared.grid);
    gridDynamites_ = std::move(prepared.dynamites);
    hatchMarks_.loaded(grid_);
    pressure_.reset(roundInterval(),grid_);
    loadNextEgg();
    feeder_.reset(250+horizontalOffset(),nextQueuedEgg());
    mouseX_ = 250+horizontalOffset();
    appSidebar_ = bool(announcer);
    announcements_ = announcer ? std::move(announcer) : std::make_shared<ComboAnnouncements>();
    announcements_->show(100);
    if (start == Start::Arrival) {
        arrival_.beginInitial(grid_);
        pressure_.reset(roundInterval(),grid_);
    }
}

void StompedBoardPreview::handleEvent(const SDL_Event& event, bool focused)
{
    if (modalPaused_) { host_.setFocused(false); return; }
    host_.setFocused(focused);
    if (focused && !newGameRequested_ && event.type == SDL_KEYDOWN && event.key.windowID == windowId_ &&
        !event.key.repeat && (event.key.keysym.sym == SDLK_ESCAPE || event.key.keysym.sym == SDLK_SPACE || event.key.keysym.sym == SDLK_p)) {
        setPaused(!paused_);
        return;
    }
    if (!newGameRequested_) { host_.handleEvent(event); }
    if (!focused || newGameRequested_ || paused() || pressure_.lost()) { return; }
    if (event.type == SDL_MOUSEMOTION && event.motion.windowID == windowId_ &&
        event.motion.x >= 150 && event.motion.x < 640 && event.motion.y >= 0 && event.motion.y < 480) {
        tutorialAim(event.motion.x-150,event.motion.y);
    }
    if (progress_.clearing() || chargeSwap_.active() || chargeFlash_ || arrival_.inputBlocked()) { return; }
    if (event.type == SDL_MOUSEBUTTONDOWN && event.button.windowID == windowId_ &&
        event.button.button == SDL_BUTTON_LEFT && event.button.x >= 150 && event.button.x < 640 &&
        event.button.y >= 0 && event.button.y < 480 && loaded_) {
        launchLoadedEgg();
    }
}
void StompedBoardPreview::setTutorialGates(std::uint8_t input580, std::uint8_t aim128, int countdown336)
{
    tutorialInput580_ = input580; tutorialAim128_ = aim128; tutorialCountdown336_ = countdown336;
}
void StompedBoardPreview::tutorialAim(int localX, int y)
{
    if (newGameRequested_ || paused() || pressure_.lost() || endScreen_ ||
        (tutorial_ && (tutorialInput580_ != 0 || tutorialCountdown336_ != 0))) { return; }
    // 0x404A30 does not test +128: it permits aim while shooting is disabled.
    mouseX_ = localX; mouseY_ = y; aimAtPointer();
}
bool StompedBoardPreview::tutorialClick() { return launchLoadedEgg(); }
bool StompedBoardPreview::launchLoadedEgg()
{
    if (newGameRequested_ || paused() || endScreen_ || pressure_.lost() || progress_.clearing() ||
        arrival_.inputBlocked() ||
        (tutorial_ && (tutorialInput580_ == 1 || tutorialAim128_ == 1 || tutorialCountdown336_ > 0))) { return false; }
    if (tutorial_) {
        // 0x404980 records an accepted click even when 0x4012A0 cannot launch.
        ++acceptedTutorialClicks_; progress_.fired();
    }
    if (chargeSwap_.active() || chargeFlash_ || !loaded_) { return false; }
    const auto id = nextFlightId_++;
    flights_.push_back({*loaded_,0,id});
    if (audioStartOnShot_) {
        audioStartOnShot_ = false;
        if (audio_) { audio_->music(MusicCue::Stomped); }
    }
    playSound("rubbershot");
    bandFlight_ = id;
    feeder_.shoot();
    launcher_.hand(SlingshotMotion::EggPosition{loaded_->x(),loaded_->y()});
    launcher_.fire(loaded_->velocityX(),loaded_->velocityY());
    queue_.fired(loaded_->type());
    progress_.fired();
    loaded_.reset();
    return true;
}
void StompedBoardPreview::clearTutorialDynamites()
{
    if (!tutorial_) { throw std::logic_error("Dynamite override requires Tutorial Stomped"); }
    gridDynamites_ = GridDynamites{}; grid_.attachments.clear();
}
void StompedBoardPreview::setTutorialPressure(int interval, int remaining)
{
    if (!tutorial_) { throw std::logic_error("Pressure override requires Tutorial Stomped"); }
    pressure_.setTutorialCounters(interval,remaining);
}
std::pair<unsigned,std::uint32_t> StompedBoardPreview::randomPreview() const
{
    auto copy = random_; return {copy.range(20),copy.fallback()};
}
void StompedBoardPreview::updateHatchMarks()
{
    if (tutorial_) { hatchMarks_.updateWithPeriod(grid_,boardWidth(),tutorialHatchPeriod_,[&] { return random_.nextVisual(); }); }
    else { hatchMarks_.update(grid_,boardWidth(),round().parameter,[&] { return random_.nextVisual(); }); }
}
void StompedBoardPreview::setPaused(bool paused)
{
    paused_ = paused;
    pauseButton_.setCrops({this->paused() ? 50 : 0,0,25,24},{this->paused() ? 75 : 25,0,25,24});
    host_.setFocused(false); // Cancel a captured press across the mode change.
    syncAudioLoops();
}
void StompedBoardPreview::setModalPaused(bool value)
{
    modalPaused_ = value;
    pauseButton_.setCrops({paused() ? 50 : 0,0,25,24},{paused() ? 75 : 25,0,25,24});
    host_.setFocused(false);
    syncAudioLoops();
}
void StompedBoardPreview::ButtonDepress(int id)
{
    if (id == 0) { newGameRequested_ = true; }
    else if (id == 1 && !tutorial_) { optionsRequested_ = true; }
    else if (id == 2) { exitRequested_ = true; }
    else if (id == 3) { setPaused(!paused_); }
    else if (id == 4 && !tutorial_) { saveRequested_ = true; }
}

void StompedBoardPreview::validateRound(const StompedRound& round)
{
    if (round.grid.serializedTail[23] == 1) { GridHatchMarks::period(round.parameter); }
    if (round.targetWidth < 57 || round.targetWidth > 490 || round.horizontalOffset < -490 ||
        round.horizontalOffset > 490 || !std::isfinite(round.grid.originY) || std::abs(round.grid.originY) > 10000 ||
        !std::isfinite(round.grid.lastRow) || round.grid.lastRow < -1 || round.grid.lastRow >= StompedGrid::rows ||
        round.grid.serializedTail[29] != 0) {
        throw std::runtime_error("Unsupported Stomped round geometry or grid mode");
    }
}

void StompedBoardPreview::advanceRound()
{
    const auto& next = levels_.rounds.at(progress_.nextIndex());
    validateRound(next);
    auto nextRandom = random_;
    auto prepared = prepareStompedGrid(next.grid,nextRandom); // 0x40FC30 first read; trim belongs to its later reload.
    auto nextGrid = std::move(prepared.grid);
    auto nextProgress = progress_;
    nextProgress.advance();
    auto nextArrival = arrival_;
    nextArrival.begin(next.targetWidth,next.horizontalOffset,nextGrid);
    auto nextPressure = pressure_;
    nextPressure.loadEntry(nextProgress.interval(next.intervalParameter),nextGrid,false);
    auto nextQueue = queue_;
    nextQueue.reset(next);
    const auto egg = nextQueue.next(nextGrid,nextRandom);
    std::optional<QueuedEgg> incoming;
    if (egg.type <= 19 && TimedBonuses::supports(egg.bonus)) { incoming = egg; }
    else { std::cerr << "Stomped next charge requires an unsupported type or bonus\n"; }
    const bool reuse = incoming && loaded_ && loaded_->type() == incoming->type && loaded_->bonus() == incoming->bonus;
    progress_ = std::move(nextProgress);
    pressure_ = std::move(nextPressure);
    arrival_ = std::move(nextArrival);
    scoring_.startRound();
    grid_ = std::move(nextGrid);
    gridDynamites_ = std::move(prepared.dynamites);
    hatchMarks_.loaded(grid_);
    queue_ = std::move(nextQueue);
    random_ = std::move(nextRandom);
    if (tutorial_) { tutorialHatchPeriod_ = GridHatchMarks::period(next.parameter); }
    chargeSwap_ = ChargeSwap{};
    pendingSwap_.reset();
    if (!incoming) { loaded_.reset(); }
    else if (!reuse) { pendingSwap_ = incoming; chargeSwap_.begin(); }
    feeder_.invalidateHeld();
    resolution_ = {};
    // RNG streams continue; next round uses its own grid and the first queue entry.
    std::cout << "Stomped round " << progress_.roundNumber() << ": record " << roundIndex()
        << ", " << round().title << ", cycle " << progress_.cycles() << '\n';
}

std::optional<QueuedEgg> StompedBoardPreview::nextQueuedEgg()
{
    const auto egg = queue_.next(grid_,random_,pressure_.cachedBottom());
    if (egg.type > 19 || !TimedBonuses::supports(egg.bonus)) {
        std::cerr << "Stomped queue stopped at position " << queue_.position()
            << ": unsupported egg type " << egg.type << " or bonus " << egg.bonus << '\n';
        return std::nullopt;
    }
    return egg;
}
void StompedBoardPreview::loadNextEgg()
{
    const auto egg = nextQueuedEgg();
    if (egg) { loaded_ = EggFlight::launch(250+horizontalOffset(),angle_,egg->type,egg->bonus); }
    loadedSpark_ = 0;
}
void StompedBoardPreview::updateFeeder()
{
    const auto egg = feeder_.update(250+horizontalOffset(),
        pressure_.phase() == StompedPressure::Phase::GameOver,[&] { return nextQueuedEgg(); },
        arrival_.gameTimeActive() && !progress_.clearing());
    if (feeder_.alertSound()) { playSound("alert"); }
    if (egg && !loaded_ && !pressure_.lost()) {
        // 0x4011F0 transfers ownership. The sling recomputes its aimed position next update.
        loaded_ = EggFlight::launch(250+horizontalOffset(),angle_,egg->egg.type,egg->egg.bonus);
        loaded_->placeLoaded(egg->x,egg->y);
        loadedSpark_ = egg->spark;
    }
}
void StompedBoardPreview::updateTank()
{
    tank_.update([&] { return random_.nextVisual(); });
}
void StompedBoardPreview::setAudio(AudioSink* audio)
{
    audio_ = audio; host_.setAudio(audio); pendingSounds_.clear(); audioDanger_ = false; syncAudioLoops();
}
void StompedBoardPreview::playSound(const char* name, unsigned delay)
{
    if (!audio_) { return; }
    if (delay) { pendingSounds_.push_back({delay,name}); }
    else { audio_->sound(name); }
}
void StompedBoardPreview::syncAudioLoops()
{
    if (!audio_) { return; }
    const bool running = !paused() && !endScreen_;
    audio_->loop(SoundLoop::Grind,grinding());
    audio_->loop(SoundLoop::Rumble,running && !arrival_.active() && !progress_.clearing() && !pressure_.lost() && pressure_.remaining() == 1);
}
bool StompedBoardPreview::grinding() const
{
    return !paused() && !endScreen_ && pressure_.phase() != StompedPressure::Phase::GameOver &&
        (arrival_.grinding() || (!arrival_.active() && !progress_.clearing() && (bonuses_.mask()&0x70)));
}
void StompedBoardPreview::reactTank(unsigned matched)
{
    tank_.react(matched,pressure_.dangerTicks() != 0,[&] { return random_.nextVisual(); });
    if(const auto* voice=tankReactionSound(tank_)) { playSound(voice); }
}

void StompedBoardPreview::positionLoaded()
{
    if (loaded_) {
        loaded_ = EggFlight::launch(250+horizontalOffset(),angle_,loaded_->type(),loaded_->bonus());
        loaded_->placeLoaded(loaded_->x(),loaded_->y()+float(chargeSwap_.offset()));
    }
}
void StompedBoardPreview::aimAtPointer()
{
    angle_ = EggFlight::aimAngle(250+horizontalOffset(),mouseX_,mouseY_);
    launcher_.aim(angle_);
    positionLoaded();
}

void StompedBoardPreview::updateChargeFlash()
{
    if (!chargeFlash_) { return; }
    auto& flash = *chargeFlash_;
    unsigned type = loaded_ ? loaded_->type() : 0;
    if (--flash.toggleTicks <= 0) {
        flash.toggleTicks = 15;
        flash.bomb = !flash.bomb;
        type = flash.bomb ? 0 : flash.originalType;
    }
    // 0x407E60 leaves a bomb when the effect expires, regardless of blink phase.
    if (--flash.remaining < 0) { type = 0; chargeFlash_.reset(); }
    if (loaded_) {
        const auto x = loaded_->x(), y = loaded_->y();
        loaded_ = EggFlight::launch(250+horizontalOffset(),angle_,type,0);
        loaded_->placeLoaded(x,y);
    }
}

std::optional<EggCellPosition> StompedBoardPreview::aimHint() const
{
    if (!aimGuide_.extended(mouseY_) || progress_.clearing() || chargeSwap_.active() || pressure_.lost()) { return std::nullopt; }
    // 0x402D90 makes its own preview projectile, even during the carrier throw.
    auto preview = EggFlight::launch(250+horizontalOffset(),angle_,1);
    preview.placeLoaded(preview.x(),preview.y()+float(chargeSwap_.offset()));
    return preview.traceAim(grid_,boardWidth(),250+horizontalOffset(),aimGuide_.cutoff(mouseY_)).landing;
}

void StompedBoardPreview::update()
{
    if (tutorial_ && tutorialCountdown336_ > 0) { return; }
    host_.update();
    if (newGameRequested_ || paused() || endScreen_) { return; }
    if (tutorial_) { ++tutorialTicks_; }
    if (!appSidebar_) { announcements_->update([&](unsigned rank) { playSound(ComboAnnouncements::sound(rank)); },[&] { return random_.nextVisual(); }); }
    for (auto i = pendingSounds_.begin(); i != pendingSounds_.end();) {
        if (--i->ticks == 0) { if (audio_) { audio_->sound(i->name); } i = pendingSounds_.erase(i); }
        else { ++i; }
    }
    if (!endScreen_ && arrival_.gameTimeActive() && !progress_.clearing() && pressure_.phase() != StompedPressure::Phase::GameOver) { ++gameTime_; }
    launcher_.update();
    if (chargeSwap_.update() && pendingSwap_) {
        loaded_ = EggFlight::launch(250+horizontalOffset(),angle_,pendingSwap_->type,pendingSwap_->bonus);
        loadedSpark_ = 0;
        pendingSwap_.reset();
    }
    launcher_.setVerticalOffset(chargeSwap_.offset());
    positionLoaded();
    unsigned pendingRewards=0;
    const auto updateDebris = [&] { pendingRewards=debris_.update(); };
    const auto dispatchRewards = [&] {
        // Native 406160 removes mixed-scene hatchlings AFTER all projectiles.
        // Retain particle birth/update clocks; defer only destructor effects.
        for(;pendingRewards;--pendingRewards) { playSound("reward");queue_.reward(); }
    };
    popups_.erase(std::remove_if(popups_.begin(),popups_.end(),[](ScorePopup& popup) { return !popup.update(); }),popups_.end());
    explosions_.erase(std::remove_if(explosions_.begin(),explosions_.end(),
        [](EggExplosion& effect) { return !effect.update(); }),explosions_.end());
    shells_.erase(std::remove_if(shells_.begin(),shells_.end(),
        [](EggShellFragment& effect) { return !effect.update(); }),shells_.end());
    falling_.erase(std::remove_if(falling_.begin(),falling_.end(),
        [](FallingEgg& egg) { return !egg.update(); }),falling_.end());
    fallingDynamites_.erase(std::remove_if(fallingDynamites_.begin(),fallingDynamites_.end(),
        [](FallingDynamite& d) { return !d.update(); }),fallingDynamites_.end());
    if (progress_.clearing()) {
        aimGuide_.update((bonuses_.mask()&1) != 0);
        updateFeeder();
        updateTank();
        updateDebris();
        pressure_.updateMeter();
        updateFlights(); // 0x406160 also runs during Cleared, before 0x411630.
        dispatchRewards();
        const auto previousTicks = progress_.settlementTicks();
        const bool ready = !transitionFailed_ && progress_.updateClear(grid_);
        for (unsigned tick : {50u,90u,130u,200u}) {
            if (previousTicks < tick && progress_.settlementTicks() >= tick) { playSound("inchypop"); }
        }
        if (previousTicks < 200 && progress_.settlementTicks() >= 200) {
            scoring_.awardClearBonus();
            addScorePopups(false); // 0x411630 awards after this tick's scene updates.
        }
        if (ready) {
            try { advanceRound(); }
            catch (const std::exception& error) {
                transitionFailed_ = true;
                std::cerr << "Could not advance Stomped round: " << error.what() << '\n';
            }
        }
        bonuses_.updateScene();
        syncAudioLoops();
        return;
    }
    if (arrival_.active()) {
        aimGuide_.update((bonuses_.mask()&1) != 0);
        updateFeeder();
        updateTank();
        updateDebris();
        updateHatchMarks();
        gridDynamites_.update();
        pressure_.beginArrivalTick(grid_,boardWidth());
        // 0x411740 calls the scene/projectile update before geometry/reload
        // and descent. Title hold does not suspend an already accepted shot.
        updateFlights();
        dispatchRewards();
        const int previousOffset = horizontalOffset();
        if (arrival_.update(grid_,round().grid)) {
            auto prepared = prepareBoardGrid(round().grid,random_,tutorial_);
            grid_ = std::move(prepared.grid);
            gridDynamites_ = std::move(prepared.dynamites);
            hatchMarks_.loaded(grid_);
            grid_.originY = RoundArrival::offscreenY(grid_);
            pressure_.loadEntry(roundInterval(),grid_,true);
            pressure_.descendTo(round().grid.originY);
        }
        // The sling's center can move under a stationary pointer during entry.
        if (horizontalOffset() != previousOffset) { aimAtPointer(); }
        pressure_.finishArrivalTick(grid_);
        // 0x411740 returns through the entry branch even when it clears +912.
        // The first gameplay-time increment belongs to the next update.
        bonuses_.updateScene();
        syncAudioLoops();
        return;
    }
    updateChargeFlash(); // 0x406AA0: frozen during entry and Cleared.
    for (const auto& award : bonuses_.updateActive()) {
        playSound("scoremultiplier"); // 0x4038D0, before the forty stars and point award.
        debris_.pointBonus(250+boardWidth()/2,190,[&] { return random_.nextVisual(); },[&] { return nextSceneOrder_++; });
        scoring_.awardPointBonus(award.type,award.multiplierMask);
        addScorePopups(true);
    }
    aimGuide_.update((bonuses_.mask()&1) != 0);
    updateFeeder();
    updateTank();
    updateDebris();
    updateHatchMarks();
    gridDynamites_.update();
    const bool previouslyLost = pressure_.lost();
    pressure_.beginTick(grid_,boardWidth(),bonuses_.mask(),[&](EggCellPosition cell, std::uint32_t word) {
        // 0x416F16 masks out both baby and bonus flags before 0x415A20.
        addEggEffects(cell,word&255,false);
    });
    if (!previouslyLost && pressure_.lost()) { announcements_->hide(); }
    if (pressure_.dangerTicks() && !audioDanger_ && !pressure_.lost()) { playSound("aooga"); }
    audioDanger_ = pressure_.dangerTicks() != 0;
    // 0x406AA0 counts the grid before its projectile list updates; 0x411740 then
    // tests that cached count. A match from this tick is observed on the next tick.
    auto clearProgress = progress_;
    const bool beginsClear = !pressure_.lost() && clearProgress.beginClear(grid_,boardWidth());
    updateFlights(); // The cached grid count decides the win AFTER this update.
    dispatchRewards();
    if (beginsClear) {
        progress_ = std::move(clearProgress);
        pressure_.applyRaise(grid_,bonuses_.mask());
        pressure_.clearRound();
        // The source winning branch falls through its now-inactive warning
        // clock (remaining=100), leaving 2 across Cleared and the next entry.
        mamaWarning_.update(pressure_.remaining());
        arrival_.beginClear();
        scoring_.beginClear();
        queue_.clearReward(); // 0x411740 clears game+264 in the winning branch.
        bonuses_.clearEffects();
        playSound("chime");
        bonuses_.updateScene();
        syncAudioLoops();
        return;
    }
    pressure_.applyRaise(grid_,bonuses_.mask());
    const auto previousPhase = pressure_.phase();
    pressure_.finishTick(grid_);
    if (previousPhase != StompedPressure::Phase::GameOver && pressure_.phase() == StompedPressure::Phase::GameOver) {
        recoilY_ = 60; // 0x411E36, before the first Game Over Draw.
        if (audio_) { audio_->music(MusicCue::GameOver); }
        playSound("footlands"); playSound("xgameover",175);
    }
    if (pressure_.phase() == StompedPressure::Phase::Playing) { mamaWarning_.update(pressure_.remaining()); }
    else if (pressure_.phase() == StompedPressure::Phase::GameOver) { mamaWarning_.reset(); }
    if (pressure_.phase() == StompedPressure::Phase::Playing && pressure_.remaining() > 0 && pressure_.remaining() < 4 && mamaWarning_.ticks() == 125) { playSound("warning"); }
    arrival_.updatePlaying(progress_.hasFired());
    if (pressure_.lost()) { loaded_.reset(); }
    bonuses_.updateScene();
    syncAudioLoops();
}

void StompedBoardPreview::updateFlights()
{
    for (std::size_t i = 0; i < flights_.size();) {
        auto& flight = flights_[i];
        const int previousX = int(flight.egg.x());
        flight.egg.update(grid_,boardWidth());
        // 0x4150B0: crossing the fixed board center moves the projectile behind the sling.
        if ((previousX > 250 && flight.egg.x() < 250) || (previousX < 250 && flight.egg.x() > 250)) {
            flight.foreground = false;
        }
        if (flight.egg.state() == EggFlight::State::Flying) { ++i; continue; }
        if (flight.egg.state() == EggFlight::State::Stopped) {
            std::cerr << "Stomped shot stopped outside supported flight geometry\n";
        } else {
            if (flight.egg.type() == 0) {
                playSound("explosion"); reactTank(100); // 0x4181B6 precedes Tank::react at 0x4181C9.
                resolution_ = resolveBombBlast(grid_,flight.egg.landing());
                recoilY_ = -50; // 0x4183C4, including an empty blast.
                scoring_.resolveBomb(resolution_,bonuses_.mask());
            } else {
                playSound("egglands");
                const int combo = scoring_.comboIndex();
                resolution_ = resolveEggMatch(grid_,flight.egg.landing(),flight.egg.type());
                scoring_.resolveShot(resolution_,flight.egg.type(),bonuses_.mask());
                if (resolution_.matched.size() >= 3) {
                    playSound("breakegg"); playSound("explosion");
                    if (bonuses_.mask()&14) { playSound("scoremultiplier"); }
                    if (combo >= 1 && combo <= 7) { announcements_->request(unsigned(combo)); }
                }
            }
            addScorePopups(true);
            addDestructionEffects(flight.egg.type() == 0 ? std::optional<EggCellPosition>(flight.egg.landing()) : std::nullopt);
            if (flight.egg.type() && !resolution_.matched.empty()) {
                reactTank(unsigned(resolution_.matched.size()));
            }
            for (const auto& egg : resolution_.detached) {
                falling_.emplace_back(egg,grid_,boardWidth());
                falling_.back().sceneOrder = nextSceneOrder_++;
                removeDynamite(egg.position,false);
            }
            if (pressure_.remaining() <= 1) { playSound("footfall"); }
            pressure_.completedShot(grid_);
        }
        if (bandFlight_ == flight.id) { bandFlight_.reset(); launcher_.endFlight(); }
        flights_.erase(flights_.begin()+std::ptrdiff_t(i));
    }
}

void StompedBoardPreview::addScorePopups(bool updateImmediately)
{
    if (tutorial_) { return; } // 0x40F0DE returns before native score/popup creation.
    const auto world = [&](EggCellPosition p) {
        return std::pair<int,int>{250-boardWidth()/2+p.column*33+(p.row%2 ? 16 : 0),
            int(double(grid_.originY)+p.row*33)};
    };
    for (const auto& award : scoring_.lastAwards()) {
        using Kind = ScoreAward::Kind;
        int x = 250, y = 270;
        if (award.kind == Kind::Point) { x += boardWidth()/2; y = 190; }
        else if (award.kind == Kind::Baby) {
            const auto xy = world(award.cell); x = xy.first+16; y = xy.second+6;
        } else if (award.kind == Kind::Match || award.kind == Kind::Bomb) {
            std::int64_t sumX = 0, sumY = 0;
            std::size_t count = 0;
            const auto accumulate = [&](EggCellPosition p) {
                const auto xy = world(p); sumX += xy.first; sumY += xy.second; ++count;
            };
            if (award.kind == Kind::Bomb) { for (const auto p : resolution_.bombTargets) { accumulate(p); } }
            else { for (const auto& egg : resolution_.matched) { accumulate(egg.position); } }
            if (!count) { continue; }
            x = int(sumX/std::int64_t(count)); y = int(sumY/std::int64_t(count));
        }
        const auto text = award.text();
        popups_.emplace_back(x,y,text,popupFont_.layout(text).width,popupFont_.height(),
            progress_.clearing() || award.kind == Kind::Clear,roundNumber() == 1);
        if (updateImmediately && !popups_.back().update()) { popups_.pop_back(); }
    }
}

void StompedBoardPreview::removeDynamite(EggCellPosition cell, bool destroyed)
{
    const auto dynamite = gridDynamites_.take(cell);
    if (!dynamite) { return; }
    const auto xy = GridDynamites::world(*dynamite,grid_,boardWidth());
    if (destroyed) {
        constexpr float speeds[] = {0.15f,0.25f,0.3f,0.35f,0.5f};
        explosions_.emplace_back(xy.first,xy.second,false,speeds[random_.nextVisual()%5]);
        explosions_.back().drawOrder = nextSceneOrder_++;
        explosions_.back().update();
    } else {
        fallingDynamites_.emplace_back(xy.first,xy.second,dynamite->frame);
        fallingDynamites_.back().drawOrder = nextSceneOrder_++;
        if (!fallingDynamites_.back().update()) { fallingDynamites_.pop_back(); }
    }
}

void StompedBoardPreview::addDestructionEffects(std::optional<EggCellPosition> bombImpact)
{
    const auto center = [&](EggCellPosition p) {
        return std::pair<int,int>{250-boardWidth()/2+p.column*33+(p.row%2 ? 16 : 0)+16,
            int(double(grid_.originY)+p.row*33)+16};
    };
    const auto explode = [&](EggCellPosition p, bool large) {
        const auto xy = center(p);
        explosions_.emplace_back(xy.first,xy.second,large);
        explosions_.back().drawOrder = nextSceneOrder_++;
        explosions_.back().update(); // Scene effects created by the projectile update run this same tick.
    };
    if (bombImpact) {
        explode(*bombImpact,true);
        for (const auto p : resolution_.bombTargets) {
            // 0x417020 emits each target flash/sound before its own debris.
            explode(p,false);playSound("explosion");
            const auto egg=std::find_if(resolution_.matched.begin(),resolution_.matched.end(),[&](const auto& item) {
                return item.position.column==p.column&&item.position.row==p.row;
            });
            if(egg!=resolution_.matched.end()) { addEggEffects(egg->position,egg->cell,true); }
        }
        return;
    }
    for (const auto& egg : resolution_.matched) { addEggEffects(egg.position,egg.cell,true); }
}

void StompedBoardPreview::addEggEffects(EggCellPosition cell, std::uint32_t word, bool destroyed)
{
    if (word&0x100u) { ++babiesHatched_; }
    const int x = 250-boardWidth()/2+cell.column*33+(cell.row%2 ? 16 : 0)+16;
    const int y = int(double(grid_.originY)+cell.row*33)+16;
    debris_.destroy(x,y,word,bonuses_.mask(),[&] { return random_.nextVisual(); },[&] { return nextSceneOrder_++; },[&] {
        bonuses_.collect({cell,word},grid_,boardWidth(),nextSceneOrder_++);
        playSound("popbonus");
    });
    if (word&0x100u) { playSound("mama1"); } // Both randomly selected native slots use this asset.
    const auto type = word&255;
    if (type >= 1 && type <= 20) {
        for (unsigned piece = 0; piece < 4; ++piece) {
            shells_.emplace_back(x,y,type,piece);
            shells_.back().drawOrder = nextSceneOrder_++;
            if (!shells_.back().update()) { shells_.pop_back(); }
        }
    }
    // Native 0x416800 runs after all four shell pieces have been added.
    removeDynamite(cell,destroyed);
}

std::size_t StompedBoardPreview::visibleEggs() const
{
    std::size_t count = 0;
    for (const auto cell : grid_.cells) {
        const auto type = cell & 255;
        if (type >= 1 && type <= 19) { ++count; }
    }
    return count;
}

void StompedBoardPreview::draw()
{
    const auto offset = fieldShakeOffset(pressure_.phase() == StompedPressure::Phase::GameOver,
        grinding(),pressure_.remaining(),[&] { return random_.nextVisual(); },dangerLineShake_ && pressure_.dangerTicks() != 0);
    if (pressure_.phase() == StompedPressure::Phase::GameOver) {
        drawOffset_ = {recoilX_,recoilY_}; recoilX_ /= 2; recoilY_ /= 2;
    } else { drawOffset_ = {offset.first,offset.second}; }
    SdlUiGraphics screen(renderer_);
    sidebar_.draw(screen, 0, 0);
    // 0x434F00: glyph width 17, advance width-2, total advance right-aligned at 124.
    const auto digits = std::to_string(score());
    int digitX = 124-int(digits.size())*15;
    for (const char digit : digits) {
        screen.DrawImage(score_.texture(), {(digit-'0')*17,0,17,39},digitX,62);
        digitX += 15;
    }
    {
        SdlUiGraphics field(renderer_,150+drawOffset_.x,drawOffset_.y);
        field.ClipRect(-drawOffset_.x,-drawOffset_.y,490,480);
        background_.draw(field, 0, 0);
        const auto& grid = grid_;
        const int centerX = 250 - boardWidth() / 2 + 16;
        const int y = int(grid.originY);
        const auto drawBonus = [&](unsigned bonus, int x, int y) {
            if (bonus >= 1 && bonus <= 10) {
                field.DrawImage(bonusEggs_.texture(), {int(bonus-1)*26,0,26,29},x-13,y-14);
            }
        };
        // Grid Draw 0x417760, image index type-1 at app +5056+4*type.
        int lastDrawRow = int(grid.lastRow);
        if (pressure_.dangerTicks() && pressure_.flash() && !grid.serializedTail[21] && !pressure_.lost()) {
            const int localY = int(352.0-double(grid.originY));
            lastDrawRow = std::clamp((localY+16)/33,-1,StompedGrid::rows-1);
        }
        for (int row = 0; row <= lastDrawRow; ++row) {
            for (int column = 0; column < boardWidth()/33+1; ++column) {
                const auto word = grid.cell(column,row);
                const auto type = word&255;
                if (type >= 1 && type <= 19) {
                    const auto offset = word&0x100u ? eggShake_.nextOffset() : std::pair<int,int>{0,0};
                    const int dx = offset.first, dy = offset.second;
                    if (const auto* d = gridDynamites_.at({column,row})) {
                        const auto xy = GridDynamites::world(*d,grid,boardWidth());
                        field.DrawImage(dynamiteSheet_.texture(),{int(d->frame)*48,0,48,48},xy.first+dx-24,xy.second+dy-24);
                        field.DrawImage(sparks_.texture(),{int(d->spark)*11,0,11,11},
                            int(double(xy.first)+double(d->vx)*29.0)+dx-5,int(double(xy.second)+double(d->vy)*29.0)+dy-5);
                    }
                    field.DrawImage(eggs_.texture(), {int(type - 1) * 35,0,35,39},
                        centerX + column * 33 + (row % 2 ? 16 : 0) + dx - 17, y + row * 33 + dy - 19);
                    drawBonus((grid.cell(column,row)>>9)&15,
                        centerX+column*33+(row%2 ? 16 : 0)+dx,y+row*33+dy);
                }
            }
        }
        // 0x417760: the foot stretches to the current field width; the ceiling
        // is tiled at the moving top of the grid when its serialized flag is set.
        if (grid.originY > 0) {
            const int edge = int(double(grid.originY)-16.0);
            const bool hasCeiling = grid.serializedTail[28] != 0;
            const int footBottom = edge-(hasCeiling ? 20 : 0);
            if (footBottom >= 0) {
                field.drawImageStretched(foot_.texture(),foot_.bounds(),250-boardWidth()/2,footBottom-480,boardWidth(),480);
            }
            if (hasCeiling) {
                for (int x = 250-boardWidth()/2; x < 250+boardWidth()/2; x += 49) { ceiling_.draw(field,x,edge-22); }
            }
        }
        // Game+116 is the warning line (352), not the grid's Y.
        for (int x = 250-boardWidth()/2; x < 250+boardWidth()/2; x += 26) { rope_.draw(field,x,385); }
        // 0x4044A0: aiming polygons and AimX precede falling eggs and the sling.
        if (!progress_.clearing() && !chargeSwap_.active() && !pressure_.lost()) {
            auto polygon = AimGuide::shortArrow(250+horizontalOffset(),angle_,mouseX_,mouseY_);
            std::optional<EggCellPosition> hint;
            const bool extended = aimGuide_.extended(mouseY_);
            if (extended) {
                auto preview = EggFlight::launch(250+horizontalOffset(),angle_,1);
                preview.placeLoaded(preview.x(),preview.y()+float(chargeSwap_.offset()));
                const auto trace = preview.traceAim(grid,boardWidth(),250+horizontalOffset(),aimGuide_.cutoff(mouseY_));
                aimGuide_.recordEnd(trace.endY,mouseY_);
                polygon = AimGuide::reflectedStrip(trace);
                hint = trace.landing;
            }
            const auto paint = [&](SdlUiGraphics& graphics) {
                std::vector<SDL_Point> points;
                for (const auto p : polygon) { points.push_back({p.x,p.y}); }
                graphics.fillPolygon(points,{Uint8(aimGuide_.red()),Uint8(aimGuide_.cyan()),Uint8(aimGuide_.cyan()),120});
                if (hint) {
                    const int x = 250-boardWidth()/2+hint->column*33+(hint->row%2 ? 16 : 0)+16;
                    const int y = int(double(grid.originY)+hint->row*33);
                    aimX_.draw(graphics,x-aimX_.bounds().w/2,y-aimX_.bounds().h/2);
                }
            };
            if (extended) {
                SdlUiGraphics clipped(renderer_,150+drawOffset_.x,drawOffset_.y);
                clipped.ClipRect(250-boardWidth()/2,0,boardWidth(),480);
                paint(clipped);
            } else { paint(field); }
        }
        const auto drawSprite = [&](SdlUiGraphics& graphics, unsigned type, unsigned bonus, float x, float y, float& spark) {
            if (type == 0) { bomb_.draw(graphics,int(x)-39,int(y)-50); }
            else { graphics.DrawImage(eggs_.texture(),{int(type-1)*35,0,35,39},int(x)-17,int(y)-19); }
            drawBonus(bonus,int(x),int(y));
            if (type == 0) {
                spark = float(double(spark)+0.2);
                if (spark >= 3.f) { spark = 0; }
                graphics.DrawImage(sparks_.texture(),{int(spark)*11,0,11,11},int(x-23.f)-5,int(y-30.f)-5);
            }
        };
        const auto drawEgg = [&](SdlUiGraphics& graphics, const EggFlight& egg, float& spark) {
            drawSprite(graphics,egg.type(),egg.bonus(),egg.x(),egg.y(),spark);
        };
        for (const auto& egg : falling_) {
            if (!egg.sceneOrder && egg.type() >= 1 && egg.type() <= 19) {
                field.DrawImage(eggs_.texture(), {int(egg.type()-1)*35,0,35,39},int(egg.x())-17,int(egg.y())-19);
                drawBonus(egg.bonus(),int(egg.x()),int(egg.y()));
            }
        }
        for (auto& flight : flights_) { if (!flight.foreground) { drawEgg(field,flight.egg,flight.spark); } }
        const int slingCenter = 250+horizontalOffset();
        const double gridBottom = double(grid.originY)+sling_.bounds().h/2;
        const int slingClip = gridBottom > 432.0 ? int(gridBottom) : 0;
        if (slingClip < 480) {
            SdlUiGraphics slingGraphics(renderer_,150+drawOffset_.x,drawOffset_.y);
            slingGraphics.ClipRect(0,slingClip,490,480-slingClip);
            sling_.draw(slingGraphics,slingCenter-sling_.bounds().w/2,432-sling_.bounds().h/2);
            if (loaded_) { drawEgg(slingGraphics,*loaded_,loadedSpark_); }
        }
        // 0x4044A0: the released front projectile is above the sling body/loaded egg.
        for (auto& flight : flights_) { if (flight.foreground) { drawEgg(field,flight.egg,flight.spark); } }
        if (slingClip < 480) {
            SdlUiGraphics slingGraphics(renderer_,150+drawOffset_.x,drawOffset_.y);
            slingGraphics.ClipRect(0,slingClip,490,480-slingClip);
            const auto drawBands = [&](const std::vector<SlingSegment>& segments) {
                for (const auto& segment : segments) {
                    for (const auto point : rasterBand(segment)) { rubberBand_.draw(slingGraphics,point.x,point.y-6); }
                }
            };
            const auto loaded = loaded_ ? std::optional<SlingshotMotion::EggPosition>{{loaded_->x(),loaded_->y()}} : std::nullopt;
            std::optional<SlingshotMotion::EggPosition> flying;
            for (const auto& flight : flights_) {
                if (bandFlight_ == flight.id) { flying = {{flight.egg.x(),flight.egg.y()}}; break; }
            }
            drawBands(launcher_.loadedBands(slingCenter,loaded));
            const auto hand = launcher_.hand(loaded);
            slingGraphics.DrawImage(handSheet_.texture(),{int(hand.frame)*81,0,81,118},hand.x-40,hand.y-59);
            drawBands(launcher_.releasedBands(slingCenter,flying));
            if (!launcher_.following()) { bandFlight_.reset(); }
        }
        // Stomped Draw 0x40FFC0, after the base grid drawing.
        leftWall_.draw(field, 250 - boardWidth() / 2 - 56, 0);
        rightWall_.draw(field, 250 + boardWidth() / 2 - 30, 0);
        // 0x40FFC0: background frame 1, cropped foreground frame 0, then Mama's portrait.
        const int meterX = 250+boardWidth()/2-7;
        field.DrawImage(mamaMeter_.texture(),{39,0,39,185},meterX,263);
        field.DrawImage(mamaMeter_.texture(),{0,0,39,138-std::clamp(pressure_.meter(),0,138)},meterX,263);
        mamaPortrait_.draw(field,250+boardWidth()/2+20-mamaPortrait_.bounds().w/2,210-mamaPortrait_.bounds().h/2);
        // 0x437EA0: carried/throwing eggs precede Steggy's body, with its own grid clipping.
        const int actorClip = grid.originY > 372.f ? int(grid.originY) : 0;
        if (actorClip < 480) {
            SdlUiGraphics actorGraphics(renderer_,150+drawOffset_.x,drawOffset_.y);
            actorGraphics.ClipRect(0,actorClip,490,480-actorClip);
            const auto drawCarried = [&](std::optional<CarriedEgg>& egg) {
                if (egg) { drawSprite(actorGraphics,egg->egg.type,egg->egg.bonus,egg->x,egg->y,egg->spark); }
            };
            drawCarried(feeder_.held()); drawCarried(feeder_.thrown());
            const auto& body = pressure_.dangerTicks() ? steggyTerror_ : steggy_;
            body.draw(actorGraphics,slingCenter-176,int(feeder_.bodyOffset()+372.0));
        }
        // 0x437F9F: restore the body clip before drawing the alert. Terror
        // remains during crushing, but the alert is suppressed by the loss flag.
        if (pressure_.dangerTicks() && feeder_.alertVisible() && !pressure_.lost()) {
            alert_.draw(field,slingCenter-99,int(float(feeder_.bodyOffset()+360.0)));
        }
        // Tank (0x438690), then the four foreground egg-pile frames (0x40FFC0).
        const int tankY = Tank::centerY(grid.originY);
        if (pressure_.dangerTicks()) {
            tankTerror_.draw(field,slingCenter+66,tankY-61);
            if (feeder_.alertVisible()) { tankSweat_.draw(field,slingCenter+91,tankY-77); }
        } else {
            const int pose = int(tank_.pose());
            field.DrawImage(tankSheet_.texture(),{pose*108,0,108,122},slingCenter+66,tankY-61);
            if (tank_.pose() == Tank::Pose::Idle) {
                field.DrawImage(tankEyes_.texture(),{int(tank_.eyes())*14,0,14,13},slingCenter+92,tankY-21);
            } else if (tank_.pose() == Tank::Pose::Speaking) {
                field.DrawImage(tankMouth_.texture(),{int(tank_.mouth())*17,0,17,19},slingCenter+83,tankY-12);
                field.DrawImage(textBalloons_.texture(),{120,0,120,71},slingCenter+120,tankY-75);
                field.DrawImage(textWords_.texture(),{int(tank_.wordFrame())*83,0,83,32},slingCenter+138,tankY-62);
            }
        }
        field.DrawImage(eggPiles_.texture(),{217,0,217,95},slingCenter-272,389);
        field.DrawImage(eggPiles_.texture(),{217,0,217,95},slingCenter-422,389);
        field.DrawImage(eggPiles_.texture(),{0,0,217,95},slingCenter+80,400);
        field.DrawImage(eggPiles_.texture(),{0,0,217,95},slingCenter+230,400);
        // 0x410146..0x4101E6: Thermoglow, after the foreground piles.
        if (const auto alpha = mamaWarning_.alpha(pressure_.remaining())) {
            thermoGlow_.drawRegion(field,thermoGlow_.bounds(),250+boardWidth()/2+7-45,410-46,
                {255,255,255,static_cast<Uint8>(alpha)});
        }
        overlap_.draw(screen,150,0); // 0x40FFC0 temporarily resets the image translation.
        for (const auto& effect : bonuses_.effects()) {
            if (effect.visible) {
                const auto point = bonuses_.orbitPosition(effect,250+boardWidth()/2);
                field.DrawImage(bonusViews_.texture(),{int(effect.type-1)*33,0,33,34},point.first,point.second);
            }
        }
        const auto clearedAlpha = progress_.clearing() ? progress_.fade() : arrival_.clearedAlpha();
        if (clearedAlpha) {
            const auto alpha = static_cast<Uint8>(clearedAlpha);
            const int x = 250-cleared_.bounds().w/2, y = 175-cleared_.bounds().h/2;
            cleared_.drawRegion(field,cleared_.bounds(),x+3,y+3,{0,0,0,alpha});
            cleared_.drawRegion(field,cleared_.bounds(),x,y,{255,255,255,alpha});
        }
        if (arrival_.titleAlpha() && !tutorial_) {
            auto caption = roundCaptionTemplate_;
            const auto placeholder = caption.find("%d");
            if (placeholder != std::string::npos) { caption.replace(placeholder,2,std::to_string(roundNumber())); }
            const auto title = [&](const std::string& value, int y) {
                const auto layout = popupFont_.layout(value);
                const int x = 250-layout.width/2+150;
                const auto alpha = static_cast<Uint8>(arrival_.titleAlpha());
                popupText_.draw(layout,x+3+drawOffset_.x,y+3+drawOffset_.y,{0,0,0,alpha});
                popupText_.draw(layout,x+drawOffset_.x,y+drawOffset_.y,{255,255,255,alpha});
            };
            title(caption,110); title(round().title,135);
        }
        // 0x406D60 follows 0x40FFC0 and paints the generic particle lists.
        drawSceneEffects(field);
        for (const auto& popup : popups_) {
            if (!popup.sceneOrder) { drawScorePopup(popup); }
        }
        if (paused()) {
            // 0x406D60: AnnounceFont, top 400, yellow, black shadow (+4,+4).
            // The EXE centers by literal "Paused" and localizes only its shadow.
            const auto label = popupFont_.layout("Paused");
            const int x = 150+250-label.width/2;
            popupText_.draw(popupFont_.layout(pausedCaption_),x+4+drawOffset_.x,404+drawOffset_.y,{0,0,0,255});
            popupText_.draw(label,x+drawOffset_.x,400+drawOffset_.y,{255,255,0,255});
        }
    }
    host_.draw(renderer_);
    if (!appSidebar_) { drawSidebar(); }
    if (!appSidebar_) { drawGameOver(); }
}

void StompedBoardPreview::drawGameOver() const
{
    // 0x40FA80 draws this AFTER the generic draw, including game+324 (Inchy).
    if (endScreen_ || pressure_.phase() != StompedPressure::Phase::GameOver || !pressure_.gameOverAlpha()) { return; }
    SdlUiGraphics field(renderer_,150+drawOffset_.x,drawOffset_.y); field.ClipRect(-drawOffset_.x,-drawOffset_.y,490,480);
    const auto alpha = static_cast<Uint8>(pressure_.gameOverAlpha());
    const int x = 250-gameOver_.bounds().w/2, y = 240-gameOver_.bounds().h/2;
    gameOver_.drawRegion(field,gameOver_.bounds(),x+3,y+3,{0,0,0,alpha});
    gameOver_.drawRegion(field,gameOver_.bounds(),x,y,{255,255,255,alpha});
}

void StompedBoardPreview::drawScorePopup(const ScorePopup& popup)
{
    const auto layout = popupFont_.layout(popup.text);
    popupText_.draw(layout,int(double(popup.x)+3.0)+150+drawOffset_.x,int(double(popup.y)+3.0)+drawOffset_.y,{0,0,0,255});
    const SDL_Color color = popup.yellow ? SDL_Color{255,255,0,255} : SDL_Color{150,150,255,255};
    popupText_.draw(layout,int(popup.x)+150+drawOffset_.x,int(popup.y)+drawOffset_.y,color);
}
void StompedBoardPreview::drawSceneEffects(SdlUiGraphics& field)
{
    using Particle = std::variant<const EggExplosion*, const EggWowStar*, const EggYolk*, const EggHatchling*,
        const EggWhiteDrop*, const EggShellFragment*, const FallingDynamite*, const TimedBonusCollection*, const FallingEgg*, const ScorePopup*>;
    std::vector<std::pair<std::uint64_t,Particle>> ordered;
    ordered.reserve(explosions_.size()+debris_.stars.size()+debris_.yolks.size()+debris_.hatchlings.size()+
        debris_.whites.size()+shells_.size()+fallingDynamites_.size()+bonuses_.collections().size());
    const auto append = [&](const auto& list) {
        for (const auto& particle : list) { ordered.emplace_back(particle.drawOrder,&particle); }
    };
    append(explosions_); append(debris_.stars); append(debris_.yolks); append(debris_.hatchlings);
    append(debris_.whites); append(shells_); append(fallingDynamites_); append(bonuses_.collections());
    for (const auto& egg : falling_) { if (egg.sceneOrder) { ordered.emplace_back(*egg.sceneOrder,&egg); } }
    for (const auto& popup : popups_) { if (popup.sceneOrder) { ordered.emplace_back(*popup.sceneOrder,&popup); } }
    std::sort(ordered.begin(),ordered.end(),[](const auto& a, const auto& b) { return a.first < b.first; });
    for (const auto& entry : ordered) {
        std::visit([&](const auto* p) {
            using T = std::remove_cv_t<std::remove_pointer_t<decltype(p)>>;
            if constexpr (std::is_same_v<T,EggExplosion>) {
                const int frame = int(p->frame());
                const SDL_Rect source{(frame%8)*88,(frame/8)*123,88,123};
                if (p->large) {
                    const int left = int(p->x-75.f), top = int(p->y-100.f);
                    field.drawImageStretched(booms_.texture(),source,left,top,
                        int(p->x+75.f)-left,int(p->y+100.f)-top);
                } else { field.DrawImage(booms_.texture(),source,int(p->x)-44,int(p->y)-61); }
            } else if constexpr (std::is_same_v<T,EggWowStar>) {
                const SDL_Rect source{int(p->frame)*12,0,12,11};
                field.DrawImage(wowStars_.texture(),source,int(double(p->x)-p->vx)-6,int(double(p->y)-p->vy)-5);
                field.DrawImage(wowStars_.texture(),source,int(p->x)-6,int(p->y)-5);
            } else if constexpr (std::is_same_v<T,EggYolk>) {
                field.DrawImage(yolkSheet_.texture(),{int(p->frame)*37,0,37,60},int(p->x)-18,int(p->y)-30);
            } else if constexpr (std::is_same_v<T,EggHatchling>) {
                field.DrawImage(babySheet_.texture(),{int(p->frame)*64,0,64,64},int(p->x)-32,int(p->y)-32);
            } else if constexpr (std::is_same_v<T,EggWhiteDrop>) { eggWhite_.draw(field,int(p->x)-5,int(p->y)-5); }
            else if constexpr (std::is_same_v<T,EggShellFragment>) {
                field.DrawImage(shellAtlases_[p->quadrant].texture(),{int(p->type-1)*35,0,35,39},int(p->x)-17,int(p->y)-19);
            } else if constexpr (std::is_same_v<T,FallingDynamite>) {
                field.DrawImage(dynamiteSheet_.texture(),{int(p->frame)*48,0,48,48},int(p->x)-24,int(p->y)-24);
            } else if constexpr (std::is_same_v<T,FallingEgg>) {
                if (p->type() >= 1 && p->type() <= 19) {
                    field.DrawImage(eggs_.texture(),{int(p->type()-1)*35,0,35,39},int(p->x())-17,int(p->y())-19);
                    if (p->bonus() >= 1 && p->bonus() <= 10) {
                        field.DrawImage(bonusEggs_.texture(),{int(p->bonus()-1)*26,0,26,29},int(p->x())-13,int(p->y())-14);
                    }
                }
            } else if constexpr (std::is_same_v<T,ScorePopup>) { drawScorePopup(*p); }
            else {
                field.DrawImage(bonusViews_.texture(),{int(p->type-1)*33,0,33,34},int(p->x)-16,int(p->y)-17);
            }
        },entry.second);
    }
}
