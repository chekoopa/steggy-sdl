#include "tank_voice.h"
#include "time_trial_runtime.h"
#include "audio_sink.h"
#include <cmath>
#include <stdexcept>
namespace {
void tail(StompedGrid& g,unsigned o,std::uint32_t v) { for(unsigned i=0;i<4;++i) g.serializedTail[o+i]=std::uint8_t(v>>(i*8)); }
void validate(const StompedGrid& g) { if(!std::isfinite(g.originY)||std::abs(g.originY)>10000||!std::isfinite(g.lastRow)||g.lastRow<0||g.lastRow>=100) { throw std::invalid_argument("Unsupported Time Trial grid"); } }
}
TimeTrialRuntime::TimeTrialRuntime(int difficulty,std::uint32_t seed,bool tutorial)
    : TimeTrialRuntime(difficulty,EggRandom(seed>>1,seed),tutorial) {}
TimeTrialRuntime::TimeTrialRuntime(int difficulty,EggRandom random,bool tutorial)
    : random_(std::move(random)),field_(makeTimeTrialField(difficulty,[this] { return random_.fallback(); },tutorial)),
      motion_(field_.initialTargetY),tutorial_(tutorial)
{
    cachedBottom_=int(int(double(field_.grid.lastRow)*33.0-16.0)+double(field_.grid.originY));
    tail(field_.grid,0,std::uint32_t(cachedBottom_)); field_.hatchMarks.loaded(field_.grid);
    shots_.reset(QueuedEgg{1,0},{}); shots_.feederForDraw().selectOnNextUpdate();
    if(tutorial_) { gates_.inputBlocked580=1; }
}
std::optional<QueuedEgg> TimeTrialRuntime::nextCharge()
{
    return QueuedEgg{selectBottomGridEggColor(field_.grid,random_,true),0};
}
EndlessShotGates TimeTrialRuntime::gates() const
{
    auto result=gates_; if(won_) { result.gameOver305=1; } return result;
}
void TimeTrialRuntime::aim(int x,int y)
{
    if(paused_||gates_.inputBlocked580==1) { return; } aimScripted(x,y);
}
void TimeTrialRuntime::aimScripted(int x,int y)
{
    aimX_=x;aimY_=y;angle_=EggFlight::aimAngle(250,x,y); shots_.aim(angle_);
}
EndlessShotRequest TimeTrialRuntime::click()
{
    return paused_?EndlessShotRequest{}:shots_.click(gates());
}
void TimeTrialRuntime::clearScriptedGrid()
{
    field_.grid.cells.fill(0); field_.dynamites=GridDynamites{};
    tail(field_.grid,4,0); field_.grid.serializedTail[22]=0;
}
void TimeTrialRuntime::placeScriptedEgg(EggCellPosition p,unsigned type,unsigned bonus)
{
    if(bonus||type>19) { throw std::invalid_argument("Unsupported Time Trial scripted egg"); }
    placeGeneratedEgg(field_.grid,field_.dynamites,p,type,0,[this] { return random_.fallback(); });
}
std::pair<unsigned,std::uint32_t> TimeTrialRuntime::randomPreview() const
{
    auto copy=random_; return {copy.range(20),copy.fallback()};
}
void TimeTrialRuntime::sampleGrid()
{
    auto& grid=field_.grid; validate(grid);
    cachedBottom_=int(int(double(grid.lastRow)*33.0-16.0)+double(grid.originY));
    if(cachedBottom_>250&&dangerTicks_==0) { grid.serializedTail[21]=1; }
    dangerTicks_=cachedBottom_>250?dangerTicks_+1:0;
    tail(grid,0,std::uint32_t(cachedBottom_)); tail(grid,12,dangerTicks_);
    grid.serializedTail[16]=0; // Flashing is disabled; the native danger counter still updates.
    ordinary_=0;
    for(int pass=0;pass<2;++pass) {
        const int first=std::max(0,int(double(grid.lastRow)-10.0));
        for(int row=first;double(row)<=grid.lastRow;++row) {
            for(int col=0;col<field_.width/33+1;++col) {
                const auto type=grid.cell(col,row)&255; if(type&&type<18) { ++ordinary_; }
            }
        }
        if(ordinary_||pass==1) { break; }
        int bottom=0;
        for(int row=0;double(row)<=grid.lastRow;++row) {
            for(int col=0;col<15;++col) { if(grid.cell(col,row)&255) { bottom=row; break; } }
        }
        grid.lastRow=float(bottom);
    }
    tail(grid,4,ordinary_);
}

void TimeTrialRuntime::removeDynamite(EggCellPosition cell, bool destroyed)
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

