#include "stomped_snapshot.h"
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
        a(t.state_,t.first_,t.second_,t.fallback_);
        check(t.first_ < 55 && t.second_ < 55,"Selection RNG index");
    }
    template<class A> static void visit(A& a, Sexy::LegacyMTRand& t) {
        a(t.state_,t.index_);
        check(t.index_ <= 624,"MT index");
    }
    template<class A> static void visit(A& a, EggQueue& t) {
        a(t.types_,t.bonuses_,t.position_,t.lastScripted_,t.excluded_,t.previous_);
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
    }
    template<class A> static void visit(A& a, EggDebris& t) {
        a(t.whites,t.yolks,t.stars,t.hatchlings);
    }
    template<class A> static void visit(A& a, StompedBoardPreview::FlyingEgg& t) {
        a(t.egg,t.spark,t.id);
    }
    template<class A> static void visit(A& a, StompedBoardPreview& t) {
        a(t.scoreTag_,t.progress_,t.scoring_,t.grid_,t.gridDynamites_,t.hatchMarks_,t.eggShake_,t.fallingDynamites_,t.pressure_,t.mamaWarning_,t.arrival_,t.queue_,t.random_,t.loaded_,t.chargeSwap_,t.pendingSwap_,t.flights_,t.nextFlightId_,t.bandFlight_,t.feeder_,t.tank_,t.resolution_,t.falling_,t.explosions_,t.shells_,t.nextSceneOrder_,t.debris_,t.popups_,t.bonuses_,t.launcher_,t.aimGuide_,t.loadedSpark_,t.angle_,t.mouseX_,t.mouseY_,t.gameTime_,t.babiesHatched_,t.transitionFailed_,t.paused_);
        check(t.progress_.count_ == t.levels_.rounds.size() && t.progress_.first_ == t.levels_.startingRound(t.scoring_.difficulty_) && t.angle_ >= 0 && t.angle_ < 360,"Board resources or angle"); t.validateRound(t.round());
    }
    template<class A> static void visit(A& a, StompedSnapshot& t) {
        a(t.resource,t.difficulty,t.resourceStamp,t.state);
        check(t.difficulty >= 1 && t.difficulty <= 3 && !t.resource.empty() && t.resource.size() <= 512,"Save metadata");
    }
    template<class A> static void visit(A& a, Image& t) { a(t.width,t.height,t.pixels); }
    template<class A> static void visit(A& a, StompedSet& t) { a(t.resource,t.name,t.difficultyEntries,t.difficultyMask,t.thumbnail,t.bodyOffset); }
    template<class A> static void visit(A& a, StompedRound& t) { a(t.fileOffset,t.targetWidth,t.horizontalOffset,t.intervalParameter,t.parameter,t.title,t.eggSequence,t.extraSequence,t.grid); }
    template<class A> static void visit(A& a, StompedLevels& t) { a(t.header,t.rounds); }
    static const StompedLevels& levels(const StompedBoardPreview& board) { return board.levels_; }
    static int difficulty(const StompedBoardPreview& board) { return board.scoring_.difficulty_; }
    static void finish(StompedBoardPreview& board) {
        board.newGameRequested_ = board.optionsRequested_ = board.exitRequested_ = false;
        board.modalPaused_ = false; board.host_.setFocused(false); board.setModalPaused(false);
    }
};

namespace {
template<class T> T makeValue() { return T{}; }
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
    std::vector<std::uint8_t> bytes;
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
    const std::vector<std::uint8_t>& bytes;
    std::size_t offset = 0;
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
}

StompedSnapshot captureStomped(const StompedBoardPreview& board, const ImageLoader& resources, const std::string& resource, int difficulty)
{
    check(!board.pressure().lost(),"Finished game");
    check(StompedSnapshotCodec::difficulty(board) == difficulty,"Difficulty metadata");
    WriteArchive actualLevels, expectedLevels;
    actualLevels.one(StompedSnapshotCodec::levels(board)); expectedLevels.one(StompedLevels::load(resources,resource));
    check(actualLevels.bytes == expectedLevels.bytes,"The EGG data changed during play");
    WriteArchive writer; writer.one(board);
    return {resource,difficulty,stamp(resources.readBinary(resource,32*1024*1024)),std::move(writer.bytes)};
}
std::unique_ptr<StompedBoardPreview> restoreStomped(SDL_Renderer* renderer, Uint32 windowId, const ImageLoader& resources, const StompedSnapshot& snapshot)
{
    check(snapshot.difficulty >= 1 && snapshot.difficulty <= 3,"Difficulty");
    check(stamp(resources.readBinary(snapshot.resource,32*1024*1024)) == snapshot.resourceStamp,"The EGG data changed");
    auto board = std::make_unique<StompedBoardPreview>(renderer,windowId,resources,StompedLevels::load(resources,snapshot.resource),snapshot.difficulty,0);
    ReadArchive reader{snapshot.state}; reader.one(*board); check(reader.offset == snapshot.state.size(),"Trailing simulation data");
    check(!board->pressure().lost() && StompedSnapshotCodec::difficulty(*board) == snapshot.difficulty,"Finished game or difficulty metadata");
    StompedSnapshotCodec::finish(*board); return board;
}
void saveStomped(const std::filesystem::path& path, const StompedSnapshot& snapshot)
{
    check(!path.empty(),"Save path");
    WriteArchive writer; writer.bytes = {'D','Y','N','S','T','P','0','1'}; writer.word(1); writer.one(snapshot);
    check(writer.bytes.size() < 8*1024*1024,"Save size"); writer.word(stamp(writer.bytes));
    std::filesystem::create_directories(path.parent_path());
    auto temporary = path; temporary += ".tmp";
    try {
        { std::ofstream out(temporary,std::ios::binary|std::ios::trunc); out.write(reinterpret_cast<const char*>(writer.bytes.data()),std::streamsize(writer.bytes.size())); out.close(); check(bool(out),"Write failure"); }
#ifdef _WIN32
        check(MoveFileExW(temporary.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH) != 0,"Replace failure");
#else
        std::filesystem::rename(temporary,path);
#endif
    } catch (...) { std::error_code error; std::filesystem::remove(temporary,error); throw; }
}
StompedSnapshot readStomped(const std::filesystem::path& path)
{
    const auto size = std::filesystem::file_size(path); check(size >= 24 && size <= 8*1024*1024,"Save size");
    std::ifstream input(path,std::ios::binary); std::vector<std::uint8_t> bytes(std::size_t(size),0);
    check(bool(input.read(reinterpret_cast<char*>(bytes.data()),std::streamsize(size))),"Read failure");
    ReadArchive checksum{bytes,std::size_t(size)-8}; const auto stored = checksum.word(); bytes.resize(bytes.size()-8);
    check(stamp(bytes) == stored,"Integrity stamp");
    check(std::string(bytes.begin(),bytes.begin()+8) == "DYNSTP01","File type");
    ReadArchive reader{bytes,8}; check(reader.word() == 1,"Unsupported version"); StompedSnapshot snapshot; reader.one(snapshot);
    check(reader.offset == bytes.size(),"Trailing save data"); return snapshot;
}
