#include "stomped_snapshot.h"
#include "native_stomped_save.h"
#include "time_trial_snapshot.h"
#include "native_time_trial_save.h"
#include "endless_snapshot.h"
#include "native_endless_save.h"
#include "fossil_snapshot.h"
#include "native_fossil_save.h"
#include <algorithm>
#include <cstring>
#include <cmath>
#include <fstream>
#include <limits>
#include <type_traits>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace {
void check(bool valid, const char* field) { if (!valid) { throw std::runtime_error(std::string("Invalid Stomped snapshot: ")+field); } }
// A non-cryptographic integrity stamp for accidental corruption and mismatched EGG data.
std::uint64_t stamp(const std::vector<std::uint8_t>& bytes)
{
    std::uint64_t value = 14695981039346656037ull;
    for (auto byte : bytes) { value = (value^byte)*1099511628211ull; }
    return value;
}
}

// Only explicit simulation fields are visited. SDL resources, pointers, callbacks,
// captured input and modal pause state are never serialized.
struct StompedSnapshotCodec {
    static void importNative(StompedBoardPreview& board, const NativeStompedSave& save);
    static NativeStompedSave exportNative(const StompedBoardPreview& board);
    static void importScene(StompedBoardPreview& board, const NativeSavedObject& object, bool latePopup);
    struct SceneTarget {
        std::uint64_t& nextSceneOrder_;
        std::vector<FallingEgg>& falling_;
        std::vector<FallingDynamite>& fallingDynamites_;
        EggDebris& debris_;
        std::vector<EggExplosion>& explosions_;
        std::vector<EggShellFragment>& shells_;
        std::vector<ScorePopup>& popups_;
        TimedBonuses& bonuses_;
        bool fossilSpecialTypes=false;
    };
    static void importScene(SceneTarget target, const NativeSavedObject& object, bool latePopup);
    static void importNative(TimeTrialRuntime& game,const NativeTimeTrialSave& save);
    static void importNative(EndlessRuntime& game,const NativeEndlessSave& save);
    static void importNative(FossilRuntime& game,const NativeFossilSave& save,FossilCampaignState& campaign,
        const std::function<FossilFragmentMask(const FossilRoundConfig&)>& maskFactory,
        const std::function<FossilMuseumState::Label(const std::string&)>& labelResolver);
    template<class A> static void visit(A& a, EggCellPosition& t) {
        a(t.column,t.row);
        check(t.column >= -1 && t.column < 15 && t.row >= -1 && t.row < 100,"Cell coordinate");
    }
    template<class A> static void visit(A& a, QueuedEgg& t) {
        a(t.type,t.bonus);
        check(t.type <= 20 && t.bonus <= 10,"Queued egg");
    }
    template<class A> static void visit(A& a, CarriedEgg& t) {
        a(t.egg,t.x,t.y,t.spark);
        check(t.spark >= 0 && t.spark < 3,"Carried spark");
    }
    template<class A> static void visit(A& a, RemovedEgg& t) {
        a(t.position,t.cell);
    }
    template<class A> static void visit(A& a, EggResolution& t) {
        a(t.matched,t.detached,t.bombHits,t.bombTargets);
    }
    template<class A> static void visit(A& a, StompedGrid& t) {
        a(t.originY,t.cells,t.lastRow,t.serializedTail,t.attachments);
        check(t.lastRow >= -1 && t.lastRow < 100 && std::abs(t.originY) <= 10000,"Grid geometry");
    }
    template<class A> static void visit(A& a, EggRandom& t) {
        a(t.state_,t.first_,t.second_,*t.fallback_);
        check(t.first_ < 55 && t.second_ < 55,"Selection RNG index");
    }
    template<class A> static void visit(A& a, Sexy::LegacyMTRand& t) {
        a(t.state_,t.index_);
        check(t.index_ <= 624,"MT index");
    }
    template<class A> static void visit(A& a, EggQueue& t) {
        a(t.types_,t.bonuses_,t.position_,t.lastScripted_,t.excluded_,t.previous_);
        if (a.version >= 9) { a(t.pendingBonus_); }
        else { check(!t.pendingBonus_,"Pending reward needs version 9"); }
        check(t.pendingBonus_ <= 10 || t.pendingBonus_ == 20,"Pending egg bonus");
        for (auto v : t.types_) { check(v <= 20,"Scripted egg type"); }
        for (auto v : t.bonuses_) { check(v <= 10,"Scripted bonus"); }
        check(t.position_ <= 256 && t.lastScripted_ < 256 && t.previous_ >= -1 && t.previous_ <= 20 && t.excluded_ >= -1 && t.excluded_ <= 20,"Queue cursor");
    }
    template<class A> static void visit(A& a, EggFlight& t) {
        a(t.x_,t.y_,t.vx_,t.vy_,t.type_,t.bonus_,t.ticks_,t.state_,t.landing_);
        check(t.type_ <= 20 && t.bonus_ <= 10 && unsigned(t.state_) <= 3,"Flight state");
    }
    template<class A> static void visit(A& a, EggFeeder& t) {
        a(t.held_,t.thrown_,t.hidden_,t.bob_,t.throwVy_,t.phase_,t.blocked_,t.invalid_,t.alertTicks_,t.alertVisible_);
        if (a.version >= 2) { a(t.selectPending_); }
        else { check(!t.selectPending_,"Pending feeder selection needs version 2"); }
        if (a.version >= 6) { a(t.specialAlert_); }
        else { check(!t.specialAlert_,"Special feeder alert needs version 6"); }
        check(t.alertTicks_ >= -1000000 && t.alertTicks_ <= 1000000,"Feeder alert clock");
    }
    template<class A> static void visit(A& a, Tank& t) {
        a(t.pose_,t.eyes_,t.phrase_,t.syllable_,t.count_,t.idleTicks_,t.blinkTicks_,t.frames_,t.durations_);
        check(unsigned(t.pose_) <= 2 && t.eyes_ <= 3 && t.phrase_ <= 3 && t.syllable_ < 7 && t.count_ <= 7,"Tank state"); for (auto v : t.frames_) { check(v <= 3,"Mouth frame"); }
    }
    template<class A> static void visit(A& a, GridDynamite& t) {
        a(t.cell,t.x,t.y,t.vx,t.vy,t.age,t.spark,t.frame,t.alive);
        check(t.cell.column >= 0 && t.cell.row >= 0 && t.frame < 3 && t.spark >= 0 && t.spark < 3,"Attached dynamite");
    }
    template<class A> static void visit(A& a, FallingDynamite& t) {
        a(t.drawOrder,t.x,t.y,t.vy,t.gravity,t.frame);
        check(t.frame < 3,"Falling dynamite frame");
    }
    template<class A> static void visit(A& a, GridDynamites& t) {
        a(t.lookup_,t.objects_);
        for (int i : t.lookup_) { check(i >= -1 && (i < 0 || std::size_t(i) < t.objects_.size()),"Dynamite index"); }
    }
    template<class A> static void visit(A& a, GridHatchMark& t) {
        a(t.cell,t.remaining);
        check(t.cell.column >= 0 && t.cell.row >= 0,"Hatch marker coordinate");
    }
    template<class A> static void visit(A& a, GridHatchMarks& t) {
        a(t.cachedBottom_,t.objects_);
    }
    template<class A> static void visit(A& a, EggShake& t) {
        a(t.state_);
    }
    template<class A> static void visit(A& a, RoundArrival& t) {
        a(t.width_,t.offset_,t.targetWidth_,t.targetOffset_,t.settle_,t.titleDelay_,t.titleAlpha_,t.clearedAlpha_,t.hold_,t.active_,t.reloaded_);
        if (a.version >= 4) { a(t.initialSnap_); }
        else { check(!t.initialSnap_,"Initial geometry snap needs version 4"); }
        check(t.width_ >= 57 && t.width_ <= 490 && t.offset_ >= -490 && t.offset_ <= 490 && t.titleAlpha_ <= 255 && t.clearedAlpha_ <= 255,"Round entry geometry");
    }
    template<class A> static void visit(A& a, ChargeSwap& t) {
        a(t.offset_,t.active_,t.pending_);
        check(t.offset_ >= 0 && t.offset_ <= 56,"Charge replacement");
    }
    template<class A> static void visit(A& a, SlingshotMotion& t) {
        a(t.angle_,t.handX_,t.handY_,t.vertical_,t.recoilX_,t.recoilY_,t.following_);
        check(t.angle_ >= 0 && t.angle_ < 360 && t.handX_ > -10000 && t.handX_ < 10000 && t.handY_ > -10000 && t.handY_ < 10000 && t.vertical_ >= 0 && t.vertical_ <= 56,"Slingshot geometry");
    }
    template<class A> static void visit(A& a, AimGuide& t) {
        a(t.extension_,t.terminalOffset_,t.red_,t.cyan_);
        check(t.red_ <= 255 && t.cyan_ <= 255 && t.extension_ > -10000 && t.extension_ < 10000 && t.terminalOffset_ > -10000 && t.terminalOffset_ < 10000,"Aim guide");
    }
    template<class A> static void visit(A& a, TimedBonusCollection& t) {
        a(t.x,t.y,t.vx,t.vy,t.ticks,t.type,t.drawOrder);
        check(t.type >= 1 && t.type <= 10,"Bonus collection");
    }
    template<class A> static void visit(A& a, TimedBonusEffect& t) {
        a(t.remaining,t.blinkTicks,t.radius,t.offset,t.visible,t.type);
        check(t.type >= 1 && t.type <= 10 && t.radius < 1000 && t.offset < 360,"Timed bonus");
    }
    template<class A> static void visit(A& a, TimedBonuses& t) {
        a(t.collections_,t.effects_,t.angle_,t.nextOffset_,t.mask_);
        check(t.angle_ < 360 && (t.mask_ & ~127u) == 0,"Bonus flags");
    }
    template<class A> static void visit(A& a, FallingEgg& t) {
        a(t.x_,t.y_,t.velocity_,t.acceleration_,t.cell_);
        if (a.version >= 3) { a(t.sceneOrder); }
        else { check(!t.sceneOrder,"Ordered falling egg needs version 3"); }
    }
    template<class A> static void visit(A& a, ScoreAward& t) {
        a(t.kind,t.cell,t.basePoints,t.multiplierMask);
    }
    template<class A> static void visit(A& a, StompedScore& t) {
        a(t.difficulty_,t.comboIndex_,t.bestCombo_,t.total_,t.clearing_,t.bonusGiven_,t.awards_);
        check(t.difficulty_ >= 1 && t.difficulty_ <= 3 && t.comboIndex_ >= -1 && t.comboIndex_ <= 7 && t.bestCombo_ >= 0 && t.bestCombo_ <= 8,"Score state");
    }
    template<class A> static void visit(A& a, StompedPressure& t) {
        a(t.interval_,t.remaining_,t.meter_,t.meterTarget_,t.targetY_,t.cachedBottom_,t.descending_,t.flash_,t.dangerTicks_,t.flashTicks_,t.gameOverAlpha_,t.phase_);
        if (a.version >= 6) { a(t.impulse_); }
        else { check(t.impulse_ == 0,"Vertical impulse needs version 6"); }
        check(std::abs(t.impulse_) <= 1000.f,"Vertical impulse range");
        check(unsigned(t.phase_) <= 2 && t.flashTicks_ <= 25 && t.gameOverAlpha_ <= 255 && t.interval_ >= 3,"Pressure state");
    }
    template<class A> static void visit(A& a, MamaWarning& t) {
        a(t.ticks_);
    }
    template<class A> static void visit(A& a, StompedProgress& t) {
        a(t.first_,t.index_,t.count_,t.roundNumber_,t.cycles_,t.fired_,t.clearing_,t.fade_,t.settlementTicks_,t.cachedBottom_);
        check(t.count_ > 0 && t.first_ < t.count_ && t.index_ >= t.first_ && t.index_ < t.count_ && t.roundNumber_ > 0 && t.fade_ <= 255 && t.settlementTicks_ <= 400,"Round progress");
    }
    template<class A> static void visit(A& a, EggExplosion& t) {
        a(t.drawOrder,t.x,t.y,t.phase,t.speed,t.large);
        check(t.phase >= 0 && t.phase < 16 && t.speed >= 0 && t.speed <= 1,"Explosion frame");
    }
    template<class A> static void visit(A& a, EggShellFragment& t) {
        a(t.drawOrder,t.x,t.y,t.vx,t.vy,t.gravity,t.type,t.quadrant);
        check(t.type >= 1 && t.type <= 20 && t.quadrant < 4,"Shell atlas frame");
    }
    template<class A> static void visit(A& a, EggWhiteDrop& t) {
        a(t.drawOrder,t.x,t.y,t.vx,t.vy);
    }
    template<class A> static void visit(A& a, EggYolk& t) {
        a(t.drawOrder,t.x,t.y,t.vy,t.gravity,t.frame);
        check(t.frame < 2,"Yolk frame");
    }
    template<class A> static void visit(A& a, EggWowStar& t) {
        a(t.drawOrder,t.x,t.y,t.vx,t.vy,t.frame);
        check(t.frame < 5,"Star frame");
    }
    template<class A> static void visit(A& a, EggHatchling& t) {
        a(t.drawOrder,t.x,t.y,t.vy,t.gravity,t.frame,t.hold);
        check(t.frame < 3,"Hatchling frame");
    }
    template<class A> static void visit(A& a, ScorePopup& t) {
        a(t.text,t.x,t.y,t.speed,t.blink,t.remaining,t.yellow);
        if (a.version >= 3) { a(t.sceneOrder); }
        else { check(!t.sceneOrder,"Scene popup needs version 3"); }
    }
    template<class A> static void visit(A& a, EggDebris& t) {
        a(t.whites,t.yolks,t.stars,t.hatchlings);
    }
    template<class A> static void visit(A& a, StompedBoardPreview::FlyingEgg& t) {
        a(t.egg,t.spark,t.id);
        if (a.version >= 2) { a(t.foreground); }
        else { check(t.foreground,"Background projectile needs version 2"); }
    }
    template<class A> static void visit(A& a, StompedBoardPreview::ChargeFlash& t) {
        a(t.remaining,t.toggleTicks,t.originalType,t.bomb);
        check(t.remaining >= 0 && t.remaining <= 175 && t.toggleTicks >= 1 && t.toggleTicks <= 15 && t.originalType <= 19,"Charge flash clock/type");
    }
    template<class A> static void visit(A& a, ComboAnnouncements::Pending& t) {
        a(t.ticks,t.action); check(t.ticks <= 1000000 && t.action <= 8,"Announcer pending action");
    }
    template<class A> static void visit(A& a, ComboAnnouncements& t) {
        a(t.pending_,t.phase_,t.phaseTicks_,t.rank_,t.mouthRank_,t.mouthTicks_,t.balloon_);
        if (a.version >= 10) { a(t.blinkTicks_,t.blinkEnabled_); }
        if (a.version >= 12) { a(t.mouthFinished_); }
        else { check(!t.mouthFinished_,"Finished announcer mouth needs version 12"); }
        check(t.blinkTicks_ >= -50 && t.blinkTicks_ <= 349 && (t.blinkEnabled_ || t.blinkTicks_ == 0),"Announcer blink clock");
        check(t.phase_ <= 5 && t.phaseTicks_ <= 3 &&
            ((t.phase_ == 0 || t.phase_ == 5) ? t.phaseTicks_ == 0 : t.phaseTicks_ != 0),"Announcer body clock");
        check(t.rank_ <= 7 && t.mouthRank_ <= 7 && t.mouthTicks_ <= ComboAnnouncements::duration(t.mouthRank_) &&
            (!t.rank_ || t.rank_ == t.mouthRank_),"Announcer speech clock");
    }
    template<class A> static void visit(A& a, StompedBoardPreview& t) {
        a(t.scoreTag_,t.progress_,t.scoring_,t.grid_,t.gridDynamites_,t.hatchMarks_,t.eggShake_,t.fallingDynamites_,t.pressure_,t.mamaWarning_,t.arrival_,t.queue_,t.random_,t.loaded_,t.chargeSwap_,t.pendingSwap_,t.flights_,t.nextFlightId_,t.bandFlight_,t.feeder_,t.tank_,t.resolution_,t.falling_,t.explosions_,t.shells_,t.nextSceneOrder_,t.debris_,t.popups_,t.bonuses_,t.launcher_,t.aimGuide_,t.loadedSpark_,t.angle_,t.mouseX_,t.mouseY_,t.gameTime_,t.babiesHatched_,t.transitionFailed_,t.paused_);
        if (a.version >= 5) { a(t.chargeFlash_); }
        else { check(!t.chargeFlash_,"Charge flash needs version 5"); }
        // Versions 1..7 predate the sidebar presenter and retain its fresh default.
        if (a.version < 12) { check(!t.announcements_->mouthFinished_,"Finished announcer mouth needs version 12"); }
        if (a.version < 10) { check(!t.announcements_->blinkEnabled_,"App sidebar needs version 10"); }
        if (a.version >= 8) { a(*t.announcements_); }
        if (a.version >= 11) { a(t.recoilX_,t.recoilY_); }
        else { check(t.recoilX_ == 0 && t.recoilY_ == 0,"Field recoil needs version 11"); }
        check(t.recoilX_ >= -10000 && t.recoilX_ <= 10000 && t.recoilY_ >= -10000 && t.recoilY_ <= 10000,"Field recoil range");
        check(t.progress_.count_ == t.levels_.rounds.size() && t.progress_.first_ == t.levels_.startingRound(t.scoring_.difficulty_) && t.angle_ >= 0 && t.angle_ < 360,"Board resources or angle"); t.validateRound(t.round());
    }
    template<class A> static void visit(A& a, StompedSnapshot& t) {
        a(t.resource,t.difficulty,t.resourceStamp,t.state);
        if (a.version >= 7) { a(t.description,t.thumbnail); }
        else { check(t.description.empty() && !t.thumbnail,"Save preview needs version 7"); }
        check(t.description.size() <= 19,"Save description length");
        if (t.thumbnail) { check(t.thumbnail->width == 60 && t.thumbnail->height == 60 && t.thumbnail->pixels.size() == 3600,"Save thumbnail"); }
        check(t.difficulty >= 1 && t.difficulty <= 3 && !t.resource.empty() && t.resource.size() <= 512,"Save metadata");
        check(t.stateVersion >= 1 && t.stateVersion <= 12,"Unsupported version");
    }
    template<class A> static void visit(A& a, Image& t) { a(t.width,t.height,t.pixels); }
    template<class A> static void visit(A& a, TimeTrialSnapshot& t) {
        a(t.difficulty,t.state,t.description,t.thumbnail);
        check(t.stateVersion >= 1 && t.stateVersion <= 2,"Unsupported Time Trial version");
        check(t.difficulty >= 1 && t.difficulty <= 3,"Time Trial difficulty");
        check(t.description.size() <= 19,"Save description length");
        if(t.thumbnail) { check(t.thumbnail->width == 60 && t.thumbnail->height == 60 && t.thumbnail->pixels.size() == 3600,"Save thumbnail"); }
    }
    template<class A> static void visit(A& a, TimeTrialField& t) {
        a(t.difficulty,t.width,t.rows,t.initialTargetY,t.grid,t.dynamites,t.hatchMarks,t.hatchPeriodTicks);
        check(t.difficulty >= 1 && t.difficulty <= 3 && t.width == 416 &&
            t.rows == (t.difficulty == 1 ? 60 : t.difficulty == 2 ? 30 : 15) &&
            t.initialTargetY == -t.rows*33 && t.hatchPeriodTicks == 200,"Time Trial field configuration");
        check(t.grid.lastRow >= 0 && t.grid.eggTypeLimit() == unsigned(t.difficulty*2+3),"Time Trial finite grid");
        for(auto cell : t.grid.cells) { check((cell&255) <= 19 && ((cell>>9)&15) <= 10,"Time Trial cell"); }
    }
    template<class A> static void visit(A& a, TimeTrialMotion& t) {
        a(t.target_,t.ready_); check(t.target_ >= -10000 && t.target_ <= 10000,"Time Trial motion");
    }
    template<class A> static void visit(A& a, EndlessFlyingEgg& t) { a(t.egg,t.foreground,t.id,t.spark); check(t.spark >= 0 && t.spark < 3,"Projectile spark"); }
    template<class A> static void visit(A& a, EndlessShots& t) {
        a(t.center_,t.angle_,t.chargeOffset_,t.loaded_,t.loadedSpark_,t.feeder_,t.launcher_,t.flights_,t.nextId_,t.bandFlight_,t.lastFired_,t.acceptedClicks_,t.started_);
        check(t.center_ == 250 && t.angle_ >= 0 && t.angle_ < 360 && t.chargeOffset_ >= 0 && t.chargeOffset_ <= 56,"Shared launcher");
        check(t.loadedSpark_ >= 0 && t.loadedSpark_ < 3 && (!t.lastFired_ || *t.lastFired_ <= 19),"Time Trial loaded egg");
        std::vector<std::uint64_t> ids;
        for(const auto& flight : t.flights_) { check(flight.id < t.nextId_,"Projectile identifier"); ids.push_back(flight.id); }
        std::sort(ids.begin(),ids.end()); check(std::adjacent_find(ids.begin(),ids.end()) == ids.end(),"Duplicate projectile identifier");
        check(!t.bandFlight_ || *t.bandFlight_ < t.nextId_,"Band projectile identifier");
    }
    template<class A> static void visit(A& a, BonusScoreAward& t) { a(t.type,t.multiplierMask); check(t.type >= 8 && t.type <= 10 && t.multiplierMask <= 127,"Bonus award"); }
    template<class A> static void visit(A& a, EndlessImpact& t) {
        a(t.id,t.type,t.bonus,t.state,t.cell,t.resolution,t.recoilY,t.worldX,t.worldY);
        check(t.type <= 19 && t.bonus <= 10 && unsigned(t.state) <= 3,"Impact state");
    }
    template<class A> static void visit(A& a, TimeTrialRuntime& t) {
        // Host dialogs, focus, captured input and their temporary gates are omitted.
        a(t.random_,t.field_,t.motion_,t.shots_,t.tank_,t.bonuses_,t.paused_,t.ticks_,t.gameTime_,t.nextSceneOrder_,t.broken_,t.dropped_,
            t.cachedBottom_,t.angle_,t.recoilY_,t.aimX_,t.aimY_,t.dangerTicks_,t.ordinary_,t.maximumRows_,t.promptAlpha_,t.promptDirection_,
            t.pointAwards_,t.impacts_,t.falling_,t.debris_,t.shells_,t.explosions_,t.fallingDynamites_);
        check(!t.won_ && !t.tutorial_,"Finished or Tutorial Time Trial");
        check(t.shots_.chargeOffset_ == 0,"Time Trial charge offset");
        check(t.angle_ >= 0 && t.angle_ < 360 && t.promptAlpha_ <= 258 && (t.promptDirection_ == 1 || t.promptDirection_ == -1),"Time Trial aim or instruction pulse");
        check(t.gameTime_ <= std::uint64_t(std::numeric_limits<std::int32_t>::max()) && std::abs(std::int64_t(t.cachedBottom_)) <= 10000 &&
            t.maximumRows_ <= 100 && t.ordinary_ <= 1500 && std::abs(std::int64_t(t.recoilY_)) <= 10000,"Time Trial counters");
    }
    template<class A> static void visit(A& a, EndlessSnapshot& t) {
        a(t.difficulty,t.state,t.description,t.thumbnail);
        check(t.stateVersion == 1,"Unsupported Endless version");
        check(t.difficulty >= 1 && t.difficulty <= 3,"Endless difficulty");
        check(t.description.size() <= 19,"Save description length");
        if(t.thumbnail) { check(t.thumbnail->width == 60 && t.thumbnail->height == 60 && t.thumbnail->pixels.size() == 3600,"Save thumbnail"); }
    }
    template<class A> static void visit(A& a, EndlessDescent& t) {
        a(t.rate_,t.minimum_,t.upperThreshold_,t.cooldown_);
        check(t.rate_ >= 0 && t.minimum_ > 0 && t.upperThreshold_ >= 200 && t.upperThreshold_ <= 250 &&
            t.cooldown_ >= 0 && t.cooldown_ <= 100,"Endless descent");
    }
    template<class A> static void visit(A& a, EndlessField& t) {
        a(t.width,t.grid,t.dynamites,t.hatchMarks,t.descent,t.hatchPeriodTicks,t.pendingBonus,t.kroneySeconds);
        check(t.width >= 202 && t.width <= 437 && t.kroneySeconds > 0 && t.hatchPeriodTicks <= 5000000 &&
            (t.pendingBonus <= 10 || t.pendingBonus == 20),"Endless field configuration");
        check(t.grid.eggTypeLimit() >= 1 && t.grid.eggTypeLimit() <= 20,"Endless palette");
        for(auto cell : t.grid.cells) { check((cell&255) <= 19 && ((cell>>9)&15) <= 10,"Endless cell"); }
    }
    template<class A> static void visit(A& a, EndlessEggQueue& t) {
        a(t.excluded_,t.pendingBonus_);
        check(t.excluded_ >= -1 && t.excluded_ <= 19 && (t.pendingBonus_ <= 10 || t.pendingBonus_ == 20),"Endless next charge");
    }
    template<class A> static void visit(A& a, EndlessMotion& t) {
        a(t.entryTarget_,t.ready_,t.impulse_,t.phase_,t.alpha_);
        check(t.entryTarget_ >= -10000 && t.entryTarget_ <= 10000 && std::abs(t.impulse_) <= 1000 &&
            unsigned(t.phase_) <= 2 && t.alpha_ <= 255,"Endless motion");
    }
    template<class A> static void visit(A& a, EndlessScore& t) {
        a(t.difficulty_,t.comboIndex_,t.bestCombo_,t.rank_,t.total_,t.tutorial_,t.rankChanged_,t.awards_);
        check(t.difficulty_ >= 1 && t.difficulty_ <= 3 && t.comboIndex_ >= -1 && t.comboIndex_ <= 7 &&
            t.bestCombo_ >= 0 && t.bestCombo_ <= 8 && t.rank_ >= 0 && t.rank_ < 20 && !t.tutorial_,"Endless score");
    }
    template<class A> static void visit(A& a, Kroney::Events& t) {
        a(t.elapsed,t.threeSecondWarning,t.alarm);check(unsigned(t.alarm) <= 3,"Kroney event");
    }
    template<class A> static void visit(A& a, Kroney& t) {
        a(t.phase_,t.frame_,t.bodyY_,t.sandFraction_,t.remaining_,t.alarmCountdown_,t.duration_,
            t.initialFlip_,t.alertVisible_,t.secondAlarm_,t.alternateAlarm43_,t.soundLoopDesired_);
        check(unsigned(t.phase_) <= 1 && t.frame_ >= 0 && t.frame_ < 14.1f && t.duration_ > 0,"Kroney clock");
    }
    template<class A> static void visit(A& a, Whirley::Bounds& t) { a(t.left,t.top,t.right,t.bottom); }
    template<class A> static void visit(A& a, Whirley& t) {
        a(t.x_,t.y_,t.vx_,t.vy_,t.maximumX_,t.maximumY_,t.frame_,t.eggType_,t.phase_,t.bounds_,t.alive_,t.shotPending_,t.boundsValid_);
        check(t.eggType_ >= 1 && t.eggType_ <= 20 && unsigned(t.phase_) <= 2 && t.frame_ >= 0 && t.frame_ < 12,"Whirley state");
    }
    template<class A> static void visit(A& a, WhirleyScoreAward& t) { a(t.x,t.y,t.raw,t.allowCombo);check(t.raw == 25,"Whirley award"); }
    template<class A> static void visit(A& a, BombFlash& t) {
        a(t.state_.remaining,t.state_.bomb,t.state_.toggleTicks,t.state_.originalType,t.active_);
        check(t.active_ && t.state_.remaining >= 0 && t.state_.remaining <= 175 && t.state_.toggleTicks >= 1 &&
            t.state_.toggleTicks <= 15 && t.state_.originalType <= 19,"Thunderbolt controller");
    }
    template<class A> static void visit(A& a, EndlessRuntime& t) {
        // Presentation callbacks, audio bindings, focus and captured modal input are transient.
        a(t.random_,t.field_,t.queue_,t.shots_,t.motion_,t.scoring_,t.scorePopups_,t.comboAnnouncements_,t.tank_,t.kroney_,t.kroneyEvents_,
            t.whirleys_,t.whirleyAwards_,t.whirleySpeedRank_,t.whirleysShot_,t.sectionResetCount_,t.chargeSwap_,t.bombFlash_,t.pendingSwap_,
            t.bonusMask_,t.dangerTicks_,t.flashTicks_,t.gameOverTicks_,t.resultScore_,t.cachedBottom_,t.angle_,t.recoilX_,t.recoilY_,t.aimX_,t.aimY_,
            t.paused_,t.flash_,t.ticks_,t.gameTime_,t.kroneyElapsedEvents_,t.nextSceneOrder_,t.rewardsIssued_,t.babiesHatched_,
            t.falling_,t.debris_,t.bonuses_,t.pointAwards_,t.widthPhase_,t.explosions_,t.shells_,t.fallingDynamites_,t.impacts_,t.crushed_);
        check(!t.tutorial_ && t.motion_.phase_ != EndlessMotion::Phase::GameOver && !t.gameOverTicks_ && !t.resultScore_,"Finished or Tutorial Endless");
        check(t.angle_ >= 0 && t.angle_ < 360 && std::abs(std::int64_t(t.cachedBottom_)) <= 10000 && std::abs(std::int64_t(t.recoilY_)) <= 10000 &&
            std::abs(std::int64_t(t.recoilX_)) <= 10000 && t.flashTicks_ <= 25 && (t.bonusMask_&~127u) == 0 && t.whirleySpeedRank_ >= 0 && t.whirleySpeedRank_ <= 100,"Endless counters");
        check(t.field_.pendingBonus == t.queue_.pendingBonus_,"Endless pending reward identity");
        for(auto caption : t.comboAnnouncements_) { check(caption <= 7,"Endless combo announcement"); }
    }
    template<class A> static void visit(A& a, FossilRoundConfig& t) {
        a(t.mode,t.fossil,t.part,t.width,t.colors,t.eggWidth,t.rows,t.pendingBonus,t.kroneySeconds,t.fragmentCell,
            t.fragmentImageX,t.fragmentImageY,t.fragmentMask,t.fallSpeed,t.fallSpeedUp,t.setup,t.outlineRgb);
        check(unsigned(t.mode)<=1 && t.fossil>=1 && t.fossil<=15 && t.part>=1 && t.part<=3,"Fossil round index");
        check(t.width>=57 && t.width<=490 && t.colors>=1 && t.colors<=20 && t.rows>=1 && t.rows<100 &&
            unsigned(t.setup)<=3 && t.eggWidth>=0 && t.eggWidth<=15 && (t.setup==FossilSetup::Fill || t.eggWidth>0) &&
            t.pendingBonus<=10 && t.kroneySeconds>0 && t.fallSpeed>=0 && t.fallSpeedUp>=0 && t.outlineRgb<=0xffffff &&
            t.fragmentCell.column>=0 && t.fragmentCell.row>=0 && t.fragmentImageX>=0 && t.fragmentImageX<=1024 &&
            t.fragmentImageY>=0 && t.fragmentImageY<=1024 && t.fragmentMask>=1 && t.fragmentMask<=7,"Fossil round configuration");
        const auto canonical=fossilRound(t.mode,t.fossil,t.part);
        if constexpr(A::reading) { t.fragmentResource=canonical.fragmentResource; }
        else { check(t.fragmentResource && std::string(t.fragmentResource)==canonical.fragmentResource,"Fossil fragment resource"); }
    }
    template<class A> static void visit(A& a, FossilFragmentMask& t) {
        a(t.width,t.height);
        check(t.width>=1 && t.width<=1024 && t.height>=1 && t.height<=1024,"Fossil fragment dimensions");
        a(t.alpha);check(t.alpha.size()==std::size_t(t.width)*std::size_t(t.height),"Fossil fragment alpha size");
    }
    template<class A> static void visit(A& a, FossilField& t) {
        a(t.config,t.grid,t.dynamites,t.hatchPeriodTicks);
        check(t.grid.eggTypeLimit()>=1 && t.grid.eggTypeLimit()<=20 && t.hatchPeriodTicks<=5000000,"Fossil grid configuration");
        for(auto cell:t.grid.cells) { const auto type=cell&255;check((type<=20 || type==50 || type==51) && ((cell>>9)&15)<=10,"Fossil cell"); }
    }
    template<class A> static void visit(A& a, FossilMotion& t) {
        a(t.mode_,t.fallSpeed_,t.fallSpeedUp_,t.impulse_,t.remainingShift_);
        check(unsigned(t.mode_)<=1 && t.fallSpeed_>=0 && t.fallSpeedUp_>=0 && std::abs(t.impulse_)<=1000 &&
            t.remainingShift_>=0 && t.remainingShift_<=10000,"Fossil motion");
    }
    template<class A> static void visit(A& a, FossilEggQueue& t) {
        a(t.excluded_,t.previous_,t.pendingBonus_);
        check(t.excluded_>=-1 && t.excluded_<=20 && t.previous_>=-1 && t.previous_<=20 &&
            (t.pendingBonus_<=10 || t.pendingBonus_==20),"Fossil next charge");
    }
    template<class A> static void visit(A& a, FossilScore& t) {
        a(t.difficulty_,t.comboIndex_,t.bestCombo_,t.rank_,t.total_,t.tutorial_,t.rankChanged_,t.completionBonusGiven_,t.awards_);
        check(t.difficulty_>=1 && t.difficulty_<=3 && t.comboIndex_>=-1 && t.comboIndex_<=7 && t.bestCombo_>=0 &&
            t.bestCombo_<=8 && t.rank_>=0 && t.rank_<20 && !t.tutorial_,"Fossil score");
    }
    template<class A> static void visit(A& a, FossilRuntime::PendingRound& t) { a(t.config,t.mask); }
    template<class A> static void visit(A& a, FossilRuntime& t) {
        a(t.random_,t.field_,t.motion_,t.queue_,t.shots_,t.scoring_,t.scorePopups_,t.comboAnnouncements_,t.tank_,t.kroney_,t.kroneyEvents_,
            t.hatchMarks_,t.bonuses_,t.phase_,t.paused_,t.ready_,t.collected_,t.museumRequested_,t.museumRequestPending_,t.museumActive_,
            t.collectionBonusAwarded_,t.fragmentStarted_,t.targetWidth_,t.grindLoopDesired_,t.pendingRound_,t.roundGeneration_,
            t.rawFossilPoints_,t.completionBonusScore_,t.fossilsAssembled_,t.fragmentOrdinal_,t.ticks_,t.gameTime_,t.nextSceneOrder_,
            t.babiesHatched_,t.rewardsIssued_,t.cachedBottom_,t.angle_,t.aimX_,t.aimY_,t.recoilX_,t.recoilY_,t.bonusMask_,t.dangerTicks_,t.flashTicks_,t.gameOverAlpha_,t.flash_,
            t.collectionAlpha_,t.collectionTicks_,t.pulseAlpha_,t.titleAlpha_,t.promptAlpha_,t.pulseStep_,t.titleDelay_,t.titleFossil_,t.titlePart_,
            t.pointAwards_,t.impacts_,t.crushed_,t.falling_,t.debris_,t.shells_,t.explosions_,t.fallingDynamites_);
        if(a.version>=13) { a(t.chargeSwap_,t.bombFlash_,t.pendingSwap_); }
        else { check(!t.chargeSwap_.active_ && !t.chargeSwap_.pending_ && !t.chargeSwap_.offset_ &&
            !t.bombFlash_ && !t.pendingSwap_ && !t.shots_.chargeOffset_,"Fossil charge controllers need version 2"); }
        check(!t.tutorial_ && !t.campaignComplete_ && t.phase_==FossilRuntime::Phase::Playing,"Lost, finished or Tutorial Fossil");
        check(t.angle_>=0 && t.angle_<360 && t.targetWidth_>=57 && t.targetWidth_<=490 &&
            t.motion_.mode_==t.field_.config.mode && t.flashTicks_<=25 && (t.bonusMask_&~127u)==0 &&
            std::abs(std::int64_t(t.cachedBottom_))<=10000 && std::abs(std::int64_t(t.recoilX_))<=10000 &&
            std::abs(std::int64_t(t.recoilY_))<=10000,"Fossil geometry");
        check(t.collectionAlpha_<=255 && t.collectionTicks_<=400 && t.pulseAlpha_<=255 && t.titleAlpha_<=255 && t.promptAlpha_<=255 &&
            (t.pulseStep_==2 || t.pulseStep_==-2) && t.titleDelay_>=0 && t.titleDelay_<=500 && t.gameOverAlpha_==0 &&
            t.fossilsAssembled_<=14 && t.fragmentOrdinal_>=1 && t.fragmentOrdinal_<=45 &&
            t.titleFossil_>=1 && t.titleFossil_<=15 && t.titlePart_>=1 && t.titlePart_<=3 &&
            (t.completionBonusScore_==0 || t.completionBonusScore_==10000) &&
            t.scoring_.completionBonusGiven_==(t.completionBonusScore_==10000),"Fossil clocks and counters");
        check(!t.pendingRound_ || (t.pendingRound_->config.mode==t.field_.config.mode && t.targetWidth_==t.pendingRound_->config.width),"Fossil pending round");
        for(auto caption:t.comboAnnouncements_) { check(caption<=7,"Fossil combo announcement"); }
    }
    template<class A> static void visit(A& a, FossilMuseumCollection& t) {
        a(t.firstFossil,t.currentFossil,t.currentPart,t.collectedMasks,t.page);
        check(t.firstFossil>=1 && t.firstFossil<=15 && t.currentFossil>=t.firstFossil && t.currentFossil<=15 &&
            t.currentPart>=1 && t.currentPart<=3 && t.page>=0 && t.page<=100000 && t.collectedMasks[0]==0,"Fossil campaign collection");
        for(auto mask:t.collectedMasks) { check(mask<=7,"Fossil collected channel mask"); }
    }
    template<class A> static void visit(A& a, std::pair<int,unsigned>& t) { a(t.first,t.second); }
    template<class A> static void visit(A& a, FossilMuseumState::Rex& t) {
        a(t.delay,t.crackTicks,t.pieces,t.frame,t.complete);
        check(t.delay>=0 && t.delay<=100 && t.crackTicks>=0 && t.crackTicks<=160 && t.pieces>=0 && t.pieces<=4 &&
            t.frame>=0 && double(t.frame)<=18.99 && (!t.complete || t.pieces==0),"Fossil Rex state");
    }
    template<class A> static void visit(A& a, FossilMuseumState& t) {
        a(t.scroll,t.y,t.alpha,t.glowAlpha,t.wait,t.reveal,t.closeDisabled,t.closeRequest,t.rexStartRequest,
            t.completionBonusRequest,t.label,t.rex,t.clock);
        check(t.scroll>=0 && t.scroll<=100000 && t.y>=0 && t.y<=480 && t.alpha>=0 && t.alpha<=255 &&
            t.glowAlpha>=0 && t.glowAlpha<=255 && t.wait>=0 && t.wait<=64 && unsigned(t.label)<=4,"Fossil Museum state");
    }
    template<class A> static void visit(A& a, FossilCampaignState& t) {
        a(t.collection,t.pendingMaskCommit,t.savedPage,t.firstMusicStarted,t.museum,t.closePending);
        check(t.savedPage>=0 && t.savedPage<=100000 && (t.museum?t.collection.page==t.museum->scroll:t.collection.page==t.savedPage),"Fossil saved Museum page");
        check(!t.closePending || t.museum,"Fossil pending Museum close");
        check(!t.pendingMaskCommit || (t.pendingMaskCommit->first>=1 && t.pendingMaskCommit->first<=15 &&
            (t.pendingMaskCommit->second==1 || t.pendingMaskCommit->second==3 || t.pendingMaskCommit->second==7)),"Fossil pending mask commit");
    }
    static void validateCampaign(const FossilRuntime& game,const FossilCampaignState& state) {
        const auto& config=game.pendingRound_?game.pendingRound_->config:game.field_.config;
        check(state.collection.currentFossil==config.fossil && state.collection.currentPart==config.part,"Fossil campaign cursor identity");
        check(bool(state.pendingMaskCommit)==bool(game.pendingRound_),"Fossil pending campaign identity");
        if(state.pendingMaskCommit) { check(state.pendingMaskCommit->first==game.field_.config.fossil &&
            state.pendingMaskCommit->second==((1u<<game.field_.config.part)-1u),"Fossil selected image commit"); }
        check(game.museumActive_==bool(state.museum),"Fossil Museum ownership identity");
        if(state.museum && state.museum->reveal) { check(game.collected_,"Fossil automatic Museum without collection"); }
        if(state.museum && state.museum->rex) { check(state.collection.currentFossil==15 && state.collection.currentPart==3 &&
            state.museum->reveal,"Fossil Rex outside terminal automatic Museum"); }
    }
    template<class A> static void visit(A& a, FossilSnapshot& t) {
        a(t.mode,t.state,t.description,t.thumbnail);
        check(t.stateVersion>=1 && t.stateVersion<=2 && t.mode>=0 && t.mode<=1,"Fossil snapshot version or mode");
        check(t.description.size()<=19,"Save description length");
        if(t.thumbnail) { check(t.thumbnail->width==60 && t.thumbnail->height==60 && t.thumbnail->pixels.size()==3600,"Save thumbnail"); }
    }
    template<class A> static void visit(A& a, StompedSet& t) { a(t.resource,t.name,t.difficultyEntries,t.difficultyMask,t.thumbnail,t.bodyOffset); }
    template<class A> static void visit(A& a, StompedRound& t) { a(t.fileOffset,t.targetWidth,t.horizontalOffset,t.intervalParameter,t.parameter,t.title,t.eggSequence,t.extraSequence,t.grid); }
    template<class A> static void visit(A& a, StompedLevels& t) { a(t.header,t.rounds); }
    static const StompedLevels& levels(const StompedBoardPreview& board) { return board.levels_; }
    static int difficulty(const StompedBoardPreview& board) { return board.scoring_.difficulty_; }
    static void finish(StompedBoardPreview& board) {
        board.newGameRequested_ = board.optionsRequested_ = board.exitRequested_ = false;
        board.saveRequested_ = false;
        board.modalPaused_ = false; board.host_.setFocused(false); board.setModalPaused(false);
    }
};

