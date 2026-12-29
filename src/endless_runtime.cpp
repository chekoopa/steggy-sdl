#include "endless_runtime.h"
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
    : random_(seed>>1,seed), field_(makeEndlessField(difficulty,[this] { return random_.fallback(); },tutorial)),
      queue_(field_.pendingBonus), shots_(field_.center), kroney_(field_.kroneySeconds)
{
    cachedBottom_ = int(int(double(field_.grid.lastRow)*33.0-16.0)+double(field_.grid.originY));
    tail(field_.grid,0,std::uint32_t(cachedBottom_));
    field_.hatchMarks.loaded(field_.grid);
    const auto loaded = nextCharge();
    const auto held = nextCharge();
    shots_.reset(loaded,held);
    if (tutorial) { gates_.inputBlocked580 = 1; }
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
    if (chargeSwap_.active()) { result.chargeFlash2724 = 1; }
    if (motion_.phase() != EndlessMotion::Phase::Playing) { result.lost304 = 1; }
    if (motion_.phase() == EndlessMotion::Phase::GameOver) { result.gameOver305 = 1; }
    return result;
}
void EndlessRuntime::aim(int pointerX, int pointerY)
{
    if (paused_ || gates_.inputBlocked580 == 1 || motion_.phase() != EndlessMotion::Phase::Playing) { return; }
    aimScripted(pointerX,pointerY);
}
void EndlessRuntime::aimScripted(int pointerX, int pointerY)
{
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
void EndlessRuntime::beginScriptedCharge(unsigned type)
{
    if (type > 19) { throw std::invalid_argument("Unsupported Tutorial charge"); }
    auto egg = nextCharge();
    if (!egg) { throw std::runtime_error("Missing Tutorial charge"); }
    egg->type = type; pendingSwap_ = egg; chargeSwap_.begin();
}
EndlessShotRequest EndlessRuntime::click()
{
    if (paused_) { return {}; }
    return shots_.click(gates(),[this](unsigned type) { queue_.fired(type); });
}
void EndlessRuntime::removeAttachments(const std::vector<RemovedEgg>& eggs)
{
    for (const auto& egg : eggs) { field_.dynamites.take(egg.position); }
}
void EndlessRuntime::sampleGrid()
{
    auto& grid = field_.grid;
    validate(grid);
    cachedBottom_ = int(int(double(grid.lastRow)*33.0-16.0)+double(grid.originY));
    if (cachedBottom_ <= 352) { dangerTicks_ = 0; }
    else {
        if (dangerTicks_ == 0) { flash_ = true; flashTicks_ = 0; }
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
        removeAttachments(crushed_);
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
    validate(field_.grid);
    ++ticks_; impacts_.clear(); crushed_.clear();
    const auto next = [this] { return random_.fallback(); };
    if (chargeSwap_.update() && pendingSwap_) { shots_.load(*pendingSwap_); pendingSwap_.reset(); }
    shots_.setChargeOffset(chargeSwap_.offset());
    shots_.beginTick();
    shots_.updateFeeder([this] { return nextCharge(); },motion_.phase() == EndlessMotion::Phase::GameOver,
        motion_.phase() != EndlessMotion::Phase::Playing,shots_.started());
    tank_.update(next);
    field_.hatchMarks.updateWithPeriod(field_.grid,field_.width,field_.hatchPeriodTicks,next);
    field_.dynamites.update();
    sampleGrid();
    // Common scene updates occur before entrance and new projectile impacts.
    falling_.erase(std::remove_if(falling_.begin(),falling_.end(),[](FallingEgg& egg) { return !egg.update(); }),falling_.end());
    motion_.updateEntrance(field_.grid);
    if (shots_.started() && motion_.phase() != EndlessMotion::Phase::GameOver) { ++gameTime_; }
    impacts_ = shots_.updateFlights(field_.grid,field_.width,[&](StompedGrid& grid, const EggFlight& egg) {
        placeGeneratedEgg(grid,field_.dynamites,egg.landing(),egg.type(),egg.bonus(),next);
    });
    for (const auto& impact : impacts_) {
        removeAttachments(impact.resolution.matched);
        removeAttachments(impact.resolution.detached);
        for (const auto& egg : impact.resolution.detached) { falling_.emplace_back(egg,field_.grid,field_.width); }
        if (impact.recoilY) { recoilY_ = *impact.recoilY; }
        if (impact.type == 0 && impact.state == EggFlight::State::Detonated) { tank_.react(100,dangerTicks_ != 0,next); }
        else if (!impact.resolution.matched.empty()) { tank_.react(unsigned(impact.resolution.matched.size()),dangerTicks_ != 0,next); }
    }
    field_.descent.update(field_.grid.originY,cachedBottom_);
    motion_.applyRaise(field_,cachedBottom_,bonusMask_);
    kroneyEvents_ = kroney_.update(shots_.started(),motion_.phase() == EndlessMotion::Phase::Playing ? 0 : 1);
    if (kroneyEvents_.elapsed) { ++kroneyElapsedEvents_; } // Whirley creation is not implemented by this diagnostic.
    const auto move = motion_.finishTick(field_,shots_.started(),dangerTicks_,next);
    if (move.beganGameOver) { recoilY_ = 60; }
}
int EndlessRuntime::takeDrawRecoil()
{
    if (motion_.phase() != EndlessMotion::Phase::GameOver) { return 0; }
    const int value = recoilY_; recoilY_ /= 2; return value;
}
std::pair<unsigned,std::uint32_t> EndlessRuntime::randomPreview() const
{
    auto copy = random_; return {copy.range(20),copy.fallback()};
}
