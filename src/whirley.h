#pragma once
#include <cstdint>
#include <functional>

// 0x441C90 / 0x441E00: coordinates in the common 490x480 field.
class Whirley {
    friend struct StompedSnapshotCodec;
public:
    using NextRandom = std::function<std::uint32_t()>;
    enum class Phase { Arriving, Flying, Shot };
    struct Point { int x, y; };
    struct Bounds { int left = 0, top = 0, right = -100, bottom = 0; };
    struct Events {
        bool shot = false, escaped = false, removedShot = false;
        Point shotEggCenter{}; // Destruction at center−(16,16); score at center+(0,−50).
    };
    static Whirley spawn(int center, int halfWidth, int speedRank, unsigned newColor, const NextRandom& next);
    Events update(int center, int halfWidth);
    // 0x4169C0 registered kind8 region, inclusive edges. Native preview probes
    // use mark=false; live projectile probes mark the shot for next Update.
    unsigned probe(int x, int y, bool mark = true);
    unsigned previewProbe(int x, int y) const;
    void stop(); // Tutorial state62 zeros native +24/+28/+32/+36.
    float x() const { return x_; }
    float y() const { return y_; }
    float vx() const { return vx_; }
    float vy() const { return vy_; }
    float maximumX() const { return maximumX_; }
    float maximumY() const { return maximumY_; }
    float frame() const { return frame_; }
    unsigned eggType() const { return eggType_; }
    Phase phase() const { return phase_; }
    bool alive() const { return alive_; }
    bool shotPending() const { return shotPending_; }
    Point carryCenter() const;
    Bounds collisionBounds() const { return bounds_; }
private:
    float x_ = 0, y_ = 570, vx_ = 0, vy_ = -20;
    float maximumX_ = 0, maximumY_ = 1, frame_ = 0;
    unsigned eggType_ = 1;
    Phase phase_ = Phase::Arriving;
    Bounds bounds_;
    bool alive_ = true, shotPending_ = false, boundsValid_ = false;
};
