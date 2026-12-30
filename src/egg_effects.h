#pragma once

#include "image_loader.h"
#include "scene_effect_order.h"
#include <functional>
#include <string>
#include <optional>

// 0x403E20/0x403E50/0x403E90: fixed-position BoomSheet animation, one update per 10 ms.
struct EggExplosion : SceneEffectOrder {
    EggExplosion(int centerX, int centerY, bool enlarged = false, float animationSpeed = 0.2f)
        : x(float(centerX)), y(float(centerY-5)), speed(animationSpeed), large(enlarged) {}
    bool update();
    unsigned frame() const { return unsigned(phase); }
    float x, y, phase = 0, speed;
    bool large;
};

// 0x434CC0/0x434BC0: four masked pieces, no random numbers consumed.
struct EggShellFragment : SceneEffectOrder {
    EggShellFragment(int centerX, int centerY, unsigned eggType, unsigned piece);
    bool update();
    float x, y, vx, vy, gravity;
    unsigned type, quadrant;
};

// 0x4361A0 multiplies the atlas alpha by the GIF mask alpha, dividing by 256.
Image makeEggShellAtlas(const Image& eggs, const Image& mask);

struct EggWhiteDrop : SceneEffectOrder {
    EggWhiteDrop(int centerX, int centerY, unsigned angle);
    bool update();
    float x, y, vx, vy;
};
struct EggYolk : SceneEffectOrder {
    EggYolk(int centerX, int centerY, unsigned variant);
    bool update();
    float x, y, vy = 0, gravity;
    unsigned frame;
};
struct EggWowStar : SceneEffectOrder {
    EggWowStar(int centerX, int centerY, unsigned variant, unsigned angle, unsigned radius);
    bool update();
    float x, y, vx, vy;
    unsigned frame;
};
struct EggHatchling : SceneEffectOrder {
    EggHatchling(int centerX, int centerY, unsigned variant);
    bool update();
    float x, y, vy = 0, gravity;
    unsigned frame, hold = 50;
};
struct ScorePopup {
    ScorePopup(int centerX, int centerY, std::string label, int textWidth, int textHeight,
        bool completion = false, bool firstRound = false);
    bool update();
    std::string text;
    float x, y, speed = 0.3f;
    int blink = 25, remaining = 150;
    bool yellow = false;
    std::optional<std::uint64_t> sceneOrder; // Native game+208; otherwise game+232, drawn last.
};

class EggDebris {
public:
    using NextRandom = std::function<std::uint32_t()>;
    using NextOrder = std::function<std::uint64_t()>;
    unsigned update(); // Number of hatchlings removed at the off-screen boundary.
    void destroy(int centerX, int centerY, std::uint32_t cell, unsigned multiplierMask, const NextRandom& next,
        const NextOrder& order = {}, const std::function<void()>& collectBonus = {});
    void pointBonus(int centerX, int centerY, const NextRandom& next, const NextOrder& order = {}, bool updateImmediately = true);
    std::vector<EggWhiteDrop> whites;
    std::vector<EggYolk> yolks;
    std::vector<EggWowStar> stars;
    std::vector<EggHatchling> hatchlings;
};