namespace {
template<class T> T makeValue() { return T{}; }
template<> BombFlash makeValue() { return BombFlash(0u); }
template<> EggExplosion makeValue() { return EggExplosion(0,0); }
template<> EggShellFragment makeValue() { return EggShellFragment(0,0,1,0); }
template<> EggWhiteDrop makeValue() { return EggWhiteDrop(0,0,0); }
template<> EggYolk makeValue() { return EggYolk(0,0,0); }
template<> EggWowStar makeValue() { return EggWowStar(0,0,0,0,0); }
template<> EggHatchling makeValue() { return EggHatchling(0,0,0); }
template<> ScorePopup makeValue() { return ScorePopup(0,0,"",0,0); }
template<> FallingDynamite makeValue() { return FallingDynamite(0,0,0); }
template<> FallingEgg makeValue() { return FallingEgg({{0,0},1},StompedGrid{},490); }

struct WriteArchive {
    static constexpr bool reading=false;
    std::vector<std::uint8_t> bytes;
    unsigned version = 12;
    void word(std::uint64_t value, unsigned size = 8) { for (unsigned i = 0; i < size; ++i) { bytes.push_back(std::uint8_t(value>>(i*8))); } }
    template<class... T> void operator()(const T&... values) { (one(values),...); }
    void one(bool value) { word(value,1); }
    void one(std::uint8_t value) { word(value,1); }
    void one(float value) { check((std::isfinite)(value) && std::abs(value) <= 1e7f,"Float"); std::uint32_t raw; std::memcpy(&raw,&value,4); word(raw,4); }
    void one(const std::string& value) { check(value.size() <= 65536,"String size"); word(value.size()); bytes.insert(bytes.end(),value.begin(),value.end()); }
    template<class T, std::size_t N> void one(const std::array<T,N>& value) { for (const auto& item : value) { one(item); } }
    void one(const std::vector<std::uint8_t>& value) { check(value.size() <= 8*1024*1024,"Payload size"); word(value.size()); bytes.insert(bytes.end(),value.begin(),value.end()); }
    template<class T> void one(const std::vector<T>& value) { check(value.size() <= 200000,"List size"); word(value.size()); for (const auto& item : value) { one(item); } }
    template<class T> void one(const std::optional<T>& value) { one(bool(value)); if (value) { one(*value); } }
    template<class T> void one(const T& value) {
        if constexpr (std::is_enum_v<T>) { one(std::underlying_type_t<T>(value)); }
        else if constexpr (std::is_integral_v<T>) { word(std::uint64_t(value)); }
        else { StompedSnapshotCodec::visit(*this,const_cast<T&>(value)); } // The write visitor never mutates its arguments.
    }
};
struct ReadArchive {
    static constexpr bool reading=true;
    const std::vector<std::uint8_t>& bytes;
    std::size_t offset = 0;
    unsigned version = 12;
    std::uint64_t word(unsigned size = 8) {
        check(size <= bytes.size()-offset,"Truncated field"); std::uint64_t value = 0;
        for (unsigned i = 0; i < size; ++i) { value |= std::uint64_t(bytes[offset++])<<(i*8); } return value;
    }
    template<class... T> void operator()(T&... values) { (one(values),...); }
    void one(bool& value) { const auto raw = word(1); check(raw <= 1,"Boolean"); value = raw != 0; }
    void one(std::uint8_t& value) { value = std::uint8_t(word(1)); }
    void one(float& value) { auto raw = std::uint32_t(word(4)); std::memcpy(&value,&raw,4); check((std::isfinite)(value) && std::abs(value) <= 1e7f,"Float"); }
    void one(std::string& value) {
        const auto count = word(); check(count <= 65536 && count <= bytes.size()-offset,"String size");
        value.assign(bytes.begin()+offset,bytes.begin()+offset+std::size_t(count)); offset += std::size_t(count);
    }
    template<class T, std::size_t N> void one(std::array<T,N>& value) { for (auto& item : value) { one(item); } }
    void one(std::vector<std::uint8_t>& value) {
        const auto count = word(); check(count <= 8*1024*1024 && count <= bytes.size()-offset,"Payload size");
        value.assign(bytes.begin()+offset,bytes.begin()+offset+std::size_t(count)); offset += std::size_t(count);
    }
    template<class T> void one(std::vector<T>& value) {
        const auto count = word(); check(count <= 200000 && count <= bytes.size()-offset,"List size");
        value.clear(); value.reserve(std::size_t(count));
        for (std::size_t i = 0; i < count; ++i) { auto item = makeValue<T>(); one(item); value.push_back(std::move(item)); }
    }
    template<class T> void one(std::optional<T>& value) { bool present; one(present); if (present) { auto item = makeValue<T>(); one(item); value = std::move(item); } else { value.reset(); } }
    template<class T> void one(T& value) {
        if constexpr (std::is_enum_v<T>) { std::underlying_type_t<T> raw; one(raw); value = T(raw); }
        else if constexpr (std::is_integral_v<T>) {
            const auto raw = word();
            if constexpr (std::is_signed_v<T>) {
                const auto decoded = raw <= 0x7fffffffffffffffull ? std::int64_t(raw) : std::int64_t(raw-0x8000000000000000ull)+std::numeric_limits<std::int64_t>::min();
                check(decoded >= std::numeric_limits<T>::min() && decoded <= std::numeric_limits<T>::max(),"Signed integer range"); value = T(decoded);
            } else { check(raw <= std::numeric_limits<T>::max(),"Integer range"); value = T(raw); }
        } else { StompedSnapshotCodec::visit(*this,value); }
    }
};
void writeSaveBytes(const std::filesystem::path& path, WriteArchive& writer)
{
    check(!path.empty(),"Save path"); check(writer.bytes.size() < 8*1024*1024,"Save size"); writer.word(stamp(writer.bytes));
    if(!path.parent_path().empty()) { std::filesystem::create_directories(path.parent_path()); }
    auto temporary = path; temporary += ".tmp";
    try {
        { std::ofstream out(temporary,std::ios::binary|std::ios::trunc); out.write(reinterpret_cast<const char*>(writer.bytes.data()),std::streamsize(writer.bytes.size())); out.close(); check(bool(out),"Write failure"); }
#ifdef _WIN32
        if(!MoveFileExW(temporary.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)) {
            const auto code=GetLastError();
            throw std::runtime_error("Invalid game snapshot: Replace failure (Windows error "+std::to_string(code)+") for "+path.u8string());
        }
#else
        std::filesystem::rename(temporary,path);
#endif
    } catch (...) { std::error_code error; std::filesystem::remove(temporary,error); throw; }
}
std::vector<std::uint8_t> readSaveBytes(const std::filesystem::path& path,const char* magic)
{
    const auto size = std::filesystem::file_size(path); check(size >= 24 && size <= 8*1024*1024,"Save size");
    std::ifstream input(path,std::ios::binary); std::vector<std::uint8_t> bytes(std::size_t(size),0);
    check(bool(input.read(reinterpret_cast<char*>(bytes.data()),std::streamsize(size))),"Read failure");
    ReadArchive checksum{bytes,std::size_t(size)-8}; const auto stored = checksum.word(); bytes.resize(bytes.size()-8);
    check(stamp(bytes) == stored,"Integrity stamp");
    check(std::string(bytes.begin(),bytes.begin()+8) == magic,"File type");
    return bytes;
}
}

