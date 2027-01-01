#include "fossil_runtime.h"
#include "audio_sink.h"
#include "grid_entrance.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace {
void tail(StompedGrid& g,unsigned o,std::uint32_t v) { for(unsigned i=0;i<4;++i) g.serializedTail[o+i]=std::uint8_t(v>>(i*8)); }
void validate(const StompedGrid& g) { if(!std::isfinite(g.originY)||std::abs(g.originY)>10000||!std::isfinite(g.lastRow)||g.lastRow<0||g.lastRow>=100) throw std::invalid_argument("Unsupported Fossil grid"); }
}

FossilRuntime::FossilRuntime(const FossilRoundConfig& config,const FossilFragmentMask& mask,std::uint32_t seed,bool tutorial)
    : FossilRuntime(config,mask,EggRandom(seed>>1,seed),tutorial) {}
FossilRuntime::FossilRuntime(const FossilRoundConfig& config,const FossilFragmentMask& mask,EggRandom random,bool tutorial)
    : random_(std::move(random)),field_(makeFossilRound(config,mask,[this] { return random_.fallback(); })),
      motion_(config),queue_(config.pendingBonus),scoring_(2,tutorial),kroney_(config.kroneySeconds),tutorial_(tutorial),targetWidth_(config.width)
{
    titleFossil_=config.fossil;titlePart_=config.part;
    cachedBottom_=int(int(double(field_.grid.lastRow)*33.0-16.0)+double(field_.grid.originY));
    tail(field_.grid,0,std::uint32_t(cachedBottom_)); hatchMarks_.loaded(field_.grid);
    kroney_.setAlternateAlarm43(true);
    if(tutorial_) { field_.hatchPeriodTicks=5000000; gates_.inputBlocked580=1; }
    const auto loaded=queue_.initialCharge(field_.grid,random_,cachedBottom_);
    shots_.reset(loaded,{});
    shots_.feederForDraw().selectOnNextUpdate();
}
std::optional<QueuedEgg> FossilRuntime::nextCharge()
{
    return queue_.next(field_.grid,random_,cachedBottom_);
}
EndlessShotGates FossilRuntime::gates() const
{
    auto result=gates_;
    if(bombFlash_) { result.dialog340=true; }
    if(chargeSwap_.active()) { result.chargeFlash2724=1; }
    if(lost()) { result.lost304=1; }
    if(phase_==Phase::GameOver || campaignComplete_) { result.gameOver305=1; }
    if(collected_) { result.aimOnly128=1; }
    return result;
}
void FossilRuntime::aim(int x,int y)
{
    if(paused_||museumActive_||museumRequested_||campaignComplete_||gates_.countdown336!=0||gates_.inputBlocked580!=0) { return; }
    aimScripted(x,y);
}
void FossilRuntime::aimScripted(int x,int y)
{
    aimX_=x;aimY_=y;
    angle_=EggFlight::aimAngle(250,x,y); shots_.aim(angle_);
}
EndlessShotRequest FossilRuntime::click()
{
    if(paused_||museumActive_||museumRequested_) { return {}; }
    const auto request=shots_.click(gates(),[this](unsigned type) { queue_.fired(type); });
    if(request.accepted) { fragmentStarted_=true; }
    return request;
}
void FossilRuntime::beginScriptedCharge(unsigned type,std::optional<unsigned> bonus)
{
    if(type>19||(bonus&&*bonus>10)) { throw std::invalid_argument("Unsupported Fossil charge"); }
    auto egg=nextCharge();
    if(!egg) { throw std::runtime_error("Missing Fossil charge"); }
    egg->type=type;if(bonus) { egg->bonus=*bonus; }
    pendingSwap_=egg;chargeSwap_.begin();
}
bool FossilRuntime::beginThunderbolt()
{
    if(!shots_.loaded()) { return false; }
    sound("thunderbolt");bombFlash_.emplace(shots_.loaded()->type());shots_.transformLoaded(0,0);
    return true;
}
void FossilRuntime::cancelThunderbolt()
{
    if(!bombFlash_) { return; }
    shots_.transformLoaded(0);bombFlash_.reset();
}
void FossilRuntime::advanceFragment(const FossilRoundConfig& config,const FossilFragmentMask& mask)
{
    if(pendingRound_ || campaignComplete_ || config.mode!=field_.config.mode ||
        config.fossil<1 || config.fossil>15 || config.part<1 || config.part>3 || config.width<57 || config.width>490 ||
        mask.width<1 || mask.height<1 || mask.width>1024 || mask.height>1024 ||
        mask.alpha.size()!=std::size_t(mask.width)*std::size_t(mask.height)) {
        throw std::invalid_argument("Unsupported Fossil fragment transition");
    }
    pendingRound_=PendingRound{config,mask};
    titleFossil_=config.fossil;titlePart_=config.part;
    ++fragmentOrdinal_;
    if(field_.config.part==3) { ++fossilsAssembled_; }
    targetWidth_=config.width;
    field_.grid.cells.fill(0);field_.grid.attachments.clear();field_.dynamites=GridDynamites{};
    tail(field_.grid,4,0);field_.grid.serializedTail[22]=0;
    fragmentStarted_=false;titleAlpha_=0;titleDelay_=500;
    museumRequested_=false;museumRequestPending_=false;
}
void FossilRuntime::updateTransition()
{
    collectionAlpha_=collectionAlpha_>5 ? collectionAlpha_-5 : 0;
    const auto& config=pendingRound_->config;
    if(field_.config.width!=config.width) {
        field_.config.width+=field_.config.width<config.width ? 1 : -1;
        grindLoopDesired_=true;
        return;
    }
    if(collectionAlpha_) { return; }
    grindLoopDesired_=false;
    auto next=makeFossilRound(config,pendingRound_->mask,[this] { return random_.fallback(); },field_.grid.lastRow);
    const auto palette=next.grid.eggTypeLimit();
    next.grid.serializedTail=field_.grid.serializedTail;
    next.grid.setEggTypeLimit(palette);next.grid.serializedTail[28]=0;next.grid.serializedTail[22]=0;
    tail(next.grid,4,0);
    field_=std::move(next);
    tail(field_.grid,24,field_.hatchPeriodTicks);
    motion_.configureFragment(config);kroney_.setDuration(config.kroneySeconds);
    queue_.setPendingBonus(config.pendingBonus);
    collected_=false;collectionAlpha_=0;collectionBonusAwarded_=false;
    ready_=false;promptAlpha_=0;pulseAlpha_=128;pulseStep_=2;
    shots_.resetStartFlag();
    pendingRound_.reset();++roundGeneration_;
}
void FossilRuntime::clearScriptedGrid()
{
    field_.grid.cells.fill(0); field_.dynamites=GridDynamites{};
    tail(field_.grid,4,0); field_.grid.serializedTail[22]=0;
}
void FossilRuntime::placeScriptedEgg(EggCellPosition p,unsigned type,unsigned bonus)
{
    placeGeneratedEgg(field_.grid,field_.dynamites,p,type,bonus,[this] { return random_.fallback(); });
}
void FossilRuntime::setScriptedHatch(EggCellPosition p,int remaining)
{
    hatchMarks_.mark(field_.grid,p,remaining);
}
std::pair<int,int> FossilRuntime::bonusTarget() const
{
    return {250+field_.config.width/2-12,int(kroney_.bodyY()-4.f)};
}
std::pair<unsigned,std::uint32_t> FossilRuntime::randomPreview() const
{
    auto copy=random_; return {copy.range(20),copy.fallback()};
}
int FossilRuntime::takeDrawRecoil()
{
    if(phase_!=Phase::GameOver) { return 0; }
    const auto value=recoilY_; recoilY_/=2; return value;
}
std::pair<int,int> FossilRuntime::takeDrawOffset()
{
    if(museumActive_) { return {0,0}; }
    if((bonusMask_&0x70u)||grindLoopDesired_) {
        const int x=int(random_.nextVisual()%3)-1;
        const int y=int(random_.nextVisual()%3)-1;
        return {x,y}; // Shaking preserves the pending recoil.
    }
    const int x=recoilX_,y=recoilY_;recoilX_/=2;recoilY_/=2;
    return {x,y}; // Native includes ordinary bomb recoil, too.
}
bool FossilRuntime::takeMuseumRequest()
{
    const bool value=museumRequestPending_; museumRequestPending_=false; return value;
}

