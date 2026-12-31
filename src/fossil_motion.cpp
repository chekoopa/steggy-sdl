#include "fossil_motion.h"
#include <cmath>
#include <stdexcept>

FossilMotion::FossilMotion(const FossilRoundConfig& config)
    : mode_(config.mode), fallSpeed_(config.fallSpeed), fallSpeedUp_(config.fallSpeedUp)
{
    if ((mode_ != FossilMode::Strategic && mode_ != FossilMode::Panic) ||
        !std::isfinite(fallSpeed_) || !std::isfinite(fallSpeedUp_) || fallSpeed_ < 0 || fallSpeedUp_ < 0) {
        throw std::invalid_argument("Unsupported Fossil motion config");
    }
}
void FossilMotion::timerElapsed()
{
    if (mode_ == FossilMode::Strategic) { remainingShift_ = 33; }
    else {
        const auto speed = float(double(fallSpeed_)+double(fallSpeedUp_));
        if (!std::isfinite(speed)) { throw std::invalid_argument("Unsupported Fossil descent speed"); }
        fallSpeed_ = speed;
    }
}
void FossilMotion::configureFragment(const FossilRoundConfig& config)
{
    const FossilMotion checked(config);
    mode_ = checked.mode_; fallSpeed_ = checked.fallSpeed_; fallSpeedUp_ = checked.fallSpeedUp_;
}
void FossilMotion::setImpulse(float value)
{
    if (!std::isfinite(value) || std::abs(value) > 1000) { throw std::invalid_argument("Unsupported Fossil impulse"); }
    impulse_ = value;
}
unsigned FossilMotion::updatePlaying(FossilField& field, GridHatchMarks& marks, Gates gates,
    const GridDynamites::NextRandom& next)
{
    auto& grid = field.grid;
    if (field.config.mode != mode_ || field.config.width < 57 || field.config.width > 490 ||
        !std::isfinite(grid.originY) || std::abs(grid.originY) > 10000) {
        throw std::invalid_argument("Unsupported Fossil movement field");
    }
    unsigned inserted = 0;
    const auto scroll = [&] {
        if (grid.originY > -10.f) {
            insertGeneratedRows(grid,field.dynamites,marks,field.config.width,next);
            grid.originY = float(double(grid.originY)-66.0); ++inserted;
        }
    };
    if (mode_ == FossilMode::Panic && gates.fragmentActive364 == 1 && gates.ready256 == 1 &&
        gates.dangerTicks == 0 && !(gates.bonusMask&16)) {
        grid.originY = float(double(grid.originY)+double(fallSpeed_)); scroll();
    }
    // Unlike the Panic drift, this native branch does not test danger/Raise.
    if (impulse_ != 0) {
        grid.originY = float(double(grid.originY)-double(impulse_));
        const double value = double(impulse_)*double(0.95f);
        impulse_ = value < 1.0 ? 0.f : float(value);
    }
    if (remainingShift_ > 0) {
        if (gates.dangerTicks == 0) { grid.originY = float(double(grid.originY)+1.0); scroll(); }
        --remainingShift_;
    }
    return inserted;
}