void StompedSnapshotCodec::importScene(StompedBoardPreview& b, const NativeSavedObject& object, bool latePopup)
{
    importScene(SceneTarget{b.nextSceneOrder_,b.falling_,b.fallingDynamites_,b.debris_,b.explosions_,b.shells_,b.popups_,b.bonuses_},object,latePopup);
}
void StompedSnapshotCodec::importScene(SceneTarget b, const NativeSavedObject& object, bool latePopup)
{
    const auto& f = object.fields;
    const float x = f.number(4), y = f.number(8);
    check(std::abs(x) <= 10000 && std::abs(y) <= 10000,"Native scene position");
    check(!latePopup || object.kind == 6,"Native non-popup object in the late text list");
    const auto order = latePopup ? 0 : b.nextSceneOrder_++;
    switch (object.kind) {
    case 1: {
        check(((f.integer(20) >= 1 && f.integer(20) <= 19) || (b.fossilSpecialTypes && (f.integer(20)==50 || f.integer(20)==51))) &&
            f.integer(24) >= 0 && f.integer(24) <= 10,"Native falling egg sprite");
        FallingEgg egg({{0,0},1},StompedGrid{},490);
        egg.x_ = x; egg.y_ = y; egg.velocity_ = f.number(28); egg.acceleration_ = f.number(32);
        egg.cell_ = unsigned(f.integer(20))|(unsigned(f.integer(24))<<9); egg.sceneOrder = order;
        b.falling_.push_back(egg); break;
    }
    case 2: {
        check(f.words.at(20) <= 1 && f.integer(24) >= 0 && f.integer(24) < (f.flag(20) ? 2 : 3),"Native yolk/dynamite frame");
        if (f.flag(20)) {
            EggYolk p(0,0,unsigned(f.integer(24))); p.x = x; p.y = y; p.vy = f.number(28); p.gravity = f.number(32); p.drawOrder = order;
            b.debris_.yolks.push_back(p);
        } else {
            FallingDynamite p(0,0,unsigned(f.integer(24))); p.x = x; p.y = y; p.vy = f.number(28); p.gravity = f.number(32); p.drawOrder = order;
            b.fallingDynamites_.push_back(p);
        }
        break;
    }
    case 3: {
        EggWhiteDrop p(0,0,0); p.x = x; p.y = y; p.vx = f.number(20); p.vy = f.number(24); p.drawOrder = order;
        b.debris_.whites.push_back(p); break;
    }
    case 4: {
        const float phase = f.number(20), speed = f.number(24);
        check(phase >= 0 && phase < 15 && speed >= 0 && speed <= 1,"Native explosion animation");
        EggExplosion p(0,0); p.x = x; p.y = y; p.phase = phase; p.speed = speed; p.large = f.flag(28); p.drawOrder = order;
        b.explosions_.push_back(p); break;
    }
    case 5: {
        check(f.integer(20) >= 1 && f.integer(20) <= 20 && f.integer(24) >= 0 && f.integer(24) < 4,"Native shell frame");
        EggShellFragment p(0,0,unsigned(f.integer(20)),unsigned(f.integer(24)));
        p.x = x; p.y = y; p.vx = f.number(28); p.vy = f.number(32); p.gravity = f.number(36); p.drawOrder = order;
        b.shells_.push_back(p); break;
    }
    case 6: {
        const auto& text = f.strings.at(16);
        check(f.integer(20) == std::int64_t(text.size()) && f.integer(28) >= 0 && f.integer(28) <= 25 &&
            f.integer(32) > 0 && f.integer(32) <= 100000 && f.number(36) >= 0 && f.number(36) <= 100,"Native score text");
        ScorePopup p(0,0,text,0,0); p.x = x; p.y = y; p.yellow = f.flag(24); p.blink = f.integer(28);
        p.remaining = f.integer(32); p.speed = f.number(36); if (!latePopup) { p.sceneOrder = order; }
        b.popups_.push_back(std::move(p)); break;
    }
    case 7: {
        check(f.integer(20) >= 0 && f.integer(20) < 3 && f.integer(24) >= 0 && f.integer(24) <= 50,"Native hatchling frame/hold");
        EggHatchling p(0,0,unsigned(f.integer(20))); p.x = x; p.y = y; p.vy = f.number(28); p.gravity = f.number(32);
        p.hold = unsigned(f.integer(24)); p.drawOrder = order; b.debris_.hatchlings.push_back(p); break;
    }
    case 8: {
        check(f.integer(32) >= 1 && f.integer(32) <= 10 && f.integer(40) > 0 && f.integer(40) <= 20,"Native bonus icon type/ticks");
        f.number(16); f.number(20); // Stored destination; subsequent updates use the saved velocity.
        b.bonuses_.collections_.push_back({x,y,f.number(24),f.number(28),unsigned(f.integer(40)),unsigned(f.integer(32)),order}); break;
    }
    case 9: {
        check(f.integer(20) >= 0 && f.integer(20) < 5,"Native star frame");
        EggWowStar p(0,0,unsigned(f.integer(20)),0,0); p.x = x; p.y = y; p.vx = f.number(24); p.vy = f.number(28); p.drawOrder = order;
        b.debris_.stars.push_back(p); break;
    }
    default: throw std::runtime_error("Unsupported native scene object "+std::to_string(object.kind));
    }
}

