#pragma once

#include "image_loader.h"
#include <functional>

// 0x403E20/0x403E50/0x403E90: fixed-position BoomSheet animation, one update per 10 ms.
struct EggExplosion {
    EggExplosion(int centerX, int centerY, bool enlarged = false)
        : x(float(centerX)), y(float(centerY-5)), large(enlarged) {}
    bool update();
    unsigned frame() const { return unsigned(phase); }
    float x, y, phase = 0;
    bool large;
};

// 0x434CC0/0x434BC0: four masked pieces, no random numbers consumed.
struct EggShellFragment {
    EggShellFragment(int centerX, int centerY, unsigned eggType, unsigned piece);
    bool update();
    float x, y, vx, vy, gravity;
    unsigned type, quadrant;
};

// 0x4361A0 multiplies the atlas alpha by the GIF mask alpha, dividing by 256.
Image makeEggShellAtlas(const Image& eggs, const Image& mask);

struct EggWhiteDrop {
    EggWhiteDrop(int centerX, int centerY, unsigned angle);
    bool update();
    float x, y, vx, vy;
};
struct EggYolk {
    EggYolk(int centerX, int centerY, unsigned variant);
    bool update();
    float x, y, vy = 0, gravity;
    unsigned frame;
};
struct EggWowStar {
    EggWowStar(int centerX, int centerY, unsigned variant, unsigned angle, unsigned radius);
    bool update();
    float x, y, vx, vy;
    unsigned frame;
};

class EggDebris {
public:
    using NextRandom = std::function<std::uint32_t()>;
    void update();
    void destroy(int centerX, int centerY, std::uint32_t cell, unsigned multiplierMask, const NextRandom& next);
    void pointBonus(int centerX, int centerY, const NextRandom& next);
    std::vector<EggWhiteDrop> whites;
    std::vector<EggYolk> yolks;
    std::vector<EggWowStar> stars;
};
