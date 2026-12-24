#pragma once

#include "image_loader.h"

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
