#include "egg_effects.h"

#include <cmath>
#include <stdexcept>

bool EggExplosion::update()
{
    const double next = double(phase)+double(0.2f);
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
