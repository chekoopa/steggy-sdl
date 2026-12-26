#pragma once

struct StompedSnapshotCodec;

#include <optional>
#include <utility>
#include <vector>

struct SlingPoint { int x, y; };
struct SlingSegment { SlingPoint from, to; };
struct SlingHand { int x, y; unsigned frame; };

// 0x401A10 and 0x401D30: stretched bands, hand frame and release tracking.
class SlingshotMotion {
    friend struct StompedSnapshotCodec;
public:
    using EggPosition = std::pair<float,float>;
    void aim(int angle);
    void setVerticalOffset(int offset) { vertical_ = offset; }
    void fire(float velocityX, float velocityY);
    void update();
    void endFlight() { following_ = false; }
    bool following() const { return following_; }
    std::pair<float,float> recoil() const { return {recoilX_,recoilY_}; }
    unsigned handFrame() const;
    SlingHand hand(std::optional<EggPosition> loaded);
    std::vector<SlingSegment> loadedBands(int centerX, std::optional<EggPosition> loaded) const;
    std::vector<SlingSegment> releasedBands(int centerX, std::optional<EggPosition> flying);
private:
    std::pair<int,int> contactOffset() const;
    int angle_ = 0, handX_ = 250, handY_ = 507, vertical_ = 0;
    float recoilX_ = 0, recoilY_ = 0;
    bool following_ = false;
};

// 0x436A40: stamp the original 1x12 RubberBand brush at every Bresenham point.
std::vector<SlingPoint> rasterBand(const SlingSegment& segment);
