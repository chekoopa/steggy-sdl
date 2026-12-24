#include "slingshot.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <stdexcept>

void SlingshotMotion::aim(int angle)
{
    if (angle < 0 || angle >= 360) { throw std::invalid_argument("Unsupported sling angle"); }
    angle_ = angle;
}
void SlingshotMotion::fire(float velocityX, float velocityY)
{
    recoilX_ = float(-double(velocityX)*20.0);
    recoilY_ = float(-double(velocityY)*20.0);
    following_ = true;
}
void SlingshotMotion::update()
{
    recoilX_ = float(double(recoilX_)*double(0.85f));
    recoilY_ = float(double(recoilY_)*double(0.85f));
}
unsigned SlingshotMotion::handFrame() const
{
    const int even = angle_&~1;
    const int index = std::clamp(even <= 90 ? even/2+37 : (even-286)/2,0,71);
    return unsigned(8-index/8);
}
std::pair<int,int> SlingshotMotion::contactOffset() const
{
    const double radians = double(3.1415925f)*angle_/180.0;
    const float s = float(std::sin(radians)), c = float(-std::cos(radians));
    return {int(-double(s)*10.0),vertical_-int(double(c)*10.0)};
}
SlingHand SlingshotMotion::hand(std::optional<EggPosition> loaded)
{
    if (loaded) {
        const auto offset = contactOffset();
        handX_ = int(double(loaded->first)+2*offset.first);
        handY_ = int(double(loaded->second)-10.0+offset.second+50.0);
    }
    return {handX_,handY_+(loaded ? 0 : 30),handFrame()};
}
std::vector<SlingSegment> SlingshotMotion::loadedBands(int centerX, std::optional<EggPosition> loaded) const
{
    const SlingPoint left{centerX-54,396}, right{centerX+54,396};
    if (!loaded) { return following_ ? std::vector<SlingSegment>{} : std::vector<SlingSegment>{{left,right}}; }
    const auto offset = contactOffset();
    const SlingPoint l{int(double(loaded->first)-16.0),int(loaded->second)};
    const SlingPoint r{int(double(loaded->first)+16.0),int(loaded->second)};
    const SlingPoint contact{int(double(loaded->first)+offset.first),int(double(loaded->second)+offset.second)};
    return {{left,l},{right,r},{r,contact},{l,contact}};
}
std::vector<SlingSegment> SlingshotMotion::releasedBands(int centerX, std::optional<EggPosition> flying)
{
    if (!following_ || !flying) { return {}; }
    const SlingPoint l{int(double(flying->first)-16.0),int(flying->second)};
    const SlingPoint r{int(double(flying->first)+16.0),int(flying->second)};
    // The EXE clears this link in Draw AFTER drawing the below-388 frame.
    if (flying->second < 388.f) { following_ = false; }
    return {{{centerX-54,396},l},{{centerX+54,396},r},{r,l}};
}
std::vector<SlingPoint> rasterBand(const SlingSegment& segment)
{
    const auto dx64 = std::int64_t(segment.to.x)-segment.from.x;
    const auto dy64 = std::int64_t(segment.to.y)-segment.from.y;
    if (std::abs(dx64) > 25000 || std::abs(dy64) > 25000) { throw std::invalid_argument("Unsupported band length"); }
    int dx = int(std::abs(dx64)), dy = int(std::abs(dy64));
    const int sx = dx64 < 0 ? -1 : 1, sy = dy64 < 0 ? -1 : 1;
    int stepX = sx, stepY = 0;
    if (dx < dy) { std::swap(dx,dy); stepX = 0; stepY = sy; }
    int error = 2*dy-dx;
    SlingPoint p = segment.from;
    std::vector<SlingPoint> result;
    result.reserve(std::size_t(dx)+1);
    result.push_back(p);
    for (int i = 0; i < dx; ++i) {
        if (error >= 0) { p.x += sx; p.y += sy; error += 2*(dy-dx); }
        else { p.x += stepX; p.y += stepY; error += 2*dy; }
        result.push_back(p);
    }
    return result;
}