void TimeTrialRuntime::destroyEgg(const RemovedEgg& egg, bool destroyed)
{
    const auto p = egg.position;
    const int x = 250-field_.width/2+p.column*33+(p.row%2 ? 16 : 0)+16;
    const int y = int(double(field_.grid.originY)+p.row*33)+16;
    if (egg.cell&0x100u) { broken_+=25; }
    // Shared 0x415A20 path: baby/yolk, whites, four shells, then dynamite.
    // Collect at this point in the shared list, before baby/yolk and shells.
    debris_.destroy(x,y,egg.cell,0u,[this] { return random_.fallback(); },[this] { return nextSceneOrder_++; });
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

void TimeTrialRuntime::resolveImpact(const EndlessImpact& impact)
{
    if(impact.type>0&&impact.type<18&&impact.resolution.matched.size()>=3) {
        broken_+=impact.resolution.matched.size(); dropped_+=impact.resolution.detached.size();
    } else if(impact.type==0) { broken_+=10*impact.resolution.bombHits; }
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
            // 0x417020: each occupied target's flash and explosion sound
            // precede its own 0x415A20 debris/baby callback.
            explode(p,false);sound("explosion");
            const auto egg=std::find_if(impact.resolution.matched.begin(),impact.resolution.matched.end(),[&](const auto& item) {
                return item.position.column==p.column&&item.position.row==p.row;
            });
            if(egg!=impact.resolution.matched.end()) { destroyEgg(*egg,true); }
        }
    } else if(impact.state==EggFlight::State::Attached) {
        if(impact.resolution.matched.size()>=3) { sound("breakegg");sound("explosion"); }
    }
    if(!bomb) { for (const auto& egg : impact.resolution.matched) { destroyEgg(egg,true); } }
    if (!bomb && !impact.resolution.matched.empty()) { reactTank(unsigned(impact.resolution.matched.size())); }
    for (const auto& egg : impact.resolution.detached) {
        falling_.emplace_back(egg,field_.grid,field_.width); falling_.back().sceneOrder = nextSceneOrder_++;
        removeDynamite(egg.position,false);
    }
    if (impact.recoilY) { recoilY_ = *impact.recoilY; }

}

void TimeTrialRuntime::sound(const char* name) const
{
    if(audio_) { audio_->sound(name); }
}
void TimeTrialRuntime::reactTank(unsigned matched)
{
    // game+329 remains zero in Time Trial, including below the lower line.
    tank_.react(matched,false,[this] { return random_.fallback(); });
    if(const auto* voice=tankReactionSound(tank_)) { sound(voice); }
}
unsigned TimeTrialRuntime::updateEffects()
{
    // Native reward writes game+264, but Time Trial's selector ignores it.
    const unsigned rewards=debris_.update();
    const auto update=[](auto& list) {
        list.erase(std::remove_if(list.begin(),list.end(),[](auto& item) { return !item.update(); }),list.end());
    };
    update(explosions_); update(shells_); update(fallingDynamites_);
    return rewards;
}
void TimeTrialRuntime::update()
{
    if(paused_||gates_.countdown336>0) { return; }
    validate(field_.grid); ++ticks_; impacts_.clear();
    // Common 0x406AA0 updates the existing Inchy before feeder/grid/flights.
    if(won_) {
        ++winTicks_;
        if(winTicks_==125) { sound("inchypop"); }
        if(winTicks_==175) { sound("xgameover"); }
    }
    const auto next=[this] { return random_.fallback(); };
    // 0x431E50 is the common two-line instruction pulse, before the sling.
    if(started()) { promptAlpha_=promptAlpha_>2?promptAlpha_-2:0; }
    else {
        const int value=int(promptAlpha_)+promptDirection_*4;
        promptAlpha_=unsigned(value);
        if(value<128) { promptDirection_=1; }
        if(value>255) { promptAlpha_=255; promptDirection_=-1; }
    }
    shots_.beginTick();
    shots_.updateFeeder([this] { return nextCharge(); },won_,false,started());
    if(shots_.feeder().alertSound()) { sound("alert"); }
    tank_.update(next);const auto rewards=updateEffects();
    field_.hatchMarks.updateWithPeriod(field_.grid,field_.width,field_.hatchPeriodTicks,next);
    field_.dynamites.update(); sampleGrid();
    impacts_=shots_.updateFlights(field_.grid,field_.width,[&](StompedGrid& grid,const EggFlight& egg) {
        sound("egglands"); // 0x415006 precedes SetCell and matching.
        placeGeneratedEgg(grid,field_.dynamites,egg.landing(),egg.type(),egg.bonus(),next);
    },[this](const EndlessImpact& impact) { resolveImpact(impact); });
    // Native mixed-list dispatch finishes projectile sounds before reward
    // destructors. Keep the existing simulation order and defer only output.
    for(unsigned pending=rewards;pending;--pending) { sound("reward"); }
    motion_.updateEntrance(field_.grid);
    if(started()&&!won_) { ++gameTime_; }
    falling_.erase(std::remove_if(falling_.begin(),falling_.end(),[](auto& egg) { return !egg.update(); }),falling_.end());
    // Native 0x412421 runs this even before the first shot and after winning.
    motion_.updatePlaying(field_.grid,cachedBottom_);
    if(ordinary_==0) {
        if(!won_) { won_=true; alpha_=0; winTicks_=0; } // 0x4124E4 creates 0x422D90(...,2).
        else { alpha_=std::min(255u,alpha_+2); }
    }
}