void StompedSnapshotCodec::importNative(StompedBoardPreview& b, const NativeStompedSave& s)
{
    const auto& g = s.game;
    const auto& sling = s.sling;
    const auto& feeder = s.feeder;
    check(s.effects.size() <= 1024 && s.scene.size()+s.popups.size() <= 20000,"Native scene object count");
    const bool entering = g.flag(912), reloaded = g.flag(913), initial = g.flag(914), clearing = g.flag(1568);
    const bool lost = g.flag(304), gameOver = g.flag(305), results = g.flag(306);
    check(g.integer(124) == 0,"Native alternate mode is not supported yet");
    check((!gameOver || lost) && (!lost || (!entering && !clearing && g.flag(176))) &&
        g.integer(320) >= 0 && g.integer(320) <= 255 &&
        (!lost || (results ? g.integer(308) == 0 : g.integer(308) >= 1 && g.integer(308) <= 350)) &&
        (!results || (gameOver && g.integer(456) >= -480 && g.integer(456) <= 0)) &&
        (!gameOver || s.grid.originY == 496.f),"Native loss phase or result clock");
    check(!(entering && clearing) && (!initial || (entering && !reloaded)) && (entering || reloaded) &&
        (entering || clearing || g.flag(176)),"Native round phase flags");
    const auto carried = [](const std::optional<NativeSavedEgg>& egg) -> std::optional<CarriedEgg> {
        if (!egg) { return {}; }
        check(egg->type <= 19 && egg->bonus <= 10 && (std::isfinite)(egg->spark) && egg->spark >= 0 && egg->spark < 3 &&
            (std::isfinite)(egg->x) && (std::isfinite)(egg->y) && std::abs(egg->x) <= 10000 && std::abs(egg->y) <= 10000,"Native carried egg");
        return CarriedEgg{{egg->type,egg->bonus},egg->x,egg->y,egg->spark};
    };
    const auto loaded = carried(s.loaded), held = carried(s.held), thrown = carried(s.thrown), replacing = carried(s.replacing);
    const int swapOffset = sling.integer(2732);
    const bool swapping = sling.flag(2724);
    check((!swapping && !replacing && swapOffset == 0) ||
        (swapping && swapOffset >= 0 && swapOffset <= 56 && (replacing ? swapOffset <= 55 : swapOffset > 0)),"Native charge replacement phase");
    check(!replacing || replacing->spark == 0,"Native pending replacement spark");
    check(!thrown || feeder.number(24) == 4.f,"Native feeder horizontal velocity");
    check(g.integer(112) == 250 && g.integer(116) == 352 && g.integer(108) == g.integer(104)/2 &&
        sling.integer(2644) == 250+g.integer(344) && sling.integer(2648) == 432,"Native coordinate system");
    const auto nonnegative = [&](unsigned offset) -> unsigned {
        const auto value = g.integer(offset); check(value >= 0,"Native negative counter"); return unsigned(value);
    };
    const auto first = b.levels_.startingRound(g.integer(120));
    check(s.roundIndex >= first && s.roundIndex < b.levels_.rounds.size(),"Native round index");
    const auto number = nonnegative(1464);
    const auto relative = s.roundIndex-first;
    check(number > relative && (number-1-relative) % (b.levels_.rounds.size()-first) == 0,"Native round cycle");
    b.progress_.first_ = first; b.progress_.index_ = s.roundIndex;
    b.progress_.roundNumber_ = number; b.progress_.cycles_ = (number-1-relative)/(b.levels_.rounds.size()-first);
    b.progress_.fired_ = g.flag(364); // +1460 counts completed shots; +364 is set when firing.
    b.progress_.clearing_ = clearing; b.progress_.fade_ = nonnegative(1572); b.progress_.settlementTicks_ = nonnegative(1576);
    check(b.progress_.fade_ <= 255 && b.progress_.settlementTicks_ < 400 &&
        (clearing || b.progress_.settlementTicks_ == 0),"Native clearing clock");
    const auto& round = b.round();
    check(g.integer(916) == b.roundInterval() && s.sequence == round.eggSequence &&
        s.restartOffset == b.levels_.rounds[first].fileOffset && g.strings.at(1497) == round.title &&
        g.integer(900) == round.targetWidth && g.integer(904) == round.horizontalOffset,
        "Native round metadata differs from EGG");
    b.grid_ = s.grid; // The saved grid, including removed cells, flags and attachments.
    auto geometry = b.grid_;
    check(geometry.serializedTail[29] == unsigned(lost),"Native destructive grid flag");
    geometry.serializedTail[29] = 0; // Loss is restored into pressure_.phase_, not round resource mode.
    b.validateRound(StompedRound{0,g.integer(104),g.integer(344),g.integer(916),round.parameter,"",{}, {},geometry});
    check(b.grid_.eggTypeLimit() >= 1 && b.grid_.eggTypeLimit() <= 20,
        "Native egg type range");
    b.random_ = EggRandom(s.selectionSeed,s.selectionSeed);
    b.eggShake_ = EggShake(s.selectionSeed);
    // Native SAV stores attachment coordinates, not their animation state, and
    // 0x416150 reconstructs it. The app MT stream itself is not present in SAV.
    b.gridDynamites_.load(b.grid_.attachments,[&] { return b.random_.nextVisual(); });
    b.hatchMarks_.loaded(b.grid_); b.hatchMarks_.objects_.clear();
    for (const auto& f : s.marks) {
        b.hatchMarks_.objects_.push_back({{f.integer(4),f.integer(8)},f.integer(12)});
    }
    const auto tail = [&](unsigned offset) -> std::int32_t {
        std::uint32_t raw = 0;
        for (unsigned i = 0; i < 4; ++i) { raw |= std::uint32_t(b.grid_.serializedTail[offset+i])<<(8*i); }
        return std::int32_t(raw <= 0x7fffffffu ? std::int64_t(raw) : std::int64_t(raw)-0x100000000ll);
    };
    b.progress_.cachedBottom_ = tail(0);
    b.pressure_.reset(g.integer(916),b.grid_);
    b.pressure_.setImpulse(g.number(888));
    b.pressure_.remaining_ = g.integer(920); b.pressure_.meter_ = g.integer(1448); b.pressure_.meterTarget_ = g.integer(1452);
    b.pressure_.targetY_ = g.number(892); b.pressure_.descending_ = g.flag(896); b.pressure_.cachedBottom_ = tail(0);
    check(((entering && !reloaded) ? b.pressure_.remaining_ >= 0 && b.pressure_.remaining_ <= 1000000 :
        clearing ? b.pressure_.remaining_ > 0 && b.pressure_.remaining_ <= 100 : b.pressure_.remaining_ > 0 && b.pressure_.remaining_ <= b.pressure_.interval_) &&
        b.pressure_.meter_ >= -6402 && b.pressure_.meter_ <= 138 && b.pressure_.meterTarget_ >= -6402 && b.pressure_.meterTarget_ <= 138,
        "Native pressure counters");
    b.pressure_.phase_ = gameOver ? StompedPressure::Phase::GameOver : lost ? StompedPressure::Phase::Crushing : StompedPressure::Phase::Playing;
    b.pressure_.gameOverAlpha_ = nonnegative(320);
    b.recoilX_ = g.integer(312); b.recoilY_ = g.integer(316);
    b.mamaWarning_.ticks_ = nonnegative(1444);
    b.arrival_.width_ = g.integer(104); b.arrival_.offset_ = g.integer(344);
    b.arrival_.targetWidth_ = g.integer(900); b.arrival_.targetOffset_ = g.integer(904);
    b.arrival_.settle_ = g.integer(908); b.arrival_.titleAlpha_ = nonnegative(1548); b.arrival_.hold_ = nonnegative(1552);
    b.arrival_.titleDelay_ = 500; // 0x40F6B0 explicitly resets the unsaved title clock.
    b.arrival_.clearedAlpha_ = nonnegative(1572); b.arrival_.active_ = entering; b.arrival_.reloaded_ = reloaded;
    b.arrival_.initialSnap_ = initial;
    check(b.arrival_.titleAlpha_ <= 255 && b.arrival_.hold_ <= 10 && b.arrival_.settle_ >= -1000000 && b.arrival_.settle_ <= 49,"Native arrival clock");
    check(!entering || g.flag(176) == b.arrival_.gameTimeActive(),"Native noncanonical entry time flag");
    b.queue_.reset(round); b.queue_.types_ = s.sequence;
    b.queue_.position_ = nonnegative(1436); b.queue_.lastScripted_ = nonnegative(1440);
    b.queue_.excluded_ = g.integer(348); b.queue_.previous_ = g.integer(352);
    b.queue_.pendingBonus_ = nonnegative(264);
    // +1180 (bonus script) is omitted by native serialization. Recover it only
    // from the exact embedded EGG; no random selection is consumed here.
    b.queue_.bonuses_ = round.extraSequence;
    b.scoring_.total_ = nonnegative(568); b.scoring_.comboIndex_ = g.integer(332);
    b.scoring_.bestCombo_ = g.integer(464); b.scoring_.awards_.clear();
    b.scoring_.clearing_ = clearing; b.scoring_.bonusGiven_ = clearing && b.progress_.settlementTicks_ >= 200;
    b.scoreTag_ = g.words.at(576); b.gameTime_ = nonnegative(460); b.babiesHatched_ = nonnegative(468);
    b.angle_ = sling.integer(20); b.mouseX_ = sling.integer(2636); b.mouseY_ = sling.integer(2640);
    b.loaded_.reset(); b.loadedSpark_ = 0;
    if (loaded) {
        b.loaded_ = EggFlight::launch(250+b.horizontalOffset(),b.angle_,loaded->egg.type,loaded->egg.bonus);
        b.loaded_->placeLoaded(loaded->x,loaded->y); b.loadedSpark_ = loaded->spark;
    }
    b.chargeFlash_.reset();
    if (s.flash) {
        const auto& f = *s.flash;
        check(loaded && !swapping && !lost && f.integer(24) >= 0 && f.integer(24) <= 19,
            "Native charge flash requires a loaded charge and an ordinary phase");
        b.chargeFlash_ = StompedBoardPreview::ChargeFlash{f.integer(12),f.integer(20),unsigned(f.integer(24)),f.flag(16)};
        // 0x405590 constructs 0x407E00 before reading the blink fields. This
        // clears the loaded type/bonus even if the serialized phase was an egg.
        b.loaded_->type_ = b.loaded_->bonus_ = 0;
    }
    b.pendingSwap_ = replacing ? std::optional<QueuedEgg>{replacing->egg} : std::nullopt;
    b.chargeSwap_.offset_ = swapOffset; b.chargeSwap_.active_ = swapping; b.chargeSwap_.pending_ = bool(replacing);
    b.launcher_.angle_ = b.angle_; b.launcher_.handX_ = sling.integer(32); b.launcher_.handY_ = sling.integer(36);
    b.launcher_.vertical_ = swapOffset; b.launcher_.recoilX_ = sling.number(40); b.launcher_.recoilY_ = sling.number(44);
    b.launcher_.following_ = false;
    b.aimGuide_.extension_ = sling.integer(2656); b.aimGuide_.terminalOffset_ = sling.integer(2664);
    b.aimGuide_.red_ = unsigned(sling.integer(2668)); b.aimGuide_.cyan_ = unsigned(sling.integer(2672));
    b.feeder_.held_ = held; b.feeder_.thrown_ = thrown; b.feeder_.hidden_ = feeder.number(16); b.feeder_.bob_ = feeder.number(12);
    b.feeder_.phase_ = unsigned(feeder.integer(20)); b.feeder_.throwVy_ = feeder.number(28);
    b.feeder_.blocked_ = false; b.feeder_.invalid_ = feeder.flag(58); b.feeder_.selectPending_ = feeder.flag(57);
    b.feeder_.specialAlert_ = feeder.flag(48);
    b.feeder_.alertTicks_ = feeder.integer(52); b.feeder_.alertVisible_ = feeder.flag(56);
    check(b.feeder_.phase_ < 360,"Native feeder phase");
    b.bonuses_ = TimedBonuses{}; b.bonuses_.angle_ = nonnegative(296); b.bonuses_.nextOffset_ = nonnegative(292);
    b.bonuses_.mask_ = nonnegative(300);
    check(b.bonuses_.angle_ < 360 && b.bonuses_.nextOffset_ < 360 && (b.bonuses_.mask_&~127u) == 0,"Native bonus clocks/mask");
    for (const auto& f : s.effects) {
        const int type = f.integer(16); const float radius = f.number(28);
        check(type >= 1 && type <= 10 && f.words.at(40) == (1u<<(type-1)) && f.integer(8) >= 0 && f.integer(8) < 360 &&
            f.integer(20) >= 0 && f.integer(20) <= 6000 && f.integer(24) == (type >= 8 ? 20 : 500) &&
            radius >= 0 && radius <= 45 && radius == std::floor(radius) && f.integer(36) >= 0 && f.integer(36) <= 15,
            "Native active bonus fields");
        b.bonuses_.effects_.push_back({f.integer(20),f.integer(36),unsigned(radius),unsigned(f.integer(8)),f.flag(32),unsigned(type)});
    }
    b.flights_.clear(); b.nextFlightId_ = 0; b.bandFlight_.reset(); b.resolution_ = {};
    check(s.flights.size() <= 1024,"Native projectile count");
    for (const auto& f : s.flights) {
        check(f.integer(4) >= 0 && f.integer(4) <= 19 && f.integer(8) >= 0 && f.integer(8) <= 10 &&
            !f.flag(44) && f.words.at(32) <= 1,"Native projectile type, bonus or preview flag");
        const float vx = f.number(36), vy = f.number(40), length = vx*vx+vy*vy, spark = f.number(12);
        check(std::abs(vx) <= 1.00001f && vy >= -1.00001f && vy <= 0.00001f && length >= .99f && length <= 1.01f &&
            spark >= 0 && spark < 3,"Native projectile velocity or spark");
        auto egg = EggFlight::launch(250+b.horizontalOffset(),b.angle_,unsigned(f.integer(4)),unsigned(f.integer(8)));
        egg.placeLoaded(f.number(24),f.number(28)); egg.vx_ = vx; egg.vy_ = vy;
        // SAV has no lifetime counter. +48/+52 are only assigned on impact,
        // when the original removes the projectile; pre-impact bytes are ignored.
        b.flights_.push_back({egg,spark,b.nextFlightId_++,f.flag(32)});
    }
    b.falling_.clear(); b.fallingDynamites_.clear(); b.explosions_.clear(); b.shells_.clear();
    b.debris_ = {}; b.popups_.clear(); b.nextSceneOrder_ = 1;
    for (const auto& object : s.scene) { importScene(b,object,false); }
    for (const auto& object : s.popups) { importScene(b,object,true); }
    b.tank_ = Tank{}; b.paused_ = b.transitionFailed_ = false; b.endScreen_ = results;
    if (lost) { *b.announcements_ = {}; }
    finish(b);
}

