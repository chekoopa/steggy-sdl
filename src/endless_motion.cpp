#include "endless_motion.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace {
void validate(const StompedGrid& grid)
{
    if (!std::isfinite(grid.originY) || std::abs(grid.originY) > 10000) { throw std::invalid_argument("Unsupported Endless field Y"); }
}
}
void EndlessMotion::setEntryTarget(int target)
{
    if (target < -10000 || target > 10000) { throw std::invalid_argument("Unsupported Endless entry target"); }
    entryTarget_ = target;
}
void EndlessMotion::setImpulse(float impulse)
{
    if (!std::isfinite(impulse) || std::abs(impulse) > 1000) { throw std::invalid_argument("Unsupported Endless impulse"); }
    impulse_ = impulse;
}
void EndlessMotion::updateEntrance(StompedGrid& grid)
{
    validate(grid);
    const float target = float(entryTarget_);
    if (!ready_ && grid.originY < target) {
        grid.originY = float((double(target)-double(grid.originY))*double(0.05f)+double(grid.originY));
    }
    if (int(grid.originY) >= entryTarget_) { ready_ = true; }
}
void EndlessMotion::applyRaise(EndlessField& field, int cachedBottom, unsigned bonusMask)
{
    validate(field.grid);
    if ((bonusMask&16) && cachedBottom > -43) {
        field.descent.setRate(0.02f);
        field.grid.originY = float(double(field.grid.originY)-double(field.descent.rate()));
        field.grid.originY = float(double(field.grid.originY)-0.5);
    }
}
EndlessMotion::Result EndlessMotion::finishTick(EndlessField& field, bool started, unsigned dangerTicks,
    const GridDynamites::NextRandom& next)
{
    validate(field.grid);
    Result result;
    if (!started) { return result; }
    if (phase_ == Phase::GameOver) { alpha_ = std::min(255u,alpha_+2); return result; }
    if (phase_ == Phase::Crushing) {
        field.grid.originY += 32.f;
        if (field.grid.originY > 496.f) {
            field.grid.originY = 496.f; phase_ = Phase::GameOver; alpha_ = 0;
            result.beganGameOver = true; // Caller applies recoil Y=60 and audiovisual events.
        }
        return result;
    }
    if (dangerTicks) { return result; }
    if (impulse_ == 0) {
        if (ready_) { field.grid.originY = float(double(field.grid.originY)+double(field.descent.rate())); }
    } else {
        field.grid.originY = float(double(field.grid.originY)-double(impulse_));
        const double nextImpulse = double(impulse_)*double(0.95f);
        impulse_ = nextImpulse < 1.0 ? 0.f : float(nextImpulse);
    }
    if (ready_ && field.grid.originY > -10.f) {
        insertGeneratedRows(field.grid,field.dynamites,field.hatchMarks,field.width,next);
        field.grid.originY -= 66.f;
        result.insertedRows = true;
    }
    return result;
}
