#include "aim_guide.h"

#include <algorithm>
#include <cmath>

namespace {
constexpr float pi = 3.1415925f;
struct Line { AimPoint a, b; };
AimPoint direction(int angle)
{
    const double radians = double(pi)*((angle%360+360)%360)/180.0;
    return {float(std::sin(radians)),float(-std::cos(radians))};
}
AimPoint add(AimPoint p, AimPoint d, double amount)
{
    return {float(double(p.x)+double(d.x)*amount),float(double(p.y)+double(d.y)*amount)};
}
SlingPoint integer(AimPoint p) { return {int(p.x),int(p.y)}; }
int angleOf(Line line)
{
    // 0x4021E0 quantizes the integer endpoints through the shared angle helper.
    const float dx = float(int(line.b.x)-int(line.a.x)), dy = float(int(line.b.y)-int(line.a.y));
    if (dy == 0) { return dx > 0 ? 90 : 270; }
    const double a = std::abs(std::atan(double(dx)/dy)/double(pi)*180.0);
    return int(dy < 0 ? (dx >= 0 ? a : 360.0-a) : (dx >= 0 ? 180.0-a : 180.0+a))%360;
}
Line offset(Line l, double width)
{
    const auto normal = direction(angleOf(l)+90);
    return {add(l.a,normal,width),add(l.b,normal,width)};
}
AimPoint intersection(Line a, Line b)
{
    const double ax = double(a.b.x)-a.a.x, ay = double(a.b.y)-a.a.y;
    const double bx = double(b.b.x)-b.a.x, by = double(b.b.y)-b.a.y;
    const double determinant = ax*by-ay*bx;
    // The EXE leaves parallel intersections unwritten. Keep a finite endpoint.
    if (determinant == 0) { return a.a; }
    const double t = ((double(b.a.x)-a.a.x)*by-(double(b.a.y)-a.a.y)*bx)/determinant;
    return {float(a.a.x+ax*t),float(a.a.y+ay*t)};
}
bool usable(Line l)
{
    const double dx = double(l.b.x)-l.a.x, dy = double(l.b.y)-l.a.y;
    return std::sqrt(dx*dx+dy*dy) >= 50.0;
}
}
void AimGuide::update(bool lightbulb)
{
    int target = 0;
    if (lightbulb) {
        red_ = red_ ? red_-1 : 0; cyan_ = std::min(255u,cyan_+1); target = -600;
    } else {
        cyan_ = cyan_ ? cyan_-1 : 0; red_ = std::min(255u,red_+1);
        extension_ = std::max(extension_,terminalOffset_);
    }
    if (extension_ > target) { --extension_; }
    if (extension_ < target) { ++extension_; }
}
std::vector<SlingPoint> AimGuide::shortArrow(int centerX, int angle, int pointerX, int pointerY)
{
    if (pointerY > 422) { return {}; }
    const auto d = direction(angle), plus = direction(angle+90), minus = direction(angle-90);
    const AimPoint pointer{float(pointerX),float(pointerY)}, sling{float(centerX),432};
    const auto nearPlus = add(add(sling,d,-20),plus,12);
    const auto farPlus = add(add(pointer,d,-20),plus,12);
    const auto farMinus = add(add(pointer,d,-20),minus,12);
    const auto nearMinus = add(add(sling,d,-20),minus,12);
    return {integer(nearPlus),integer(farPlus),integer(add(farPlus,plus,6)),integer(add(pointer,d,10)),
        integer(add(farMinus,minus,6)),integer(farMinus),integer(nearMinus)};
}
std::vector<SlingPoint> AimGuide::reflectedStrip(const EggAimTrace& trace)
{
    if (trace.endY >= 382) { return {}; }
    std::vector<Line> lines;
    for (std::size_t i = 0; i+1 < trace.points.size(); i += 2) { lines.push_back({trace.points[i],trace.points[i+1]}); }
    std::vector<SlingPoint> plus, minus;
    for (std::size_t i = 0; i < lines.size(); ++i) {
        auto& current = lines[i];
        if (!usable(current)) { continue; }
        const bool previous = i && usable(lines[i-1]);
        const bool next = i+1 < lines.size() && usable(lines[i+1]);
        if (!previous) { current.a = add(current.a,direction(angleOf(current)),-10); }
        if (!next) { current.b = add(current.b,direction(angleOf(current)),-25); }
        const auto p = offset(current,15), m = offset(current,-15);
        plus.push_back(integer(previous ? intersection(p,offset(lines[i-1],15)) : p.a));
        plus.push_back(integer(next ? intersection(p,offset(lines[i+1],15)) : p.b));
        minus.insert(minus.begin(),integer(previous ? intersection(m,offset(lines[i-1],-15)) : m.a));
        minus.insert(minus.begin(),integer(next ? intersection(m,offset(lines[i+1],-15)) : m.b));
        if (!next) {
            plus.push_back(integer(offset(current,20).b));
            plus.push_back(integer(add(current.b,direction(angleOf(current)),30)));
            plus.push_back(integer(offset(current,-20).b));
        }
    }
    plus.insert(plus.end(),minus.begin(),minus.end());
    return plus;
}
