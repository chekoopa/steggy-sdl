#include "endless_runtime.h"
#include "audio_sink.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace {
void tail(StompedGrid& grid, unsigned offset, std::uint32_t value)
{
    for (unsigned i = 0; i < 4; ++i) { grid.serializedTail[offset+i] = std::uint8_t(value>>(i*8)); }
}
void validate(const StompedGrid& grid)
{
    if (!std::isfinite(grid.originY) || std::abs(grid.originY) > 10000 || !std::isfinite(grid.lastRow) ||
        grid.lastRow < -1 || grid.lastRow >= 100) { throw std::invalid_argument("Unsupported Endless runtime grid"); }
}
}
EndlessRuntime::EndlessRuntime(int difficulty, std::uint32_t seed, bool tutorial)
    : EndlessRuntime(difficulty,EggRandom(seed>>1,seed),tutorial) {}
EndlessRuntime::EndlessRuntime(int difficulty, EggRandom random, bool tutorial)
    : random_(std::move(random)), field_(makeEndlessField(difficulty,[this] { return random_.fallback(); },tutorial)),
      queue_(field_.pendingBonus), shots_(field_.center), scoring_(difficulty,tutorial), kroney_(field_.kroneySeconds)
{
    cachedBottom_ = int(int(double(field_.grid.lastRow)*33.0-16.0)+double(field_.grid.originY));
    tail(field_.grid,0,std::uint32_t(cachedBottom_));
    field_.hatchMarks.loaded(field_.grid);
    const auto loaded = nextCharge();
    const auto held = nextCharge();
    shots_.reset(loaded,held);
    tutorial_ = tutorial;
    if (tutorial) { gates_.inputBlocked580 = 1; }
}
void EndlessRuntime::resetForTutorialSection()
{
    const auto phase = widthPhase_;
    const auto generation = sectionResetCount_+1;
    auto measure = std::move(scoreMeasure_);
    auto* audio = audio_;const bool suspended = audioSuspended_;
    setAudio(nullptr);
    *this = EndlessRuntime(1,random_,true);
    widthPhase_ = phase; sectionResetCount_ = generation;
    scoreMeasure_ = std::move(measure);
    audioSuspended_ = suspended;setAudio(audio);
}
std::optional<QueuedEgg> EndlessRuntime::nextCharge()
{
    const auto egg = queue_.next(field_.grid,random_,cachedBottom_);
    field_.pendingBonus = queue_.pendingBonus();
    if (egg.type > 19 || egg.bonus > 10) { throw std::runtime_error("Unsupported Endless diagnostic charge"); }
    return egg;
}
EndlessShotGates EndlessRuntime::gates() const
{
    auto result = gates_;
    if (bombFlash_) { result.dialog340=true; }
    if (chargeSwap_.active()) { result.chargeFlash2724 = 1; }
    if (motion_.phase() != EndlessMotion::Phase::Playing) { result.lost304 = 1; }
    if (motion_.phase() == EndlessMotion::Phase::GameOver) { result.gameOver305 = 1; }
    return result;
}
void EndlessRuntime::aim(int pointerX, int pointerY)
{
    if (paused_ || gates_.countdown336 > 0 || gates_.inputBlocked580 == 1) { return; }
    aimScripted(pointerX,pointerY);
}
void EndlessRuntime::aimScripted(int pointerX, int pointerY)
{
    aimX_=pointerX;aimY_=pointerY;
    const int angle = EggFlight::aimAngle(field_.center,pointerX,pointerY);
    shots_.aim(angle); angle_ = angle;
}
void EndlessRuntime::clearScriptedGrid()
{
    field_.grid.cells.fill(0); field_.dynamites = GridDynamites{};
    tail(field_.grid,4,0); field_.grid.serializedTail[22] = 0;
    // Native 0x417190 retains lastRow and live hatch markers. The marker's
    // next Update sees its empty cell and destroys it normally.
}
void EndlessRuntime::placeScriptedEgg(EggCellPosition cell, unsigned type, unsigned bonus)
{
    placeGeneratedEgg(field_.grid,field_.dynamites,cell,type,bonus,[this] { return random_.fallback(); });
}
void EndlessRuntime::setScriptedBonus(EggCellPosition cell, unsigned bonus)
{
    if (cell.column < 0 || cell.column >= StompedGrid::columns || cell.row < 0 || cell.row >= StompedGrid::rows || bonus > 10) {
        throw std::invalid_argument("Unsupported Tutorial cell bonus");
    }
    auto& word = field_.grid.cells[std::size_t(cell.column*100+cell.row)];
    word = (word&~0x1e00u)|(bonus<<9);
}
void EndlessRuntime::setScriptedHatch(EggCellPosition cell, int remaining)
{
    field_.hatchMarks.mark(field_.grid,cell,remaining);
}
void EndlessRuntime::generateScriptedRow(int row)
{
    generateEggRow(field_.grid,field_.dynamites,row,field_.width,[this] { return random_.fallback(); });
}
void EndlessRuntime::beginScriptedCharge(unsigned type, std::optional<unsigned> bonus)
{
    if (type > 19 || (bonus && *bonus > 10)) { throw std::invalid_argument("Unsupported Tutorial charge"); }
    auto egg = nextCharge();
    if (!egg) { throw std::runtime_error("Missing Tutorial charge"); }
    egg->type = type; if (bonus) { egg->bonus = *bonus; }
    pendingSwap_ = egg; chargeSwap_.begin();
}
EndlessShotRequest EndlessRuntime::click()
{
    if (paused_) { return {}; }
    return shots_.click(gates(),[this](unsigned type) { queue_.fired(type); });
}
bool EndlessRuntime::beginThunderbolt()
{
    if(!shots_.loaded()) { return false; }
    sound("thunderbolt");
    // Replacement does not finalize an older controller's loaded type.
    bombFlash_.emplace(shots_.loaded()->type());
    shots_.transformLoaded(0,0);
    return true;
}
void EndlessRuntime::cancelThunderbolt()
{
    if(!bombFlash_) { return; }
    shots_.transformLoaded(0);bombFlash_.reset();
}
void EndlessRuntime::removeDynamite(EggCellPosition cell, bool destroyed)
{
    const auto dynamite = field_.dynamites.take(cell);
    if (!dynamite) { return; }
    const auto xy = GridDynamites::world(*dynamite,field_.grid,field_.width);
    if (destroyed) {
        constexpr float speeds[] = {0.15f,0.25f,0.3f,0.35f,0.5f};
        explosions_.emplace_back(xy.first,xy.second,false,speeds[random_.fallback()%5]);
        explosions_.back().drawOrder = nextSceneOrder_++; explosions_.back().update();
    } else {
        fallingDynamites_.emplace_back(xy.first,xy.second,dynamite->frame);
        fallingDynamites_.back().drawOrder = nextSceneOrder_++;
        if (!fallingDynamites_.back().update()) { fallingDynamites_.pop_back(); }
    }
}
void EndlessRuntime::destroyEgg(const RemovedEgg& egg, bool destroyed)
{
    const auto p = egg.position;
    const int x = 250-field_.width/2+p.column*33+(p.row%2 ? 16 : 0)+16;
    const int y = int(double(field_.grid.originY)+p.row*33)+16;
    if (egg.cell&0x100u) { ++babiesHatched_; }
    // Shared 0x415A20 path: baby/yolk, whites, four shells, then dynamite.
    // Collect at this point in the shared list, before baby/yolk and shells.
    debris_.destroy(x,y,egg.cell,bonusMask_,[this] { return random_.fallback(); },[this] { return nextSceneOrder_++; },[&] {
        const auto target = bonusTarget();
        bonuses_.collectTo(egg,field_.grid,field_.width,target.first,target.second,nextSceneOrder_++);
        sound("popbonus");
    });
    if (egg.cell&0x100u) { sound("mama1"); }
    const auto type = egg.cell&255;
    if (type >= 1 && type <= 20) {
        for (unsigned piece = 0; piece < 4; ++piece) {
            shells_.emplace_back(x,y,type,piece); shells_.back().drawOrder = nextSceneOrder_++;
            if (!shells_.back().update()) { shells_.pop_back(); }
        }
    }
    removeDynamite(p,destroyed);
}
void EndlessRuntime::resolveImpact(const EndlessImpact& impact)
{
    if (impact.state == EggFlight::State::Intercepted) {
        sound("breakegg");
        destroyAirborneEgg(impact.worldX,impact.worldY,impact.type);
        return;
    }
    const bool bomb = impact.type == 0 && impact.state == EggFlight::State::Detonated;
    if (bomb) {
        sound("explosion");reactTank(100);
        const auto explode = [&](EggCellPosition p, bool large) {
            const int x = 250-field_.width/2+p.column*33+(p.row%2 ? 16 : 0)+16;
            const int y = int(double(field_.grid.originY)+p.row*33)+16;
            explosions_.emplace_back(x,y,large); explosions_.back().drawOrder = nextSceneOrder_++;
            explosions_.back().update();
        };
        explode(impact.cell,true);
        for (const auto p : impact.resolution.bombTargets) {
            explode(p,false);sound("explosion");
            const auto egg=std::find_if(impact.resolution.matched.begin(),impact.resolution.matched.end(),[&](const auto& value) {
                return value.position.column==p.column && value.position.row==p.row;
            });
            if (egg!=impact.resolution.matched.end()) { destroyEgg(*egg,true); }
        }
    } else {
        if (impact.state==EggFlight::State::Attached && impact.resolution.matched.size()>=3) {
            sound("breakegg");sound("explosion");
            if (bonusMask_&14) { sound("scoremultiplier"); }
        }
        for (const auto& egg : impact.resolution.matched) { destroyEgg(egg,true); }
    }
    if (!bomb && !impact.resolution.matched.empty()) { reactTank(unsigned(impact.resolution.matched.size())); }
    for (const auto& egg : impact.resolution.detached) {
        falling_.emplace_back(egg,field_.grid,field_.width); falling_.back().sceneOrder = nextSceneOrder_++;
        removeDynamite(egg.position,false);
    }
    const int oldCombo = scoring_.comboIndex();
    if (bomb) { scoring_.resolveBomb(impact.resolution,bonusMask_); }
    else {
        scoring_.resolveShot(impact.resolution,impact.type,bonusMask_);
        // Common 0x404F40 announces the old index before increment/wrap.
        if (impact.type > 0 && impact.type < 18 && impact.resolution.matched.size() >= 3 && oldCombo >= 1 && oldCombo <= 7) {
            comboAnnouncements_.push_back(unsigned(oldCombo));
        }
    }
    addScorePopups(&impact.resolution);
    if (impact.recoilY) { recoilY_ = *impact.recoilY; }
}
void EndlessRuntime::addScorePopups(const EggResolution* resolution, std::optional<std::pair<int,int>> origin)
{
    const auto world = [&](EggCellPosition p) {
        return std::pair<int,int>{250-field_.width/2+p.column*33+(p.row%2 ? 16 : 0),
            int(double(field_.grid.originY)+p.row*33)};
    };
    for (const auto& award : scoring_.lastAwards()) {
        using Kind = ScoreAward::Kind;
        auto xy = origin.value_or(bonusTarget());
        if (award.kind == Kind::Baby) {
            xy = world(award.cell); xy.first += 16; xy.second += 6;
        } else if (award.kind == Kind::Match || award.kind == Kind::Bomb) {
            if (!resolution) { continue; }
            std::int64_t x = 0, y = 0, count = 0;
            const auto collect = [&](EggCellPosition p) {
                const auto point = world(p); x += point.first; y += point.second; ++count;
            };
            if (award.kind == Kind::Bomb) { for (const auto p : resolution->bombTargets) { collect(p); } }
            else { for (const auto& egg : resolution->matched) { collect(egg.position); } }
            if (!count) { continue; }
            xy = {int(x/count),int(y/count)};
        }
        const auto text = award.text();
        const auto size = scoreMeasure_ ? scoreMeasure_(text) : std::pair<int,int>{0,0};
        scorePopups_.emplace_back(xy.first,xy.second,text,size.first,size.second);
    }
}
void EndlessRuntime::destroyAirborneEgg(int x, int y, unsigned type)
{
    debris_.destroy(x,y,type,bonusMask_,[this] { return random_.fallback(); },[this] { return nextSceneOrder_++; });
    for (unsigned piece = 0; piece < 4; ++piece) {
        shells_.emplace_back(x,y,type,piece); shells_.back().drawOrder = nextSceneOrder_++;
        if (!shells_.back().update()) { shells_.pop_back(); }
    }
}
unsigned EndlessRuntime::updateEffects()
{
    // The carrier requests its next egg before expired hatchlings grant a
    // coalesced game+264=20 reward. It becomes eligible on a later request.
    const auto rewards = debris_.update();
    if (rewards) { queue_.reward(); field_.pendingBonus = queue_.pendingBonus(); rewardsIssued_ += rewards; }
    const auto update = [](auto& list) {
        list.erase(std::remove_if(list.begin(),list.end(),[](auto& item) { return !item.update(); }),list.end());
    };
    update(explosions_); update(shells_); update(fallingDynamites_); update(falling_);
    return rewards;
}
void EndlessRuntime::sampleGrid()
{
    auto& grid = field_.grid;
    validate(grid);
    cachedBottom_ = int(int(double(grid.lastRow)*33.0-16.0)+double(grid.originY));
    if (cachedBottom_ <= 352) { dangerTicks_ = 0; }
    else {
        if (dangerTicks_ == 0) { flash_ = true; flashTicks_ = 0; grid.serializedTail[21] = 1; }
        ++dangerTicks_;
    }
    if (++flashTicks_ > 25) { flashTicks_ = 0; flash_ = !flash_; }
    tail(grid,0,std::uint32_t(cachedBottom_)); tail(grid,12,dangerTicks_);
    grid.serializedTail[16] = std::uint8_t(flash_); tail(grid,17,flashTicks_);
    if (motion_.phase() != EndlessMotion::Phase::Playing) {
        for (int row = 0; double(row) <= grid.lastRow; ++row) {
            if (int(double(grid.originY))+row*33 < 352) { continue; }
            for (int col = 0; col < field_.width/33+1; ++col) {
                auto& cell = grid.cells[std::size_t(col*100+row)];
                const auto type = cell&255;
                if (type > 0 && type < 50) {
                    crushed_.push_back({{col,row},cell}); cell &= 0xfffffe00u;
                }
            }
        }
        // 0x416F16 masks the baby/bonus bits before crushing effects.
        for (const auto& egg : crushed_) { destroyEgg({egg.position,egg.cell&255},false); }
        if (!crushed_.empty()) { sound("breakegg"); }
        return;
    }
    // 0x4174C0 counts ordinary cells in the last eleven rows, trims the
    // recorded bottom if that set is empty, then repeats the count once.
    unsigned ordinary = 0;
    for (int pass = 0; pass < 2; ++pass) {
        const int first = std::max(0,int(double(grid.lastRow)-10.0));
        for (int row = first; double(row) <= grid.lastRow; ++row) {
            for (int col = 0; col < field_.width/33+1; ++col) {
                const auto type = grid.cell(col,row)&255;
                if (type > 0 && type < 18) { ++ordinary; }
            }
        }
        if (ordinary || pass == 1) { break; }
        int bottom = 0;
        for (int row = 0; double(row) <= grid.lastRow; ++row) {
            for (int col = 0; col < 15; ++col) { if (grid.cell(col,row)&255) { bottom = row; break; } }
        }
        grid.lastRow = float(bottom);
    }
    tail(grid,4,ordinary);
    if (dangerTicks_ > 325 && !(bonusMask_&16)) {
        motion_.lose(); grid.serializedTail[29] = 1;
    }
}
void EndlessRuntime::update()
{
    if (paused_ || gates_.countdown336 > 0 || gates_.dialog340) { return; }
    if(bombFlash_) {
        // Endless's outer Update returns through this branch even on expiry.
        // Common actors, flights, clocks and the mode all resume next update.
        const auto event=bombFlash_->update();
        if(event.loadedType) { shots_.transformLoaded(*event.loadedType); }
        if(!event.active) { bombFlash_.reset(); }
        return;
    }
    validate(field_.grid);
    ++ticks_; impacts_.clear(); crushed_.clear(); whirleyAwards_.clear(); comboAnnouncements_.clear();
    // The existing game+324 controller is updated before the mode stage.
    // Endless creates it only after reaching GameOver, with initial tick zero.
    if (!tutorial_ && motion_.phase() == EndlessMotion::Phase::GameOver) {
        ++gameOverTicks_;
        if(gameOverTicks_==125) { sound("inchypop"); }
        if(gameOverTicks_==175) { sound("xgameover"); }
    }
    const auto next = [this] { return random_.fallback(); };
    pointAwards_ = bonuses_.updateActive(65); bonusMask_ = bonuses_.mask();
    for (const auto& award : pointAwards_) {
        sound("scoremultiplier");
        scoring_.awardPointBonus(award.type,award.multiplierMask);
        addScorePopups();
        const auto target = bonusTarget();
        // Born before the common effect stage: that stage supplies their
        // first update. Projectile-created stars instead update immediately.
        debris_.pointBonus(target.first,target.second,next,[this] { return nextSceneOrder_++; },false);
    }
    if (chargeSwap_.update() && pendingSwap_) { shots_.load(*pendingSwap_); pendingSwap_.reset(); }
    shots_.setChargeOffset(chargeSwap_.offset());
    shots_.beginTick();
    shots_.updateFeeder([this] { return nextCharge(); },motion_.phase() == EndlessMotion::Phase::GameOver,
        motion_.phase() != EndlessMotion::Phase::Playing,shots_.started());
    if (shots_.feeder().alertSound()) { sound("alert"); }
    tank_.update(next);
    const auto rewards=updateEffects();
    field_.hatchMarks.updateWithPeriod(field_.grid,field_.width,field_.hatchPeriodTicks,next);
    field_.dynamites.update();
    sampleGrid();
    motion_.updateEntrance(field_.grid);
    if (shots_.started() && motion_.phase() != EndlessMotion::Phase::GameOver) { ++gameTime_; }
    impacts_ = shots_.updateFlights(field_.grid,field_.width,[&](StompedGrid& grid, const EggFlight& egg) {
        sound("egglands");
        placeGeneratedEgg(grid,field_.dynamites,egg.landing(),egg.type(),egg.bonus(),next);
    },[this](const EndlessImpact& impact) { resolveImpact(impact); },[this](int x, int y, bool preview) {
        for (auto& bird : whirleys_) { const int kind = int(bird.probe(x,y,!preview)); if (kind) { return kind; } }
        return 0;
    });
    for (unsigned pending=rewards;pending;--pending) { sound("reward"); }
    // Common game+232 follows projectile callbacks. Whirley runs later in
    // Endless Update, so its newborn popup waits until the next common tick.
    scorePopups_.erase(std::remove_if(scorePopups_.begin(),scorePopups_.end(),
        [](auto& popup) { return !popup.update(); }),scorePopups_.end());
    // Qualification at the common result boundary precedes this update's
    // mode-specific Whirley awards. Keep that value for the app's check.
    if (!tutorial_ && gameOverTicks_ == 350 && !resultScore_) { resultScore_ = score(); }
    whirleySpeedRank_ = std::max(1,whirleySpeedRank_);
    field_.descent.update(field_.grid.originY,cachedBottom_);
    syncAudioLoops(); // Native Grind check precedes the mode's geometry/birds.
    // Native 0x40D7B0 alternates this geometry stage even before the first shot.
    // Widen and Narrow are independent tests, in that order, with /2 truncation
    // coming from the current width rather than a separate moved center.
    if (!widthPhase_) {
        if (bonusMask_&32) { field_.width = std::min(437,field_.width+1); }
        if (bonusMask_&64) { field_.width = std::max(202,field_.width-1); }
    }
    widthPhase_ = !widthPhase_;
    motion_.applyRaise(field_,cachedBottom_,bonusMask_);
    for (auto& bird : whirleys_) {
        const auto events = bird.update(field_.center,field_.width/2);
        if (events.shot) {
            destroyAirborneEgg(events.shotEggCenter.x,events.shotEggCenter.y,bird.eggType());
            sound("whirleyhit");
            whirleyAwards_.push_back({events.shotEggCenter.x,events.shotEggCenter.y-50,25,true});
            scoring_.awardWhirley(bonusMask_);
            addScorePopups(nullptr,std::make_pair(events.shotEggCenter.x,events.shotEggCenter.y-50));
            ++whirleysShot_; field_.descent.whirleyShot();
        }
        if (events.escaped) {
            field_.grid.setEggTypeLimit(std::max(field_.grid.eggTypeLimit(),bird.eggType()));
            field_.descent.whirleyEscaped(); whirleySpeedRank_ = 0;
            const auto palette = field_.grid.eggTypeLimit();
            const double factor = palette == 3 ? 10 : palette == 4 ? 5 : palette == 5 ? 2.5 : palette == 6 ? 1 : palette == 7 ? 0.5 : 0.25;
            field_.hatchPeriodTicks = unsigned(200.0*factor);
        }
        if (events.removedShot) { ++whirleySpeedRank_; }
    }
    whirleys_.erase(std::remove_if(whirleys_.begin(),whirleys_.end(),[](const auto& bird) { return !bird.alive(); }),whirleys_.end());
    kroneyEvents_ = kroney_.update(shots_.started(),motion_.phase() == EndlessMotion::Phase::Playing ? 0 : 1);
    if (kroneyEvents_.threeSecondWarning) { sound("whirleysiren"); }
    if (kroneyEvents_.alarm==Kroney::Alarm::First) { sound("xwhirleyscoming1"); }
    else if (kroneyEvents_.alarm==Kroney::Alarm::Second) { sound("xwhirleyscoming2"); }
    else if (kroneyEvents_.alarm==Kroney::Alarm::Alternate) { sound("xtimesrunningout"); }
    syncAudioLoops(); // Kroney's clock loop follows its warning/alarm callbacks.
    if (kroneyEvents_.elapsed) {
        ++kroneyElapsedEvents_;
        whirleys_.push_back(Whirley::spawn(field_.center,field_.width/2,whirleySpeedRank_,field_.grid.eggTypeLimit()+1,next));
    }
    if (shots_.started() && motion_.phase()==EndlessMotion::Phase::Playing && field_.grid.serializedTail[21]) {
        field_.grid.serializedTail[21]=0;sound("aooga");
    }
    const auto move = motion_.finishTick(field_,shots_.started(),dangerTicks_,next);
    if (move.beganGameOver) { recoilY_ = 60; }
    // Collection icons live in game+208, after projectile-created effects.
    // A just-created icon consumes its first of 20 updates on this same tick.
    bonuses_.updateScene();
    syncAudioLoops();
}
void EndlessRuntime::sound(const char* name) const
{
    if (audio_ && !audioSuspended_) { audio_->sound(name); }
}
void EndlessRuntime::reactTank(unsigned count)
{
    tank_.react(count,dangerTicks_!=0,[this] { return random_.fallback(); });
    if (tank_.pose()==Tank::Pose::Speaking) {
        constexpr const char* names[]={"","fireinthehole","charge","kaboom","blastit"};
        sound(names[tank_.wordFrame()]);
    }
}
void EndlessRuntime::setAudio(AudioSink* audio)
{
    if (audio_!=audio) {
        if (audio_) { audio_->loop(SoundLoop::Grind,false);audio_->loop(SoundLoop::TickTock,false); }
        audio_=audio;publishedGrind_.reset();publishedTickTock_.reset();
    }
    syncAudioLoops();
}
void EndlessRuntime::syncAudioLoops()
{
    if (!audio_) { return; }
    const bool running=!audioSuspended_ && (audioResults_ || (!paused_ && gates_.countdown336<=0 && !gates_.dialog340));
    const auto publish=[&](SoundLoop kind,bool active,std::optional<bool>& previous) {
        if (!previous || *previous!=active) { audio_->loop(kind,active);previous=active; }
    };
    publish(SoundLoop::Grind,running && (bonusMask_&0x70u),publishedGrind_);
    publish(SoundLoop::TickTock,running && kroney_.soundLoopDesired(),publishedTickTock_);
}
int EndlessRuntime::takeDrawRecoil()
{
    if (motion_.phase() != EndlessMotion::Phase::GameOver) { return 0; }
    const int value = recoilY_; recoilY_ /= 2; return value;
}
std::pair<int,int> EndlessRuntime::takeDrawOffset()
{
    // 0x40D2A6 checks Raise/Widen/Narrow before any loss/result gate.
    if (bonusMask_&0x70u) {
        const int x=int(random_.fallback()%9)-4;
        const int y=int(random_.fallback()%9)-4;
        return {x,y};
    }
    const int x=recoilX_,y=recoilY_;recoilX_/=2;recoilY_/=2;return {x,y};
}
std::pair<unsigned,std::uint32_t> EndlessRuntime::randomPreview() const
{
    auto copy = random_; return {copy.range(20),copy.fallback()};
}