void FossilRuntime::removeDynamite(EggCellPosition cell, bool destroyed)
{
    const auto dynamite = field_.dynamites.take(cell);
    if (!dynamite) { return; }
    const auto xy = GridDynamites::world(*dynamite,field_.grid,field_.config.width);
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
void FossilRuntime::destroyEgg(const RemovedEgg& egg, bool destroyed)
{
    const auto p = egg.position;
    const int x = 250-field_.config.width/2+p.column*33+(p.row%2 ? 16 : 0)+16;
    const int y = int(double(field_.grid.originY)+p.row*33)+16;
    if (egg.cell&0x100u) { ++babiesHatched_; }
    // Shared 0x415A20 path: baby/yolk, whites, four shells, then dynamite.
    // Collect at this point in the shared list, before baby/yolk and shells.
    debris_.destroy(x,y,egg.cell,bonusMask_,[this] { return random_.fallback(); },[this] { return nextSceneOrder_++; },[&] {
        const auto target = bonusTarget();
        bonuses_.collectTo(egg,field_.grid,field_.config.width,target.first,target.second,nextSceneOrder_++);
        sound("popbonus");
    });
    if(egg.cell&0x100u) { sound("mama1"); }
    const auto type = egg.cell&255;
    if (type >= 1 && type <= 20) {
        for (unsigned piece = 0; piece < 4; ++piece) {
            shells_.emplace_back(x,y,type,piece); shells_.back().drawOrder = nextSceneOrder_++;
            if (!shells_.back().update()) { shells_.pop_back(); }
        }
    }
    removeDynamite(p,destroyed);
}
void FossilRuntime::resolveImpact(const EndlessImpact& impact)
{
    const bool bomb = impact.type == 0 && impact.state == EggFlight::State::Detonated;
    if (bomb) {
        sound("explosion");reactTank(100);
        const auto explode = [&](EggCellPosition p, bool large) {
            const int x = 250-field_.config.width/2+p.column*33+(p.row%2 ? 16 : 0)+16;
            const int y = int(double(field_.grid.originY)+p.row*33)+16;
            explosions_.emplace_back(x,y,large); explosions_.back().drawOrder = nextSceneOrder_++;
            explosions_.back().update();
        };
        explode(impact.cell,true);
        for (const auto p : impact.resolution.bombTargets) {
            explode(p,false);sound("explosion");
            const auto egg=std::find_if(impact.resolution.matched.begin(),impact.resolution.matched.end(),[&](const auto& value) {
                return value.position.column==p.column&&value.position.row==p.row;
            });
            if(egg!=impact.resolution.matched.end()) { destroyEgg(*egg,true); }
        }
    }else {
        if(impact.state==EggFlight::State::Attached&&impact.resolution.matched.size()>=3) {
            sound("breakegg");sound("explosion");if(bonusMask_&14) { sound("scoremultiplier"); }
        }
        for(const auto& egg:impact.resolution.matched) { destroyEgg(egg,true); }
    }
    if (!bomb && !impact.resolution.matched.empty()) { reactTank(unsigned(impact.resolution.matched.size())); }
    for (const auto& egg : impact.resolution.detached) {
        falling_.emplace_back(egg,field_.grid,field_.config.width); falling_.back().sceneOrder = nextSceneOrder_++;
        removeDynamite(egg.position,false);
    }
    const int oldCombo=scoring_.comboIndex();
    if(bomb) { scoring_.resolveBomb(impact.resolution,bonusMask_); }
    else {
        scoring_.resolveShot(impact.resolution,impact.type,bonusMask_);
        if(impact.type>0 && impact.type<18 && impact.resolution.matched.size()>=3 && oldCombo>=1 && oldCombo<=7) {
            comboAnnouncements_.push_back(unsigned(oldCombo));
        }
    }
    addScorePopups(&impact.resolution);
    if (impact.recoilY) { recoilY_ = *impact.recoilY; }
    if (bomb) { motion_.setImpulse(3.f); } //0x407FA0.
}
void FossilRuntime::addScorePopups(const EggResolution* resolution,std::optional<std::pair<int,int>> origin)
{
    const auto world=[&](EggCellPosition p) {
        return std::pair<int,int>{250-field_.config.width/2+p.column*33+(p.row%2?16:0),
            int(double(field_.grid.originY)+p.row*33)};
    };
    for(const auto& award:scoring_.lastAwards()) {
        using Kind=ScoreAward::Kind;
        auto xy=origin.value_or(bonusTarget());
        if(award.kind==Kind::Baby) { xy=world(award.cell);xy.first+=16;xy.second+=6; }
        else if(award.kind==Kind::Match || award.kind==Kind::Bomb) {
            if(!resolution) { continue; }
            std::int64_t x=0,y=0,count=0;
            const auto collect=[&](EggCellPosition p) { const auto point=world(p);x+=point.first;y+=point.second;++count; };
            if(award.kind==Kind::Bomb) { for(const auto p:resolution->bombTargets) { collect(p); } }
            else { for(const auto& egg:resolution->matched) { collect(egg.position); } }
            if(!count) { continue; }
            xy={int(x/count),int(y/count)};
        }
        const auto text=award.text();
        const auto size=scoreMeasure_?scoreMeasure_(text):std::pair<int,int>{0,0};
        scorePopups_.emplace_back(xy.first,xy.second,text,size.first,size.second);
        if(collected_) { scorePopups_.back().speed=0;scorePopups_.back().remaining=200; }
    }
}
void FossilRuntime::awardCompletionBonus()
{
    if(completionBonusScore_) { return; }
    completionBonusScore_=10000;scoring_.awardCompletionBonus();
}

void FossilRuntime::sampleGrid()
{
    auto& grid = field_.grid;
    validate(grid);
    cachedBottom_ = int(int(double(grid.lastRow)*33.0-16.0)+double(grid.originY));
    if (cachedBottom_ <= 352) { dangerTicks_ = 0; }
    else {
        if (dangerTicks_ == 0) { flash_ = true; flashTicks_ = 0;grid.serializedTail[22]=1; }
        ++dangerTicks_;
    }
    if (++flashTicks_ > 25) { flashTicks_ = 0; flash_ = !flash_; }
    tail(grid,0,std::uint32_t(cachedBottom_)); tail(grid,12,dangerTicks_);
    grid.serializedTail[16] = std::uint8_t(flash_); tail(grid,17,flashTicks_);
    if (lost()) {
        for (int row = 0; double(row) <= grid.lastRow; ++row) {
            if (int(double(grid.originY))+row*33 < 352) { continue; }
            for (int col = 0; col < field_.config.width/33+1; ++col) {
                auto& cell = grid.cells[std::size_t(col*100+row)];
                const auto type = cell&255;
                if (type > 0 && type < 50) {
                    crushed_.push_back({{col,row},cell}); cell &= 0xfffffe00u;
                }
            }
        }
        // 0x416F16 masks the baby/bonus bits before crushing effects.
        for (const auto& egg : crushed_) { destroyEgg({egg.position,egg.cell&255},false); }
        if(!crushed_.empty()) { sound("breakegg"); }
        return;
    }
    // 0x4174C0 counts ordinary cells in the last eleven rows, trims the
    // recorded bottom if that set is empty, then repeats the count once.
    unsigned ordinary = 0;
    for (int pass = 0; pass < 2; ++pass) {
        const int first = std::max(0,int(double(grid.lastRow)-10.0));
        for (int row = first; double(row) <= grid.lastRow; ++row) {
            for (int col = 0; col < field_.config.width/33+1; ++col) {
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
        phase_=Phase::Crushing; grid.serializedTail[29] = 1;
    }
}

void FossilRuntime::collectedFragment()
{
    // 0x407FD0 is called by the off-screen FallingEgg callback, not detach.
    if(lost()||collected_) { return; }
    collected_=true; collectionAlpha_=0; collectionTicks_=0;
    scoring_.beginCollection();
    kroney_.setDuration(1000.f);
}
unsigned FossilRuntime::updateEffects()
{
    const auto rewards=debris_.update();
    if(rewards) { queue_.reward(); rewardsIssued_+=rewards; }
    const auto update=[](auto& list) {
        list.erase(std::remove_if(list.begin(),list.end(),[](auto& item) { return !item.update(); }),list.end());
    };
    update(explosions_); update(shells_); update(fallingDynamites_);
    return rewards;
}
void FossilRuntime::updateCollection()
{
    // 0x40A410 tests the OLD alpha before changing it. The first hold tick
    // occurs one update after alpha reaches 255.
    if(collectionAlpha_==0) {
        sound("chime");
        collectionTicks_=0;
        if(field_.config.part==3) { bonuses_.clearEffects();bonusMask_=0; }
    }
    if(collectionAlpha_>250) { ++collectionTicks_; }
    if(collectionTicks_==200) {
        collectionBonusAwarded_=true;rawFossilPoints_+=field_.config.part==3?200:100;
        scoring_.awardFragment(field_.config.part,bonusMask_);addScorePopups(nullptr,std::make_pair(250,270));
    }
    if(collectionTicks_==50||collectionTicks_==90||collectionTicks_==130||collectionTicks_==200) { sound("inchypop"); }
    collectionAlpha_=std::min(255u,collectionAlpha_+5);
    if(cachedBottom_>-66) { field_.grid.originY-=2.f; }
    if(collectionTicks_==400) {
        museumRequested_=true; museumRequestPending_=true;
    }
}
std::optional<std::pair<int,int>> FossilRuntime::fragmentDrawAnchor() const
{
    std::optional<std::pair<int,int>> result;
    // Grid draw visits row-major; special type51 never issues 0x407FB0.
    int last=int(field_.grid.lastRow);
    if(dangerTicks_&&flash_&&!field_.grid.serializedTail[21]) {
        last=std::min(last,std::clamp((int(352.0-double(field_.grid.originY))+16)/33,-1,99));
    }
    for(int row=0; row<=last; ++row) {
        for(int col=0; col<field_.config.width/33+1; ++col) {
            if((field_.grid.cell(col,row)&255)==50) {
                result={{250-field_.config.width/2+col*33+(row%2?16:0)+16,int(field_.grid.originY)+row*33}};
            }
        }
    }
    for(const auto& egg:falling_) {
        if(egg.type()==50) { result={{int(egg.x()),int(egg.y())}}; }
    }
    return result;
}

void FossilRuntime::update()
{
    updateGame(false);
}
void FossilRuntime::updateEnding()
{
    if(campaignComplete_) { updateGame(true); }
}
void FossilRuntime::updateGame(bool ending)
{
    if(paused_||gates_.countdown336>0||museumActive_||(!ending&&(museumRequested_||campaignComplete_))) { return; }
    validate(field_.grid);
    grindLoopDesired_=(bonusMask_&0x70u)||field_.config.width!=targetWidth_;
    syncAudioLoops();
    // 0x40B420 uses the previous common-update mask and cached bottom here.
    if((bonusMask_&16)&&cachedBottom_>-43) {
        field_.grid.originY=float(double(field_.grid.originY)-(field_.grid.originY<0.f?0.05:0.1));
    }
    if(gates_.dialog340) { return; }
    if(bombFlash_) {
        const auto event=bombFlash_->update();
        if(event.loadedType) { shots_.transformLoaded(*event.loadedType); }
        if(!event.active) { bombFlash_.reset(); }
        return;
    }
    ++ticks_; impacts_.clear(); crushed_.clear();comboAnnouncements_.clear();
    if(beforeCommonUpdate_) { beforeCommonUpdate_(); }
    const auto next=[this] { return random_.fallback(); };
    pointAwards_=bonuses_.updateActive(65); bonusMask_=bonuses_.mask();
    for(const auto& award:pointAwards_) {
        sound("scoremultiplier");
        scoring_.awardPointBonus(award.type,award.multiplierMask);addScorePopups();
        const auto target=bonusTarget();
        debris_.pointBonus(target.first,target.second,next,[this] { return nextSceneOrder_++; },false);
    }
    if(chargeSwap_.update()&&pendingSwap_) { shots_.load(*pendingSwap_);pendingSwap_.reset(); }
    shots_.setChargeOffset(chargeSwap_.offset());shots_.beginTick();
    shots_.updateFeeder([this] { return nextCharge(); },phase_==Phase::GameOver||campaignComplete_,lost(),shots_.started());
    if(shots_.feeder().alertSound()) { sound("alert"); }
    tank_.update(next);
    // Shared debris helpers include the birth update. Advance pre-existing
    // particles before projectile callbacks; FallingEgg has no birth update.
    const auto rewards=updateEffects();
    hatchMarks_.updateWithPeriod(field_.grid,field_.config.width,field_.hatchPeriodTicks,next);
    field_.dynamites.update(); sampleGrid();
    impacts_=shots_.updateFlights(field_.grid,field_.config.width,[&](StompedGrid& grid,const EggFlight& egg) {
        sound("egglands");
        placeGeneratedEgg(grid,field_.dynamites,egg.landing(),egg.type(),egg.bonus(),next);
    },[this](const EndlessImpact& impact) { resolveImpact(impact); });
    for(unsigned pending=rewards;pending;--pending) { sound("reward"); }
    ready_=updateGridEntrance(field_.grid,0,ready_);
    if(shots_.started()&&phase_!=Phase::GameOver&&!campaignComplete_) { ++gameTime_; }
    bonuses_.updateScene();
    falling_.erase(std::remove_if(falling_.begin(),falling_.end(),[this](auto& egg) {
        if(egg.update()) { return false; }
        if(egg.type()==50) { collectedFragment(); }
        return true;
    }),falling_.end());
    scorePopups_.erase(std::remove_if(scorePopups_.begin(),scorePopups_.end(),
        [](auto& popup) { return !popup.update(); }),scorePopups_.end());
    const int pulse=int(pulseAlpha_)+pulseStep_;
    pulseAlpha_=unsigned(std::max(0,pulse));
    if(pulse>=255) { pulseAlpha_=255; pulseStep_=-2; }
    if(pulseAlpha_<=128) { pulseStep_=2; }
    if(fragmentStarted_) { titleAlpha_=titleAlpha_>5?titleAlpha_-5:0; }
    else if(--titleDelay_>0) { titleAlpha_=std::min(255u,titleAlpha_+5); }
    else { titleDelay_=0; if(titleAlpha_) { --titleAlpha_; } }
    kroneyEvents_=kroney_.update(shots_.started(),lost()?1:0);
    if(kroneyEvents_.threeSecondWarning) { sound("whirleysiren"); }
    if(kroneyEvents_.alarm==Kroney::Alarm::First) { sound("xwhirleyscoming1"); }
    else if(kroneyEvents_.alarm==Kroney::Alarm::Second) { sound("xwhirleyscoming2"); }
    else if(kroneyEvents_.alarm==Kroney::Alarm::Alternate) { sound("xtimesrunningout"); }
    syncAudioLoops();
    if(kroneyEvents_.elapsed) { motion_.timerElapsed();sound(field_.config.mode==FossilMode::Panic?"speedup":"footfall"); }
    if(phase_==Phase::GameOver) { gameOverAlpha_=std::min(255u,gameOverAlpha_+2); }
    else if(phase_==Phase::Crushing) {
        field_.grid.originY+=32.f;
        if(field_.grid.originY>496.f) {
            field_.grid.originY=496.f; phase_=Phase::GameOver; gameOverAlpha_=0; recoilY_=60;
        }
    }
    else if(pendingRound_) { updateTransition(); }
    else if(collected_) { updateCollection(); }
    else {
        motion_.updatePlaying(field_,hatchMarks_,{std::uint8_t(fragmentStarted_),std::uint8_t(ready_),dangerTicks_,bonusMask_},next);
        if(field_.grid.serializedTail[22]) { field_.grid.serializedTail[22]=0;sound("aooga"); }
        // 0x40A8D4: this separate alpha belongs only to the playing branch.
        promptAlpha_=fragmentStarted_ ? (promptAlpha_>3 ? promptAlpha_-3 : 0) : std::min(255u,promptAlpha_+3);
    }
    syncAudioLoops();
}
void FossilRuntime::sound(const char* name) const
{
    if(audio_&&!audioSuspended_) { audio_->sound(name); }
}
void FossilRuntime::reactTank(unsigned count)
{
    tank_.react(count,dangerTicks_!=0,[this] { return random_.fallback(); });
    if(tank_.pose()==Tank::Pose::Speaking) {
        constexpr const char* names[]={"","fireinthehole","charge","kaboom","blastit"};sound(names[tank_.wordFrame()]);
    }
}
void FossilRuntime::setAudio(AudioSink* audio)
{
    if(audio_!=audio) {
        if(audio_) { audio_->loop(SoundLoop::Grind,false);audio_->loop(SoundLoop::TickTock,false); }
        audio_=audio;publishedGrind_.reset();publishedTickTock_.reset();
    }
    syncAudioLoops();
}
void FossilRuntime::syncAudioLoops()
{
    if(!audio_) { return; }
    const bool running=!audioSuspended_&&(audioResults_||(!paused_&&gates_.countdown336<=0&&!gates_.dialog340));
    const auto publish=[&](SoundLoop kind,bool active,std::optional<bool>& previous) {
        if(!previous||*previous!=active) { audio_->loop(kind,active);previous=active; }
    };
    publish(SoundLoop::Grind,running&&grindLoopDesired_,publishedGrind_);
    publish(SoundLoop::TickTock,running&&kroney_.soundLoopDesired(),publishedTickTock_);
}
