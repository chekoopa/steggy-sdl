#include "egg_effects.h"

#include <cmath>
#include <algorithm>
#include <utility>
#include <stdexcept>

bool EggExplosion::update()
{
    const double next = double(phase)+double(speed);
    phase = float(next);
    y -= 0.25f;
    return next < 15.0;
}

EggShellFragment::EggShellFragment(int centerX, int centerY, unsigned eggType, unsigned piece)
    : x(float(centerX)), y(float(centerY)), type(eggType), quadrant(piece)
{
    if (type < 1 || type > 20 || quadrant > 3) { throw std::invalid_argument("Unsupported egg shell sprite"); }
    constexpr int angles[] = {315,45,225,135};
    const double radians = double(3.1415925f)*angles[quadrant]/180.0;
    vx = float(double(float(std::sin(radians)))*3.0);
    vy = float(double(float(-std::cos(radians)))*10.0);
    double acceleration = double(y)*double(0.015151516f)*double(0.1f)+1.0;
    if (vy < 0) { acceleration *= double(0.9f); }
    gravity = float(acceleration);
}
bool EggShellFragment::update()
{
    x += vx;
    y = float(double(vy)*double(0.16666667f)+y);
    vy += gravity;
    vx = float(double(vx)*double(0.99f));
    return y <= 650.f;
}

Image makeEggShellAtlas(const Image& eggs, const Image& mask)
{
    if (eggs.width != 700 || eggs.height != 39 || eggs.pixels.size() != 700*39 ||
        mask.width != 35 || mask.height != 39 || mask.pixels.size() != 35*39) {
        throw std::invalid_argument("Unsupported egg shell mask geometry");
    }
    Image result = eggs;
    for (int y = 0; y < 39; ++y) {
        for (int x = 0; x < 700; ++x) {
            auto& pixel = result.pixels[std::size_t(y*700+x)];
            const auto alpha = (pixel>>24)*(mask.pixels[std::size_t(y*35+x%35)]>>24)>>8;
            pixel = (pixel&0x00ffffffu)|(alpha<<24);
        }
    }
    return result;
}

namespace {
std::pair<float,float> direction(unsigned angle)
{
    if (angle >= 360) { throw std::invalid_argument("Unsupported debris angle"); }
    const double radians = double(3.1415925f)*angle/180.0;
    return {float(std::sin(radians)),float(-std::cos(radians))};
}
template<class T> void updateList(std::vector<T>& list)
{
    list.erase(std::remove_if(list.begin(),list.end(),[](T& item) { return !item.update(); }),list.end());
}
}
EggWhiteDrop::EggWhiteDrop(int centerX, int centerY, unsigned angle)
{
    const auto d = direction(angle);
    vx = float(double(d.first)*3.0);
    const double rawVy = double(d.second)*-3.0;
    vy = float(rawVy);
    x = float(double(centerX)+double(vx)+double(vx));
    // 0x442397 uses FST: the first term retains its extended precision on the x87 stack.
    y = float(rawVy+double(centerY)+double(vy));
}
bool EggWhiteDrop::update()
{
    x += vx; y += vy; vy += 0.2f;
    return y <= 650.f;
}
EggYolk::EggYolk(int centerX, int centerY, unsigned variant)
    : x(float(centerX)), y(float(centerY)), frame(variant)
{
    if (frame > 1) { throw std::invalid_argument("Unsupported yolk frame"); }
    gravity = float(double(y)*double(0.015151516f)*double(0.1f)+1.0);
}
bool EggYolk::update()
{
    y = float(double(vy)*double(0.16666667f)+y);
    vy += gravity;
    return y <= 650.f;
}
EggWowStar::EggWowStar(int centerX, int centerY, unsigned variant, unsigned angle, unsigned radius) : frame(variant)
{
    if (frame > 4 || radius > 7) { throw std::invalid_argument("Unsupported wow star"); }
    const auto d = direction(angle);
    x = float(double(centerX)+double(radius)*d.first);
    y = float(double(centerY)+double(radius)*d.second);
    vx = float(double(radius)*0.5*d.first);
    vy = float(double(radius)*0.5*d.second);
}
bool EggWowStar::update()
{
    x += vx; y += vy; vy += 0.1f;
    return y <= 610.f;
}
unsigned EggDebris::update()
{
    const auto babies = hatchlings.size();
    updateList(whites); updateList(yolks); updateList(stars); updateList(hatchlings);
    return unsigned(babies-hatchlings.size());
}
void EggDebris::pointBonus(int centerX, int centerY, const NextRandom& next, const NextOrder& order, bool updateImmediately)
{
    for (unsigned i = 0; i < 40; ++i) {
        // Keep separate calls: C++ does not specify the evaluation order of function arguments.
        const auto frame = next()%5;
        const auto angle = next()%360;
        const auto radius = next()&7;
        stars.emplace_back(centerX,centerY,frame,angle,radius);
        stars.back().drawOrder = order ? order() : 0;
        // New scene objects run on the projectile/active-effect tick, including removal.
        if (updateImmediately && !stars.back().update()) { stars.pop_back(); }
    }
}
void EggDebris::destroy(int centerX, int centerY, std::uint32_t cell, unsigned multiplierMask, const NextRandom& next,
    const NextOrder& order, const std::function<void()>& collectBonus)
{
    if (multiplierMask&14) { pointBonus(centerX,centerY,next,order); }
    if ((cell&0x1e00u) && collectBonus) { collectBonus(); }
    if (cell&0x100u) {
        const auto frame = next()%3;
        next(); // Original sound slots 6680/6684 both load mama1; retain the variant draw.
        hatchlings.emplace_back(centerX,centerY-10,frame);
        hatchlings.back().drawOrder = order ? order() : 0;
        if (!hatchlings.back().update()) { hatchlings.pop_back(); }
    } else {
        yolks.emplace_back(centerX,centerY,next()&1);
        yolks.back().drawOrder = order ? order() : 0;
        if (!yolks.back().update()) { yolks.pop_back(); }
    }
    const auto count = next()%10+2;
    for (unsigned i = 0; i < count; ++i) {
        whites.emplace_back(centerX,centerY,next()%360);
        whites.back().drawOrder = order ? order() : 0;
        if (!whites.back().update()) { whites.pop_back(); }
    }
}

EggHatchling::EggHatchling(int centerX, int centerY, unsigned variant)
    : x(float(centerX)), y(float(centerY)), frame(variant)
{
    if (frame > 2) { throw std::invalid_argument("Unsupported hatchling frame"); }
    gravity = float(double(y)*double(0.015151516f)*double(0.1f)+1.0);
}
bool EggHatchling::update()
{
    if (hold) { --hold; return true; }
    y = float(double(vy)*double(0.16666667f)+y);
    vy += gravity;
    return y <= 650.f;
}
ScorePopup::ScorePopup(int centerX, int centerY, std::string label, int textWidth, int textHeight,
    bool completion, bool firstRound) : text(std::move(label)), x(float(centerX-textWidth/2)), y(float(centerY-textHeight/2))
{
    if (completion) { speed = 0; remaining = firstRound ? 275 : 200; }
}
bool ScorePopup::update()
{
    const double next = double(y)-double(speed);
    y = float(next);
    if (--blink <= 0) { blink = 25; yellow = !yellow; }
    if (next < -50.0) { return false; }
    return --remaining > 0;
}
