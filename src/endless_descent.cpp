#include "endless_descent.h"
#include <cmath>
#include <limits>
#include <stdexcept>
#include <algorithm>

void EndlessDescent::whirleyShot()
{
    minimum_ = std::min(float(double(minimum_)*double(1.2f)),0.6f);
    upperThreshold_ = std::min(upperThreshold_+5,250);
}
void EndlessDescent::whirleyEscaped()
{
    minimum_ = 0.06f; upperThreshold_ = 200;
}

void EndlessDescent::setRate(float rate)
{
    if (!std::isfinite(rate) || rate < 0) { throw std::invalid_argument("Invalid Endless descent rate"); }
    rate_ = rate;
}

EndlessDescent::Change EndlessDescent::update(float gridY, int cachedBottom)
{
    // Validate before the int conversion. These checks are port boundaries,
    // not clamps observed in the native controller.
    const double position = std::trunc(double(gridY)+double(cachedBottom));
    if (!std::isfinite(position) || position < std::numeric_limits<int>::min() || position > std::numeric_limits<int>::max()) {
        throw std::invalid_argument("Invalid Endless descent bottom position");
    }
    if (cooldown_ > 0) { --cooldown_; return Change::None; }
    const int bottom = int(position);
    if (bottom > upperThreshold_) {
        const double next = double(rate_)*0.5;
        rate_ = next < double(minimum_) ? minimum_ : float(next);
        cooldown_ = 100;
        return Change::Slower;
    }
    if (bottom < 100) {
        const double next = double(rate_)*1.25;
        rate_ = next > 0.5 ? 0.5f : float(next);
        cooldown_ = 100;
        return Change::Faster;
    }
    return Change::None;
}