NativeStompedSave StompedSnapshotCodec::exportNative(const StompedBoardPreview& b)
{
    check(!b.transitionFailed_,"SAV export does not support a failed transition");
    check(!b.chargeFlash_ || (b.loaded_ && !b.chargeSwap_.active_ && !b.pressure_.lost()),
        "Native charge flash requires a loaded charge without replacement or loss");
    check(!b.feeder_.blocked_,"SAV export does not support a blocked egg selection");
    check(b.flights_.size() <= 1024 && b.chargeSwap_.pending_ == bool(b.pendingSwap_),"Native projectile or replacement state");
    check(b.bonuses_.effects_.size() <= 1024,"Native active bonus count");
    const auto signedCounter = [](std::uint64_t value) {
        check(value <= std::uint64_t(std::numeric_limits<std::int32_t>::max()),"Counter exceeds the original signed 32-bit range");
        return std::uint32_t(value);
    };
    const auto real = [](NativeSaveFields& fields, unsigned offset, float value) {
        check(std::isfinite(value),"Native export float"); std::uint32_t bits; std::memcpy(&bits,&value,4); fields.words[offset] = bits;
    };
    NativeStompedSave s; s.mode = "Stomped Puzzle"; s.roundIndex = b.progress_.index_; s.globalFlag = b.progress_.fired_;
    auto& g = s.game;
    for (unsigned offset : {576u,568u,120u,124u,100u,104u,108u,112u,116u,176u,177u,260u,264u,292u,296u,300u,
        304u,305u,306u,308u,312u,316u,320u,332u,344u,348u,352u,456u,460u,464u,468u,364u,256u,448u,452u,128u,
        888u,892u,896u,900u,904u,908u,912u,913u,914u,916u,920u,1436u,1440u,1444u,1448u,1452u,1456u,1460u,
        1464u,1468u,1472u,1548u,1552u,1568u,1572u,1576u}) { g.words[offset] = 0; }
    g.words[576] = b.scoreTag_; g.words[568] = signedCounter(b.scoring_.total_); g.words[120] = b.scoring_.difficulty_;
    g.words[104] = b.arrival_.width_; g.words[108] = b.arrival_.width_/2; g.words[112] = 250; g.words[116] = 352;
    g.words[176] = b.arrival_.gameTimeActive() && !b.progress_.clearing_; g.words[177] = 1;
    g.words[128] = b.progress_.clearing_ || b.arrival_.inputBlocked(); g.words[260] = std::uint32_t(int(b.grid_.originY)); g.words[256] = 1;
    g.words[264] = b.queue_.pendingBonus_; g.words[292] = b.bonuses_.nextOffset_; g.words[296] = b.bonuses_.angle_;
    g.words[300] = b.bonuses_.mask_;
    g.words[304] = b.pressure_.lost(); g.words[305] = b.pressure_.phase_ == StompedPressure::Phase::GameOver;
    g.words[306] = b.endScreen_; g.words[320] = b.pressure_.gameOverAlpha_;
    g.words[312] = std::uint32_t(b.recoilX_); g.words[316] = std::uint32_t(b.recoilY_);
    g.words[308] = 350; g.words[332] = std::uint32_t(b.scoring_.comboIndex_); g.words[344] = std::uint32_t(b.arrival_.offset_);
    g.words[348] = std::uint32_t(b.queue_.excluded_); g.words[352] = std::uint32_t(b.queue_.previous_); g.words[456] = std::uint32_t(-480);
    g.words[460] = signedCounter(b.gameTime_); g.words[464] = b.scoring_.bestCombo_; g.words[468] = signedCounter(b.babiesHatched_);
    g.words[364] = b.progress_.fired_; g.strings[476] = "STOMPED PUZZLE HIGH SCORES";
    real(g,888,b.pressure_.impulse_); real(g,892,b.pressure_.targetY_);
    g.words[900] = b.round().targetWidth; g.words[904] = std::uint32_t(b.round().horizontalOffset);
    g.words[896] = b.pressure_.descending_;
    g.words[908] = std::uint32_t(b.arrival_.settle_); g.words[912] = b.arrival_.active_;
    g.words[913] = !b.arrival_.active_ || b.arrival_.reloaded_; g.words[914] = b.arrival_.initialSnap_;
    g.words[916] = b.pressure_.interval_; g.words[920] = b.pressure_.remaining_;
    s.sequence = b.queue_.types_; g.words[1436] = std::uint32_t(b.queue_.position_); g.words[1440] = std::uint32_t(b.queue_.lastScripted_);
    g.words[1444] = b.mamaWarning_.ticks_; g.words[1448] = std::uint32_t(b.pressure_.meter_); g.words[1452] = std::uint32_t(b.pressure_.meterTarget_);
    auto grid = b.grid_; grid.serializedTail[29] = 0; // Counting copy, including destructive loss grids.
    const auto count = StompedProgress::countOrdinaryEggs(grid,b.boardWidth());
    // Recount on a copy: empty and pre-reload grids may trim lastRow during
    // counting. The saved geometry must retain the actual current lastRow.
    g.words[1456] = count;
    // +1460 has no gameplay readers in Stomped; its unused completed-shot
    // statistic is reset, rather than inferred from the bounded script cursor.
    g.words[1464] = signedCounter(b.progress_.roundNumber_);
    auto caption = b.roundCaptionTemplate_; const auto marker = caption.find("%d");
    check(marker != std::string::npos,"Native round caption template"); caption.replace(marker,2,std::to_string(b.progress_.roundNumber_));
    g.strings[1476] = caption; g.strings[1497] = b.round().title;
    g.words[1548] = b.arrival_.titleAlpha_; g.words[1552] = b.arrival_.hold_;
    g.words[1568] = b.progress_.clearing_;
    g.words[1572] = b.progress_.clearing_ ? b.progress_.fade_ : b.arrival_.clearedAlpha_;
    g.words[1576] = b.progress_.clearing_ ? b.progress_.settlementTicks_ : 0;
    s.grid = b.grid_; s.grid.attachments.clear();
    for (const auto& attachment : b.gridDynamites_.objects_) { if (attachment.alive) { s.grid.attachments.push_back(attachment.cell); } }
    const auto tail = [&](unsigned offset, std::uint32_t value) {
        for (unsigned i = 0; i < 4; ++i) { s.grid.serializedTail[offset+i] = std::uint8_t(value>>(8*i)); }
    };
    tail(0,std::uint32_t(b.progress_.clearing_ ? b.progress_.cachedBottom_ : b.pressure_.cachedBottom_));
    tail(4,count); tail(12,b.pressure_.dangerTicks_);
    tail(24,GridHatchMarks::period(b.round().parameter)); // Native Grid Update divides by this runtime-derived period.
    s.grid.serializedTail[16] = b.pressure_.flash_; tail(17,b.pressure_.flashTicks_);
    s.grid.serializedTail[22] = 0; s.grid.serializedTail[29] = b.pressure_.lost();
    for (const auto& mark : b.hatchMarks_.objects_) {
        NativeSaveFields f; f.words = {{4,std::uint32_t(mark.cell.column)},{8,std::uint32_t(mark.cell.row)},{12,std::uint32_t(mark.remaining)}};
        s.marks.push_back(std::move(f));
    }
    auto& sling = s.sling;
    for (unsigned i = 20; i < 136; i += 4) { sling.words[i] = 0; }
    for (unsigned i = 2636; i <= 2672; i += 4) { sling.words[i] = 0; }
    sling.words[20] = b.angle_; sling.words[32] = b.launcher_.handX_; sling.words[36] = b.launcher_.handY_;
    real(sling,40,b.launcher_.recoilX_); real(sling,44,b.launcher_.recoilY_);
    sling.words[2636] = b.mouseX_; sling.words[2640] = b.mouseY_; sling.words[2644] = 250+b.arrival_.offset_; sling.words[2648] = 432;
    sling.words[2652] = 24; sling.words[2656] = b.aimGuide_.extension_; sling.words[2664] = b.aimGuide_.terminalOffset_;
    sling.words[2668] = b.aimGuide_.red_; sling.words[2672] = b.aimGuide_.cyan_;
    sling.words[2724] = b.chargeSwap_.active_; sling.words[2732] = b.chargeSwap_.offset_;
    if (b.loaded_) { s.loaded = NativeSavedEgg{b.loaded_->type_,b.loaded_->bonus_,b.loadedSpark_,b.loaded_->x_,b.loaded_->y_}; }
    if (b.pendingSwap_) { s.replacing = NativeSavedEgg{b.pendingSwap_->type,b.pendingSwap_->bonus,0,0,0}; }
    const auto carried = [](const std::optional<CarriedEgg>& egg) -> std::optional<NativeSavedEgg> {
        if (!egg) { return {}; }
        return NativeSavedEgg{egg->egg.type,egg->egg.bonus,egg->spark,egg->x,egg->y};
    };
    s.held = carried(b.feeder_.held_); s.thrown = carried(b.feeder_.thrown_);
    auto& feeder = s.feeder;
    real(feeder,12,b.feeder_.bob_); real(feeder,16,b.feeder_.hidden_); feeder.words[20] = b.feeder_.phase_;
    real(feeder,24,4.f); real(feeder,28,b.feeder_.throwVy_); feeder.words[40] = 0; feeder.words[44] = 1000;
    feeder.words[48] = b.feeder_.specialAlert_; feeder.words[52] = std::uint32_t(b.feeder_.alertTicks_);
    feeder.words[56] = b.feeder_.alertVisible_; feeder.words[57] = b.feeder_.selectPending_; feeder.words[58] = b.feeder_.invalid_;
    for (const auto& flight : b.flights_) {
        check(flight.egg.state_ == EggFlight::State::Flying,"Native export requires an unresolved projectile");
        NativeSaveFields f;
        f.words = {{4,flight.egg.type_},{8,flight.egg.bonus_},{32,flight.foreground},{44,0},{48,std::uint32_t(-1)},{52,std::uint32_t(-1)}};
        real(f,12,flight.spark); real(f,24,flight.egg.x_); real(f,28,flight.egg.y_);
        real(f,36,flight.egg.vx_); real(f,40,flight.egg.vy_);
        s.flights.push_back(std::move(f));
    }
    for (const auto& effect : b.bonuses_.effects_) {
        NativeSaveFields f;
        f.words = {{8,effect.offset},{12,b.bonuses_.angle_},{16,effect.type},{20,std::uint32_t(effect.remaining)},
            {24,effect.type >= 8 ? 20u : 500u},{32,effect.visible},{36,std::uint32_t(effect.blinkTicks)},{40,1u<<(effect.type-1)}};
        real(f,28,float(effect.radius)); s.effects.push_back(std::move(f));
    }
    // The native scene is one ordered list. Port models keep separate typed
    // vectors; restore their shared insertion order before writing the SAV.
    std::vector<std::pair<std::uint64_t,NativeSavedObject>> scene;
    const auto object = [&](unsigned kind, float x, float y) {
        NativeSavedObject o; o.kind = kind; real(o.fields,4,x); real(o.fields,8,y); return o;
    };
    for (const auto& egg : b.falling_) {
        check(bool(egg.sceneOrder),"SAV export requires ordered falling eggs (DSV 3 or newer)");
        auto o = object(1,egg.x_,egg.y_); auto& f = o.fields;
        f.words[20] = egg.cell_&255u; f.words[24] = (egg.cell_>>9)&15u;
        check(f.words[20] >= 1 && f.words[20] <= 19,"Native falling egg sprite");
        real(f,28,egg.velocity_); real(f,32,egg.acceleration_); scene.emplace_back(*egg.sceneOrder,std::move(o));
    }
    const auto dropping = [&](const auto& particles, bool yolk) {
        for (const auto& p : particles) {
            auto o = object(2,p.x,p.y); auto& f = o.fields; f.words[20] = yolk; f.words[24] = p.frame;
            real(f,28,p.vy); real(f,32,p.gravity); scene.emplace_back(p.drawOrder,std::move(o));
        }
    };
    dropping(b.fallingDynamites_,false); dropping(b.debris_.yolks,true);
    for (const auto& p : b.debris_.whites) {
        auto o = object(3,p.x,p.y); real(o.fields,20,p.vx); real(o.fields,24,p.vy); scene.emplace_back(p.drawOrder,std::move(o));
    }
    for (const auto& p : b.explosions_) {
        auto o = object(4,p.x,p.y); real(o.fields,20,p.phase); real(o.fields,24,p.speed); o.fields.words[28] = p.large;
        scene.emplace_back(p.drawOrder,std::move(o));
    }
    for (const auto& p : b.shells_) {
        auto o = object(5,p.x,p.y); auto& f = o.fields; f.words[20] = p.type; f.words[24] = p.quadrant;
        real(f,28,p.vx); real(f,32,p.vy); real(f,36,p.gravity); scene.emplace_back(p.drawOrder,std::move(o));
    }
    for (const auto& p : b.popups_) {
        auto o = object(6,p.x,p.y); auto& f = o.fields; f.strings[16] = p.text; f.words[20] = std::uint32_t(p.text.size());
        f.words[24] = p.yellow; f.words[28] = std::uint32_t(p.blink); f.words[32] = std::uint32_t(p.remaining); real(f,36,p.speed);
        if (p.sceneOrder) { scene.emplace_back(*p.sceneOrder,std::move(o)); }
        else { s.popups.push_back(std::move(o)); }
    }
    for (const auto& p : b.debris_.hatchlings) {
        auto o = object(7,p.x,p.y); auto& f = o.fields; f.words[20] = p.frame; f.words[24] = p.hold;
        real(f,28,p.vy); real(f,32,p.gravity); scene.emplace_back(p.drawOrder,std::move(o));
    }
    for (const auto& p : b.bonuses_.collections_) {
        auto o = object(8,p.x,p.y); auto& f = o.fields;
        // Destination is not retained by the port and is unused after loading;
        // write the standard collection target. Saved velocity drives updates.
        real(f,16,float(250+b.boardWidth()/2)); real(f,20,190.f); real(f,24,p.vx); real(f,28,p.vy);
        f.words[32] = p.type; f.words[40] = p.ticks; scene.emplace_back(p.drawOrder,std::move(o));
    }
    for (const auto& p : b.debris_.stars) {
        auto o = object(9,p.x,p.y); auto& f = o.fields; f.words[20] = p.frame; real(f,24,p.vx); real(f,28,p.vy);
        scene.emplace_back(p.drawOrder,std::move(o));
    }
    check(scene.size()+s.popups.size() <= 20000,"Native scene object count");
    std::sort(scene.begin(),scene.end(),[](const auto& a, const auto& c) { return a.first < c.first; });
    std::uint64_t previousOrder = 0;
    for (auto& entry : scene) {
        check(entry.first > previousOrder,"SAV export requires unique scene order (DSV 3 or newer)");
        previousOrder = entry.first; s.scene.push_back(std::move(entry.second));
    }
    if (b.chargeFlash_) {
        const auto& flash = *b.chargeFlash_; NativeSaveFields f;
        f.words = {{12,std::uint32_t(flash.remaining)},{16,flash.bomb},{20,std::uint32_t(flash.toggleTicks)},{24,flash.originalType}};
        s.flash = std::move(f);
    }
    s.caption.words = {{12,0},{16,0},{28,0},{20,0},{24,1}};
    return s;
}

namespace {
void validateStompedSource(const StompedBoardPreview& board, const ImageLoader& resources, const std::string& resource, int difficulty)
{
    check(StompedSnapshotCodec::difficulty(board) == difficulty,"Difficulty metadata");
    WriteArchive actualLevels, expectedLevels;
    actualLevels.one(StompedSnapshotCodec::levels(board)); expectedLevels.one(StompedLevels::load(resources,resource));
    check(actualLevels.bytes == expectedLevels.bytes,"The EGG data changed during play");
}
}

NativeStompedSave captureNativeStomped(const StompedBoardPreview& board, const ImageLoader& resources,
    const std::string& resource, int difficulty, const std::string& description, const Image& thumbnail, std::uint32_t reloadSeed,
    std::optional<NativeSavePresentation> presentation)
{
    validateStompedSource(board,resources,resource,difficulty);
    WriteArchive validation; validation.one(board); // Read-only validation; native SAV also represents loss.
    auto save = StompedSnapshotCodec::exportNative(board);
    const bool lost = save.game.flag(304), over = save.game.flag(305), results = save.game.flag(306);
    check(!lost || (!save.game.flag(912) && !save.game.flag(1568) && save.game.flag(176)),"Native loss phase flags");
    check(!results || over,"Native results require Game Over");
    check(over == presentation.has_value(),"Game Over export requires explicit presentation context; other phases must omit it");
    if (presentation) {
        const auto& p = *presentation;
        check(save.grid.originY == 496.f,"Native Game Over requires grid Y 496");
        check(results == p.resultOffset.has_value(),"Native results panel and offset disagree");
        check(results ? p.gameOverTicks == 350 : p.gameOverTicks < 350,"Native Game Over elapsed clock");
        check(!p.resultOffset || (*p.resultOffset >= -480 && *p.resultOffset <= 0),"Native results panel position");
        save.game.words[308] = results ? 0u : 350-p.gameOverTicks;
        if (p.resultOffset) { save.game.words[456] = std::uint32_t(*p.resultOffset); }
    }
    save.description = description; save.thumbnail = thumbnail; save.selectionSeed = reloadSeed;
    save.embedded = resources.readBinary(resource,16*1024*1024); save.levels = StompedLevels::parse(save.embedded,"export.egg");
    save.restartOffset = std::uint32_t(save.levels.rounds[save.levels.startingRound(difficulty)].fileOffset);
    save.nextRoundOffset = std::uint32_t(save.game.flag(912) && !save.game.flag(913) ? save.levels.rounds[save.roundIndex].gridFileOffset :
        save.roundIndex+1 < save.levels.rounds.size() ? save.levels.rounds[save.roundIndex+1].fileOffset : save.embedded.size()-1);
    NativeStompedSave::parse(save.encode()); // Check the completed wire image before any file is opened.
    return save;
}

ImportedStompedGame importNativeStomped(SDL_Renderer* renderer, Uint32 windowId,
    const ImageLoader& resources, const NativeStompedSave& save)
{
    std::string resource;
    for (const auto& name : resources.namesWithExtension(".egg")) {
        if (resources.readBinary(name,32*1024*1024) == save.embedded) { resource = name; break; }
    }
    check(!resource.empty(),"Native save requires its matching EGG resource");
    const int difficulty = save.game.integer(120);
    auto board = std::make_unique<StompedBoardPreview>(renderer,windowId,resources,StompedLevels::load(resources,resource),difficulty,0);
    StompedSnapshotCodec::importNative(*board,save);
    WriteArchive validation; validation.one(*board);
    return {resource,difficulty,std::move(board),save.game.flag(305) ? 350u-unsigned(save.game.integer(308)) : 0u,
        save.game.flag(306) ? std::optional<int>{save.game.integer(456)} : std::nullopt};
}

StompedSnapshot captureStomped(const StompedBoardPreview& board, const ImageLoader& resources, const std::string& resource, int difficulty, unsigned stateVersion)
{
    check(stateVersion >= 1 && stateVersion <= 12,"Unsupported version");
    check(!board.pressure().lost(),"Finished game");
    validateStompedSource(board,resources,resource,difficulty);
    WriteArchive writer; writer.version = stateVersion; writer.one(board);
    return {resource,difficulty,stamp(resources.readBinary(resource,32*1024*1024)),std::move(writer.bytes),stateVersion,{}, {}};
}
std::unique_ptr<StompedBoardPreview> restoreStomped(SDL_Renderer* renderer, Uint32 windowId, const ImageLoader& resources, const StompedSnapshot& snapshot)
{
    check(snapshot.difficulty >= 1 && snapshot.difficulty <= 3,"Difficulty");
    check(snapshot.stateVersion >= 1 && snapshot.stateVersion <= 12,"Unsupported version");
    check(stamp(resources.readBinary(snapshot.resource,32*1024*1024)) == snapshot.resourceStamp,"The EGG data changed");
    auto board = std::make_unique<StompedBoardPreview>(renderer,windowId,resources,StompedLevels::load(resources,snapshot.resource),snapshot.difficulty,0);
    ReadArchive reader{snapshot.state,0,snapshot.stateVersion}; reader.one(*board); check(reader.offset == snapshot.state.size(),"Trailing simulation data");
    check(!board->pressure().lost() && StompedSnapshotCodec::difficulty(*board) == snapshot.difficulty,"Finished game or difficulty metadata");
    StompedSnapshotCodec::finish(*board); return board;
}
void saveStomped(const std::filesystem::path& path, const StompedSnapshot& snapshot)
{
    check(!path.empty(),"Save path");
    WriteArchive writer; writer.bytes = {'D','Y','N','S','T','P','0','1'}; writer.word(snapshot.stateVersion); writer.version = snapshot.stateVersion; writer.one(snapshot);
    writeSaveBytes(path,writer);
}
StompedSnapshot readStomped(const std::filesystem::path& path)
{
    auto bytes = readSaveBytes(path,"DYNSTP01");
    ReadArchive reader{bytes,8}; const auto version = reader.word(); check(version >= 1 && version <= 12,"Unsupported version");
    StompedSnapshot snapshot; snapshot.stateVersion = unsigned(version); reader.version = unsigned(version); reader.one(snapshot);
    check(reader.offset == bytes.size(),"Trailing save data"); return snapshot;
}

void StompedSnapshotCodec::importNative(TimeTrialRuntime& b,const NativeTimeTrialSave& save)
{
    const auto& s=save.common;const auto& g=s.game;const auto& sling=s.sling;const auto& feeder=s.feeder;
    check(s.mode == "Time Trial" && g.integer(124) == 3 && g.integer(120) == b.field_.difficulty,"Native Time Trial mode");
    check(!g.flag(304) && !g.flag(305) && !g.flag(306),"Finished native Time Trial");
    check(g.integer(104) == 416 && g.integer(108) == 208 && g.integer(112) == 250 && g.integer(116) == 250 &&
        g.integer(344) == 0 && sling.integer(2644) == 250 && sling.integer(2648) == 432,"Native Time Trial coordinates");
    check(g.flag(177) && !g.flag(128) && !s.replacing && !s.flash && !sling.flag(2724) && sling.integer(2732) == 0,
        "Unsupported native Time Trial input or charge replacement");
    check(s.effects.empty() && s.popups.empty() && g.integer(300) == 0,"Unsupported native Time Trial bonus or popup");
    check(s.flights.size() <= 1024 && s.scene.size() <= 20000 && s.marks.size() <= 1500,"Native object count");
    check(g.flag(176) == g.flag(364),"Native Time Trial start flags");
    const auto nonnegative=[&](unsigned offset) { const auto value=g.integer(offset);check(value>=0,"Native negative counter");return unsigned(value); };
    b.field_.grid=s.grid;b.motion_.target_=g.integer(260);b.motion_.ready_=g.flag(256);
    // Native SAV reseeds selection. It omits app MT; use the same explicit
    // fallback-seed policy as Stomped, then reconstruct attachment animations.
    b.random_=EggRandom(s.selectionSeed,s.selectionSeed);
    b.field_.dynamites.load(s.grid.attachments,[&] { return b.random_.fallback(); });
    b.field_.hatchMarks.loaded(b.field_.grid);b.field_.hatchMarks.objects_.clear();
    for(const auto& f:s.marks) { b.field_.hatchMarks.objects_.push_back({{f.integer(4),f.integer(8)},f.integer(12)}); }
    const auto tail=[&](unsigned offset) { std::uint32_t raw=0;for(unsigned i=0;i<4;++i) { raw|=std::uint32_t(s.grid.serializedTail[offset+i])<<(i*8); }
        return std::int32_t(raw<=0x7fffffffu?std::int64_t(raw):std::int64_t(raw)-0x100000000ll); };
    b.cachedBottom_=tail(0);check(tail(4)>=0 && tail(12)>=0,"Native grid counters");b.ordinary_=unsigned(tail(4));b.dangerTicks_=unsigned(tail(12));
    b.gameTime_=nonnegative(460);check(g.integer(568) == -std::int64_t(b.gameTime_),"Native Time Trial timer");
    b.broken_=nonnegative(584);b.dropped_=nonnegative(588);b.maximumRows_=nonnegative(592);
    b.angle_=sling.integer(20);b.recoilY_=g.integer(316);b.aimX_=sling.integer(2636);b.aimY_=sling.integer(2640);
    b.promptAlpha_=unsigned(s.caption.integer(20));b.promptDirection_=s.caption.integer(24);
    b.shots_=EndlessShots(250);auto& shots=b.shots_;shots.started_=g.flag(176);shots.angle_=b.angle_;
    const auto carried=[](const std::optional<NativeSavedEgg>& egg)->std::optional<CarriedEgg> {
        if(!egg) { return {}; }check(egg->type <= 19 && egg->bonus == 0 && std::isfinite(egg->spark) && egg->spark >= 0 && egg->spark < 3 &&
            std::isfinite(egg->x) && std::isfinite(egg->y) && std::abs(egg->x)<=10000 && std::abs(egg->y)<=10000,"Native Time Trial carried egg");
        return CarriedEgg{{egg->type,egg->bonus},egg->x,egg->y,egg->spark};
    };
    if(const auto egg=carried(s.loaded)) { shots.loaded_=EggFlight::launch(250,b.angle_,egg->egg.type,egg->egg.bonus);
        shots.loaded_->placeLoaded(egg->x,egg->y);shots.loadedSpark_=egg->spark; }
    shots.feeder_.held_=carried(s.held);shots.feeder_.thrown_=carried(s.thrown);
    check(!s.thrown || feeder.number(24) == 4.f,"Native feeder horizontal velocity");
    auto& f=shots.feeder_;f.hidden_=feeder.number(16);f.bob_=feeder.number(12);f.phase_=unsigned(feeder.integer(20));f.throwVy_=feeder.number(28);
    f.blocked_=false;f.invalid_=feeder.flag(58);f.selectPending_=feeder.flag(57);f.specialAlert_=feeder.flag(48);
    f.alertTicks_=feeder.integer(52);f.alertVisible_=feeder.flag(56);check(f.phase_<360,"Native feeder phase");
    auto& launcher=shots.launcher_;launcher.angle_=b.angle_;launcher.handX_=sling.integer(32);launcher.handY_=sling.integer(36);
    launcher.vertical_=0;launcher.recoilX_=sling.number(40);launcher.recoilY_=sling.number(44);launcher.following_=false;
    for(const auto& flight:s.flights) {
        check(flight.integer(4)>=0 && flight.integer(4)<=19 && flight.integer(8)==0 && !flight.flag(44) && flight.words.at(32)<=1,"Native Time Trial flight");
        const auto vx=flight.number(36),vy=flight.number(40),length=vx*vx+vy*vy,spark=flight.number(12);
        check(std::abs(vx)<=1.00001f && vy>=-1.00001f && vy<=0.00001f && length>=.99f && length<=1.01f && spark>=0 && spark<3,"Native projectile velocity");
        auto egg=EggFlight::launch(250,b.angle_,unsigned(flight.integer(4)),0);egg.placeLoaded(flight.number(24),flight.number(28));egg.vx_=vx;egg.vy_=vy;
        shots.flights_.push_back({egg,flight.flag(32),shots.nextId_++,spark});
    }
    // Tank, the band-flight association and unsaved clocks receive fresh native
    // defaults. Neither pause336 nor application input capture is in a SAV.
    b.tank_=Tank{};b.ticks_=0;b.nextSceneOrder_=1;b.bonuses_=TimedBonuses{};
    b.bonuses_.angle_=nonnegative(296);b.bonuses_.nextOffset_=nonnegative(292);
    b.falling_.clear();b.fallingDynamites_.clear();b.debris_={};b.explosions_.clear();b.shells_.clear();
    std::vector<ScorePopup> popups;
    const SceneTarget target{b.nextSceneOrder_,b.falling_,b.fallingDynamites_,b.debris_,b.explosions_,b.shells_,popups,b.bonuses_};
    for(const auto& object:s.scene) { check(object.kind!=6 && object.kind!=8,"Unsupported native Time Trial score or bonus scene object");importScene(target,object,false); }
    b.paused_=false;b.gates_={};b.impacts_.clear();b.pointAwards_.clear();
}
RestoredTimeTrial importNativeTimeTrial(const NativeTimeTrialSave& save)
{
    const int difficulty=save.common.game.integer(120);check(difficulty>=1 && difficulty<=3,"Native Time Trial difficulty");
    RestoredTimeTrial result{std::make_unique<TimeTrialRuntime>(difficulty,save.common.selectionSeed),std::make_shared<ComboAnnouncements>(),save.common.game.integer(576)};
    StompedSnapshotCodec::importNative(*result.game,save);
    result.sidebarActor->enableBlink();result.sidebarActor->show(100);
    captureTimeTrial(*result.game,result.sidebarActor,result.scoreTag);return result;
}
TimeTrialSnapshot captureTimeTrial(const TimeTrialRuntime& game,
    const std::shared_ptr<ComboAnnouncements>& sidebarActor,std::int32_t scoreTag,unsigned stateVersion)
{
    check(bool(sidebarActor),"Missing Time Trial sidebar actor");
    check(stateVersion>=1&&stateVersion<=2,"Unsupported Time Trial version");
    WriteArchive writer;writer.version=stateVersion==1?11:12;writer(game,*sidebarActor,scoreTag);
    return {game.field().difficulty,std::move(writer.bytes),{}, {},stateVersion};
}
RestoredTimeTrial restoreTimeTrial(const TimeTrialSnapshot& snapshot)
{
    check(snapshot.difficulty >= 1 && snapshot.difficulty <= 3,"Time Trial difficulty");
    check(snapshot.stateVersion>=1&&snapshot.stateVersion<=2,"Unsupported Time Trial version");
    RestoredTimeTrial result{std::make_unique<TimeTrialRuntime>(snapshot.difficulty,0),std::make_shared<ComboAnnouncements>(),0};
    ReadArchive reader{snapshot.state,0,snapshot.stateVersion==1?11u:12u}; reader(*result.game,*result.sidebarActor,result.scoreTag);
    check(reader.offset == snapshot.state.size(),"Trailing simulation data");
    check(result.game->field().difficulty == snapshot.difficulty,"Time Trial difficulty metadata");
    return result;
}
void saveTimeTrial(const std::filesystem::path& path,const TimeTrialSnapshot& snapshot)
{
    // Validate the complete payload before touching an existing slot.
    restoreTimeTrial(snapshot);
    WriteArchive writer; writer.bytes = {'D','Y','N','T','T','R','0','1'}; writer.word(snapshot.stateVersion); writer.one(snapshot);
    writeSaveBytes(path,writer);
}
TimeTrialSnapshot readTimeTrial(const std::filesystem::path& path)
{
    auto bytes=readSaveBytes(path,"DYNTTR01"); ReadArchive reader{bytes,8};
    const auto version=reader.word();check(version>=1&&version<=2,"Unsupported Time Trial version");
    TimeTrialSnapshot snapshot;snapshot.stateVersion=unsigned(version);reader.one(snapshot);check(reader.offset == bytes.size(),"Trailing save data");
    restoreTimeTrial(snapshot); return snapshot;
}

EndlessSnapshot captureEndless(const EndlessRuntime& game,
    const std::shared_ptr<ComboAnnouncements>& sidebarActor,std::int32_t scoreTag)
{
    check(bool(sidebarActor),"Missing Endless sidebar actor");
    WriteArchive writer;writer(game,*sidebarActor,scoreTag);
    return {game.difficulty(),std::move(writer.bytes),{}, {},1};
}
RestoredEndless restoreEndless(const EndlessSnapshot& snapshot)
{
    check(snapshot.stateVersion == 1,"Unsupported Endless version");
    check(snapshot.difficulty >= 1 && snapshot.difficulty <= 3,"Endless difficulty");
    RestoredEndless result{std::make_unique<EndlessRuntime>(snapshot.difficulty,0),std::make_shared<ComboAnnouncements>(),0};
    ReadArchive reader{snapshot.state};reader(*result.game,*result.sidebarActor,result.scoreTag);
    check(reader.offset == snapshot.state.size(),"Trailing simulation data");
    check(result.game->difficulty() == snapshot.difficulty,"Endless difficulty metadata");
    return result;
}
void saveEndless(const std::filesystem::path& path,const EndlessSnapshot& snapshot)
{
    restoreEndless(snapshot);
    WriteArchive writer;writer.bytes={'D','Y','N','E','N','D','0','1'};writer.word(snapshot.stateVersion);writer.one(snapshot);
    writeSaveBytes(path,writer);
}
EndlessSnapshot readEndless(const std::filesystem::path& path)
{
    auto bytes=readSaveBytes(path,"DYNEND01");ReadArchive reader{bytes,8};
    check(reader.word() == 1,"Unsupported Endless version");
    EndlessSnapshot snapshot;reader.one(snapshot);check(reader.offset == bytes.size(),"Trailing save data");
    restoreEndless(snapshot);return snapshot;
}

FossilSnapshot captureFossil(const FossilRuntime& game,const std::shared_ptr<ComboAnnouncements>& actor,
    std::int32_t scoreTag,const FossilCampaignState& campaign,unsigned stateVersion)
{
    check(bool(actor),"Missing Fossil sidebar actor");
    check(stateVersion>=1 && stateVersion<=2,"Unsupported Fossil version");
    StompedSnapshotCodec::validateCampaign(game,campaign);
    WriteArchive writer;writer.version=stateVersion==1?12:13;writer(game,*actor,scoreTag,campaign);
    return {int(game.field().config.mode),std::move(writer.bytes),{},{},stateVersion};
}
RestoredFossil restoreFossil(const FossilSnapshot& snapshot)
{
    check(snapshot.stateVersion>=1 && snapshot.stateVersion<=2 && snapshot.mode>=0 && snapshot.mode<=1,"Fossil version or mode");
    check(snapshot.state.size()<=8*1024*1024,"Fossil simulation size");
    RestoredFossil result{std::make_unique<FossilRuntime>(initialFossilRound(FossilMode(snapshot.mode)),FossilFragmentMask{1,1,{255}},0),
        std::make_shared<ComboAnnouncements>(),0,{}};
    ReadArchive reader{snapshot.state,0,snapshot.stateVersion==1?12u:13u};reader(*result.game,*result.sidebarActor,result.scoreTag,result.campaign);
    check(reader.offset==snapshot.state.size(),"Trailing simulation data");
    check(int(result.game->field().config.mode)==snapshot.mode,"Fossil mode metadata");
    StompedSnapshotCodec::validateCampaign(*result.game,result.campaign);
    return result;
}
void saveFossil(const std::filesystem::path& path,const FossilSnapshot& snapshot)
{
    restoreFossil(snapshot);
    WriteArchive writer;writer.bytes={'D','Y','N','F','O','S','0','1'};writer.word(snapshot.stateVersion);writer.one(snapshot);
    writeSaveBytes(path,writer);
}
FossilSnapshot readFossil(const std::filesystem::path& path)
{
    auto bytes=readSaveBytes(path,"DYNFOS01");ReadArchive reader{bytes,8};const auto version=reader.word();check(version>=1 && version<=2,"Unsupported Fossil version");
    FossilSnapshot snapshot;snapshot.stateVersion=unsigned(version);reader.one(snapshot);check(reader.offset==bytes.size(),"Trailing save data");
    restoreFossil(snapshot);return snapshot;
}

void StompedSnapshotCodec::importNative(EndlessRuntime& b,const NativeEndlessSave& save)
{
    const auto& s=save.common;const auto& g=s.game;const auto& sling=s.sling;const auto& feeder=s.feeder;
    check(s.mode == "Endless Puzzle" && g.integer(124) == 1 && g.integer(120) == b.difficulty(),"Native Endless mode");
    const bool lost=g.flag(304);
    check(!g.flag(305) && !g.flag(306) && (!lost || g.flag(176)),"Finished native Endless");
    check(g.integer(104) >= 202 && g.integer(104) <= 437 && g.integer(108) == g.integer(104)/2 &&
        g.integer(112) == 250 && g.integer(116) == 352 && g.integer(344) == 0 &&
        sling.integer(2644) == 250 && sling.integer(2648) == 432,"Native Endless coordinates");
    check(g.flag(177) && !g.flag(128) && g.flag(176) == g.flag(364),"Unsupported native Endless input gates");
    check(s.flights.size() <= 1024 && s.scene.size()+s.popups.size() <= 20000 && s.marks.size() <= 1500 &&
        s.effects.size() <= 1024 && save.whirleys.size() <= 1024,"Native Endless object count");
    const auto nonnegative=[&](unsigned offset) { const auto value=g.integer(offset);check(value>=0,"Native negative counter");return unsigned(value); };
    b.field_.width=g.integer(104);b.field_.grid=s.grid;
    b.motion_.entryTarget_=g.integer(260);b.motion_.ready_=g.flag(256);b.motion_.impulse_=g.number(620);
    b.motion_.phase_=lost?EndlessMotion::Phase::Crushing:EndlessMotion::Phase::Playing;b.motion_.alpha_=0;
    check(s.grid.serializedTail[29] == unsigned(lost),"Native Endless destructive grid flag");
    // Native SAV omits app MT. Selection is reseeded from the saved token;
    // use that token for the explicit fallback stream, then preserve loader draws.
    b.random_=EggRandom(s.selectionSeed,s.selectionSeed);
    b.field_.dynamites.load(s.grid.attachments,[&] { return b.random_.fallback(); });
    b.field_.hatchMarks.loaded(b.field_.grid);b.field_.hatchMarks.objects_.clear();
    for(const auto& f:s.marks) { b.field_.hatchMarks.objects_.push_back({{f.integer(4),f.integer(8)},f.integer(12)}); }
    const auto tail=[&](unsigned offset) { std::uint32_t raw=0;for(unsigned i=0;i<4;++i) { raw|=std::uint32_t(s.grid.serializedTail[offset+i])<<(i*8); }
        return std::int32_t(raw<=0x7fffffffu?std::int64_t(raw):std::int64_t(raw)-0x100000000ll); };
    b.cachedBottom_=tail(0);check(tail(4)>=0 && tail(12)>=0 && tail(17)>=0 && tail(24)>=0,"Native Endless grid counters");
    b.dangerTicks_=unsigned(tail(12));b.flash_=s.grid.serializedTail[16]!=0;b.flashTicks_=unsigned(tail(17));
    b.field_.hatchPeriodTicks=unsigned(tail(24));b.queue_.excluded_=g.integer(348);b.queue_.pendingBonus_=nonnegative(264);
    b.field_.pendingBonus=b.queue_.pendingBonus_;
    b.scoring_.total_=g.words.at(568);b.scoring_.comboIndex_=g.integer(332);b.scoring_.bestCombo_=g.integer(464);
    b.scoring_.rank_=g.integer(448);b.scoring_.rankChanged_=false;b.scoring_.awards_.clear();
    b.gameTime_=nonnegative(460);b.babiesHatched_=nonnegative(468);b.whirleysShot_=nonnegative(624);b.whirleySpeedRank_=g.integer(612);
    b.angle_=sling.integer(20);b.recoilX_=g.integer(312);b.recoilY_=g.integer(316);b.aimX_=sling.integer(2636);b.aimY_=sling.integer(2640);
    b.shots_=EndlessShots(250);auto& shots=b.shots_;shots.started_=g.flag(176);shots.angle_=b.angle_;
    const auto carried=[](const std::optional<NativeSavedEgg>& egg)->std::optional<CarriedEgg> {
        if(!egg) { return {}; }check(egg->type <= 19 && egg->bonus <= 10 && std::isfinite(egg->spark) && egg->spark >= 0 && egg->spark < 3 &&
            std::isfinite(egg->x) && std::isfinite(egg->y) && std::abs(egg->x)<=10000 && std::abs(egg->y)<=10000,"Native Endless carried egg");
        return CarriedEgg{{egg->type,egg->bonus},egg->x,egg->y,egg->spark};
    };
    const auto loaded=carried(s.loaded),held=carried(s.held),thrown=carried(s.thrown),replacing=carried(s.replacing);
    const bool swapping=sling.flag(2724);const int offset=sling.integer(2732);
    check((!swapping && !replacing && offset == 0) ||
        (swapping && offset >= 0 && offset <= 56 && (replacing ? offset <= 55 : offset > 0)),"Native Endless replacement phase");
    check(!replacing || replacing->spark == 0,"Native pending replacement spark");
    if(loaded) { shots.loaded_=EggFlight::launch(250,b.angle_,loaded->egg.type,loaded->egg.bonus);
        shots.loaded_->placeLoaded(loaded->x,loaded->y);shots.loadedSpark_=loaded->spark; }
    shots.chargeOffset_=offset;b.chargeSwap_.offset_=offset;b.chargeSwap_.active_=swapping;b.chargeSwap_.pending_=bool(replacing);
    b.pendingSwap_=replacing?std::optional<QueuedEgg>{replacing->egg}:std::nullopt;
    shots.feeder_.held_=held;shots.feeder_.thrown_=thrown;check(!thrown || feeder.number(24) == 4.f,"Native feeder horizontal velocity");
    auto& f=shots.feeder_;f.hidden_=feeder.number(16);f.bob_=feeder.number(12);f.phase_=unsigned(feeder.integer(20));f.throwVy_=feeder.number(28);
    f.blocked_=false;f.invalid_=feeder.flag(58);f.selectPending_=feeder.flag(57);f.specialAlert_=feeder.flag(48);
    f.alertTicks_=feeder.integer(52);f.alertVisible_=feeder.flag(56);check(f.phase_<360,"Native feeder phase");
    auto& launcher=shots.launcher_;launcher.angle_=b.angle_;launcher.handX_=sling.integer(32);launcher.handY_=sling.integer(36);
    launcher.vertical_=offset;launcher.recoilX_=sling.number(40);launcher.recoilY_=sling.number(44);launcher.following_=false;
    for(const auto& flight:s.flights) {
        check(flight.integer(4)>=0 && flight.integer(4)<=19 && flight.integer(8)>=0 && flight.integer(8)<=10 &&
            !flight.flag(44) && flight.words.at(32)<=1,"Native Endless flight");
        const auto vx=flight.number(36),vy=flight.number(40),length=vx*vx+vy*vy,spark=flight.number(12);
        check(std::abs(vx)<=1.00001f && vy>=-1.00001f && vy<=0.00001f && length>=.99f && length<=1.01f && spark>=0 && spark<3,"Native projectile velocity");
        auto egg=EggFlight::launch(250,b.angle_,unsigned(flight.integer(4)),unsigned(flight.integer(8)));egg.placeLoaded(flight.number(24),flight.number(28));egg.vx_=vx;egg.vy_=vy;
        shots.flights_.push_back({egg,flight.flag(32),shots.nextId_++,spark});
    }
    b.bombFlash_.reset();
    if(s.flash) { const auto& flash=*s.flash;
        check(loaded && flash.integer(24)>=0 && flash.integer(24)<=19,"Native Endless flash requires loaded charge");
        b.bombFlash_.emplace(BombFlash::State{flash.integer(12),flash.flag(16),flash.integer(20),unsigned(flash.integer(24))});
        // 0x405590 constructs the controller before reading its blink phase.
        shots.transformLoaded(0,0);
    }
    b.tank_=Tank{};b.ticks_=0;b.nextSceneOrder_=1;b.bonuses_=TimedBonuses{};
    b.bonuses_.angle_=nonnegative(296);b.bonuses_.nextOffset_=nonnegative(292);b.bonuses_.mask_=nonnegative(300);b.bonusMask_=b.bonuses_.mask_;
    check(b.bonuses_.angle_<360 && b.bonuses_.nextOffset_<360 && (b.bonusMask_&~127u)==0,"Native Endless bonus clocks/mask");
    for(const auto& effect:s.effects) { const int type=effect.integer(16);const float radius=effect.number(28);
        check(type>=1 && type<=10 && effect.words.at(40)==(1u<<(type-1)) && effect.integer(8)>=0 && effect.integer(8)<360 &&
            effect.integer(24)==(type>=8?20:500) && radius>=0 && radius<=65 && radius==std::floor(radius) &&
            effect.integer(36)>=0 && effect.integer(36)<=15,"Native Endless active bonus");
        b.bonuses_.effects_.push_back({effect.integer(20),effect.integer(36),unsigned(radius),unsigned(effect.integer(8)),effect.flag(32),unsigned(type)});
    }
    b.falling_.clear();b.fallingDynamites_.clear();b.debris_={};b.explosions_.clear();b.shells_.clear();b.scorePopups_.clear();
    const SceneTarget target{b.nextSceneOrder_,b.falling_,b.fallingDynamites_,b.debris_,b.explosions_,b.shells_,b.scorePopups_,b.bonuses_};
    for(const auto& object:s.scene) { importScene(target,object,false); }for(const auto& object:s.popups) { importScene(target,object,true); }
    const auto& k=save.kroney;auto& kroney=b.kroney_;
    kroney.frame_=k.number(12);kroney.bodyY_=k.number(16);kroney.sandFraction_=k.number(20);kroney.remaining_=k.number(24);
    kroney.alarmCountdown_=k.number(28);kroney.duration_=k.number(32);kroney.phase_=Kroney::Phase(k.integer(36));
    kroney.alertVisible_=k.flag(40);kroney.initialFlip_=k.flag(41);kroney.secondAlarm_=k.flag(42);kroney.alternateAlarm43_=k.flag(43);
    kroney.soundLoopDesired_=false;b.field_.kroneySeconds=kroney.duration_;
    const auto& d=save.descent;auto& descent=b.field_.descent;
    check(d.integer(16)==100 && d.integer(24)==100,"Unsupported native Endless descent thresholds");
    descent.upperThreshold_=d.integer(12);descent.cooldown_=d.integer(20);descent.rate_=d.number(28);descent.minimum_=d.number(32);
    b.whirleys_.clear();
    for(const auto& bird:save.whirleys) {
        check(bird.integer(56)==8 && bird.integer(48)>=0 && bird.integer(48)<=2,"Native Whirley collision kind/phase");
        // 0x40D21B constructs using CURRENT game speed/palette, then
        // 0x442150 overwrites all saved fields. Only its app MT draws survive.
        b.random_.fallback();b.random_.fallback();if(b.whirleySpeedRank_!=0) { b.random_.fallback(); }
        Whirley value;value.eggType_=unsigned(bird.integer(44));
        value.x_=bird.number(16);value.y_=bird.number(20);value.vx_=bird.number(24);value.vy_=bird.number(28);
        value.maximumX_=bird.number(32);value.maximumY_=bird.number(36);value.phase_=Whirley::Phase(bird.integer(48));value.frame_=bird.number(52);
        value.bounds_={bird.integer(60),bird.integer(64),bird.integer(68),bird.integer(72)};
        value.shotPending_=(bird.words.at(76)&255)!=0;value.boundsValid_=true;value.alive_=true;b.whirleys_.push_back(value);
    }
    // Native omits Tank/sidebar controllers, application width phase, pause336,
    // input capture, app MT, draw clocks and completed-shot identifiers.
    b.paused_=false;b.widthPhase_=false;b.gates_={};b.impacts_.clear();b.crushed_.clear();b.pointAwards_.clear();b.whirleyAwards_.clear();
}
RestoredEndless importNativeEndless(const NativeEndlessSave& save)
{
    const int difficulty=save.common.game.integer(120);check(difficulty>=1 && difficulty<=3,"Native Endless difficulty");
    RestoredEndless result{std::make_unique<EndlessRuntime>(difficulty,save.common.selectionSeed),std::make_shared<ComboAnnouncements>(),save.common.game.integer(576)};
    StompedSnapshotCodec::importNative(*result.game,save);result.sidebarActor->enableBlink();result.sidebarActor->show(100);
    captureEndless(*result.game,result.sidebarActor,result.scoreTag);return result;
}

void StompedSnapshotCodec::importNative(FossilRuntime& b,const NativeFossilSave& save,FossilCampaignState& campaign,
    const std::function<FossilFragmentMask(const FossilRoundConfig&)>& maskFactory,
    const std::function<FossilMuseumState::Label(const std::string&)>& labelResolver)
{
    const auto& s=save.common;const auto& g=s.game;const auto& sling=s.sling;const auto& feeder=s.feeder;
    check(s.mode=="Fossil Puzzle" && g.integer(124)==2 && g.integer(120)>=1 && g.integer(120)<=3,"Native Fossil mode");
    check(!g.flag(304) && !g.flag(305) && !g.flag(306),"Lost or finished native Fossil");
    check(g.integer(104)>=57 && g.integer(104)<=490 && g.integer(108)==g.integer(104)/2 && g.integer(112)==250 &&
        g.integer(116)==352 && g.integer(344)==0 && g.integer(260)==0 && sling.integer(2644)==250 && sling.integer(2648)==432,"Native Fossil coordinates or entrance target");
    check(g.flag(177),"Unsupported native Fossil initialization gate");
    check(s.flights.size()<=1024 && s.scene.size()+s.popups.size()<=20000 && s.marks.size()<=1500 && s.effects.size()<=1024,
        "Native Fossil object count");
    const auto nonnegative=[&](unsigned offset) { const auto v=g.integer(offset);check(v>=0,"Native negative Fossil counter");return unsigned(v); };
    const auto config=fossilRound(g.flag(796)?FossilMode::Panic:FossilMode::Strategic,g.integer(592),g.integer(596));
    b.field_.config=config;b.field_.config.width=g.integer(104);b.field_.grid=s.grid;b.targetWidth_=g.integer(668);
    b.motion_.mode_=config.mode;b.motion_.fallSpeed_=g.number(800);b.motion_.fallSpeedUp_=g.number(804);
    b.motion_.impulse_=g.number(584);b.motion_.remainingShift_=g.integer(616);
    b.random_=EggRandom(s.selectionSeed,s.selectionSeed);
    b.field_.dynamites.load(s.grid.attachments,[&] { return b.random_.fallback(); });
    b.hatchMarks_.loaded(b.field_.grid);b.hatchMarks_.objects_.clear();
    for(const auto& f:s.marks) { b.hatchMarks_.objects_.push_back({{f.integer(4),f.integer(8)},f.integer(12)}); }
    const auto tail=[&](unsigned offset) { std::uint32_t raw=0;for(unsigned i=0;i<4;++i) { raw|=std::uint32_t(s.grid.serializedTail[offset+i])<<(i*8); }
        return std::int32_t(raw<=0x7fffffffu?std::int64_t(raw):std::int64_t(raw)-0x100000000ll); };
    b.cachedBottom_=tail(0);check(tail(4)>=0 && tail(12)>=0 && tail(24)>=0 && !s.grid.serializedTail[29],"Native Fossil grid counters");
    b.dangerTicks_=unsigned(tail(12));b.flash_=s.grid.serializedTail[16]!=0;
    const auto warningClock=tail(17);
    check((warningClock>=0 && warningClock<=25)||(!b.dangerTicks_&&!b.flash_),"Native active Fossil warning clock");
    // Both supplied saves carry dormant, uninitialized468C bits. No Draw uses
    // the blink while4684==0, and a new danger interval resets468C at417615.
    // Preserve the raw grid bytes, projecting only this inert model clock.
    b.flashTicks_=warningClock>=0 && warningClock<=25?unsigned(warningClock):0u;b.field_.hatchPeriodTicks=unsigned(tail(24));
    b.queue_.excluded_=g.integer(348);b.queue_.previous_=g.integer(352);b.queue_.pendingBonus_=nonnegative(264);
    b.scoring_=FossilScore(g.integer(120));b.scoring_.total_=g.words.at(568);b.scoring_.comboIndex_=g.integer(332);
    b.scoring_.bestCombo_=g.integer(464);b.scoring_.rank_=g.integer(448);b.scoring_.rankChanged_=g.flag(452);b.scoring_.awards_.clear();
    b.gameTime_=nonnegative(460);b.babiesHatched_=nonnegative(468);b.fossilsAssembled_=nonnegative(792);b.fragmentOrdinal_=nonnegative(700);
    b.angle_=sling.integer(20);b.aimX_=sling.integer(2636);b.aimY_=sling.integer(2640);b.recoilX_=g.integer(312);b.recoilY_=g.integer(316);
    b.ready_=g.flag(256);b.fragmentStarted_=g.flag(364);b.collected_=g.flag(624);b.collectionAlpha_=nonnegative(628);b.collectionTicks_=nonnegative(632);
    b.promptAlpha_=nonnegative(612);b.titleAlpha_=0;b.titleDelay_=500;b.pulseAlpha_=128;b.pulseStep_=2;
    b.titleFossil_=1;b.titlePart_=1;
    b.collectionBonusAwarded_=b.collected_ && b.collectionTicks_>=200;
    const auto prior=b.fragmentOrdinal_?b.fragmentOrdinal_-1:0;
    b.rawFossilPoints_=(prior/3)*400+(prior%3)*100+(b.collectionBonusAwarded_&&!g.flag(664)?(config.part==3?200u:100u):0u);
    b.pendingRound_.reset();
    if(g.flag(664)) {
        check(b.targetWidth_==config.width,"Unsupported native Fossil transition target width");
        b.pendingRound_=FossilRuntime::PendingRound{config,maskFactory(config)};
        // 0x40AC39 normalizes selected600/604 to CURRENT cursor/cumulative
        // channels before deferred setup; it intentionally loses pre-load identity.
        campaign.pendingMaskCommit={{config.fossil,(1u<<config.part)-1u}};
    }
    b.shots_=EndlessShots(250);auto& shots=b.shots_;shots.started_=g.flag(176);shots.angle_=b.angle_;
    const auto carried=[](const std::optional<NativeSavedEgg>& egg)->std::optional<CarriedEgg> {
        if(!egg) { return {}; }check(egg->type<=19 && egg->bonus<=10 && std::isfinite(egg->spark) && egg->spark>=0 && egg->spark<3 &&
            std::isfinite(egg->x) && std::isfinite(egg->y) && std::abs(egg->x)<=10000 && std::abs(egg->y)<=10000,"Native Fossil carried egg");
        return CarriedEgg{{egg->type,egg->bonus},egg->x,egg->y,egg->spark};
    };
    const auto loaded=carried(s.loaded),replacing=carried(s.replacing);
    const bool swapping=sling.flag(2724);const int offset=sling.integer(2732);
    check((!swapping && !replacing && offset==0) ||
        (swapping && offset>=0 && offset<=56 && (replacing?offset<=55:offset>0)),"Native Fossil replacement phase");
    check(!replacing || replacing->spark==0,"Native Fossil pending replacement spark");
    if(loaded) { shots.loaded_=EggFlight::launch(250,b.angle_,loaded->egg.type,loaded->egg.bonus);
        shots.loaded_->placeLoaded(loaded->x,loaded->y);shots.loadedSpark_=loaded->spark; }
    shots.chargeOffset_=offset;b.chargeSwap_.offset_=offset;b.chargeSwap_.active_=swapping;b.chargeSwap_.pending_=bool(replacing);
    b.pendingSwap_=replacing?std::optional<QueuedEgg>{replacing->egg}:std::nullopt;
    shots.feeder_.held_=carried(s.held);shots.feeder_.thrown_=carried(s.thrown);check(!s.thrown || feeder.number(24)==4.f,"Native feeder horizontal velocity");
    auto& f=shots.feeder_;f.hidden_=feeder.number(16);f.bob_=feeder.number(12);f.phase_=unsigned(feeder.integer(20));f.throwVy_=feeder.number(28);
    f.blocked_=false;f.invalid_=feeder.flag(58);f.selectPending_=feeder.flag(57);f.specialAlert_=feeder.flag(48);
    f.alertTicks_=feeder.integer(52);f.alertVisible_=feeder.flag(56);check(f.phase_<360,"Native feeder phase");
    auto& launcher=shots.launcher_;launcher.angle_=b.angle_;launcher.handX_=sling.integer(32);launcher.handY_=sling.integer(36);
    launcher.vertical_=offset;launcher.recoilX_=sling.number(40);launcher.recoilY_=sling.number(44);launcher.following_=false;
    for(const auto& flight:s.flights) {
        check(flight.integer(4)>=0 && flight.integer(4)<=19 && flight.integer(8)>=0 && flight.integer(8)<=10 &&
            !flight.flag(44) && flight.words.at(32)<=1,"Native Fossil flight");
        const auto vx=flight.number(36),vy=flight.number(40),length=vx*vx+vy*vy,spark=flight.number(12);
        check(std::abs(vx)<=1.00001f && vy>=-1.00001f && vy<=0.00001f && length>=.99f && length<=1.01f && spark>=0 && spark<3,"Native projectile velocity");
        auto egg=EggFlight::launch(250,b.angle_,unsigned(flight.integer(4)),unsigned(flight.integer(8)));
        egg.placeLoaded(flight.number(24),flight.number(28));egg.vx_=vx;egg.vy_=vy;
        shots.flights_.push_back({egg,flight.flag(32),shots.nextId_++,spark});
    }
    b.bombFlash_.reset();
    if(s.flash) { const auto& flash=*s.flash;
        check(loaded && flash.integer(24)>=0 && flash.integer(24)<=19,"Native Fossil flash requires loaded charge");
        b.bombFlash_.emplace(BombFlash::State{flash.integer(12),flash.flag(16),flash.integer(20),unsigned(flash.integer(24))});
        // Shared405590 invokes407E00 BEFORE reading the saved blink phase.
        // The adopted loaded charge is therefore bomb0/bonus0 immediately.
        shots.transformLoaded(0,0);
    }
    b.tank_=Tank{};b.ticks_=0;b.nextSceneOrder_=1;b.bonuses_=TimedBonuses{};
    b.bonuses_.angle_=nonnegative(296);b.bonuses_.nextOffset_=nonnegative(292);b.bonuses_.mask_=nonnegative(300);b.bonusMask_=b.bonuses_.mask_;
    check(b.bonuses_.angle_<360 && b.bonuses_.nextOffset_<360 && (b.bonusMask_&~127u)==0,"Native Fossil bonus clocks/mask");
    for(const auto& effect:s.effects) { const int type=effect.integer(16);const float radius=effect.number(28);
        check(type>=1 && type<=10 && effect.words.at(40)==(1u<<(type-1)) && effect.integer(8)>=0 && effect.integer(8)<360 &&
            effect.integer(24)==(type>=8?20:500) && radius>=0 && radius<=65 && radius==std::floor(radius) &&
            effect.integer(36)>=0 && effect.integer(36)<=15,"Native Fossil active bonus");
        b.bonuses_.effects_.push_back({effect.integer(20),effect.integer(36),unsigned(radius),unsigned(effect.integer(8)),effect.flag(32),unsigned(type)});
    }
    b.falling_.clear();b.fallingDynamites_.clear();b.debris_={};b.explosions_.clear();b.shells_.clear();b.scorePopups_.clear();
    const SceneTarget target{b.nextSceneOrder_,b.falling_,b.fallingDynamites_,b.debris_,b.explosions_,b.shells_,b.scorePopups_,b.bonuses_,true};
    for(const auto& object:s.scene) { importScene(target,object,false); }for(const auto& object:s.popups) { importScene(target,object,true); }
    const auto& k=save.kroney;auto& kroney=b.kroney_;
    kroney.frame_=k.number(12);kroney.bodyY_=k.number(16);kroney.sandFraction_=k.number(20);kroney.remaining_=k.number(24);
    kroney.alarmCountdown_=k.number(28);kroney.duration_=k.number(32);kroney.phase_=Kroney::Phase(k.integer(36));
    kroney.alertVisible_=k.flag(40);kroney.initialFlip_=k.flag(41);kroney.secondAlarm_=k.flag(42);kroney.alternateAlarm43_=k.flag(43);kroney.soundLoopDesired_=false;
    b.phase_=FossilRuntime::Phase::Playing;b.paused_=false;b.gates_={};b.grindLoopDesired_=false;
    b.museumActive_=bool(save.museum);b.museumRequested_=save.museum && save.museum->fields.flag(28);b.museumRequestPending_=false;
    b.impacts_.clear();b.crushed_.clear();b.pointAwards_.clear();b.comboAnnouncements_.clear();
    auto& c=campaign.collection;c.firstFossil=g.integer(588);c.currentFossil=config.fossil;c.currentPart=config.part;
    for(int id=c.firstFossil;id<c.currentFossil;++id) { check(id>=1 && id<=15,"Native Fossil first cursor");c.collectedMasks[std::size_t(id)]=7; }
    c.collectedMasks[std::size_t(config.fossil)]=(1u<<unsigned(config.part-1))-1u;
    campaign.savedPage=g.integer(788);campaign.firstMusicStarted=s.globalFlag;c.page=campaign.savedPage;
    if(save.museum) {
        const auto& source=*save.museum;const auto& mf=source.fields;FossilMuseumState m;
        m.scroll=mf.integer(12);m.reveal=mf.flag(28);m.alpha=mf.integer(32);m.glowAlpha=mf.integer(36);m.wait=mf.integer(40);m.y=mf.integer(44);
        m.closeDisabled=source.closeButton.flag(29);
        constexpr const char* labels[]={"Close Museum","Continue to Next Fragment!","Continue to Next Fossil!","BEWARE!","END GAME"};
        const auto& label=source.closeButton.strings.at(92);
        if(labelResolver) { m.label=labelResolver(label); }
        else { unsigned index=0;while(index<5 && label!=labels[index]) { ++index; }
            check(index<5,"Unsupported localized native Fossil Museum label");m.label=FossilMuseumState::Label(index); }
        if(source.rex) { const auto& r=*source.rex;m.rex=FossilMuseumState::Rex{r.integer(4),r.integer(104),r.integer(108),r.number(112),r.flag(116)};
            if(m.rex->complete) { b.completionBonusScore_=10000;b.scoring_.completionBonusGiven_=true; }
        }
        c.page=m.scroll;campaign.museum=m;
    }
}
RestoredFossil importNativeFossil(const NativeFossilSave& save,
    const std::function<FossilFragmentMask(const FossilRoundConfig&)>& maskFactory,
    const std::function<FossilMuseumState::Label(const std::string&)>& labelResolver)
{
    check(bool(maskFactory),"Missing Fossil fragment mask factory");
    const auto& g=save.common.game;
    const auto config=fossilRound(g.flag(796)?FossilMode::Panic:FossilMode::Strategic,g.integer(592),g.integer(596));
    RestoredFossil result{std::make_unique<FossilRuntime>(config,maskFactory(config),save.common.selectionSeed),
        std::make_shared<ComboAnnouncements>(),g.integer(576),{}};
    StompedSnapshotCodec::importNative(*result.game,save,result.campaign,maskFactory,labelResolver);
    result.sidebarActor->enableBlink();result.sidebarActor->show(100);
    captureFossil(*result.game,result.sidebarActor,result.scoreTag,result.campaign);return result;
}
