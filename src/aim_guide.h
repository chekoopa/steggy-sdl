#pragma once

struct StompedSnapshotCodec;

#include "egg_flight.h"
#include "slingshot.h"

// 0x401ED0/0x4022F0/0x402C10: short arrow and animated reflected lightbulb strip.
class AimGuide {
    friend struct StompedSnapshotCodec;
public:
    void update(bool lightbulb);
    int extension() const { return extension_; }
    unsigned red() const { return red_; }
    unsigned cyan() const { return cyan_; }
    bool extended(int pointerY) const { return pointerY <= 420 && extension_ != 0; }
    int cutoff(int pointerY) const { return pointerY+extension_-16; }
    void recordEnd(float y, int pointerY) { terminalOffset_ = int(double(y)-pointerY); }
    static std::vector<SlingPoint> shortArrow(int centerX, int angle, int pointerX, int pointerY);
    static std::vector<SlingPoint> reflectedStrip(const EggAimTrace& trace);
private:
    int extension_ = 0, terminalOffset_ = 0;
    unsigned red_ = 255, cyan_ = 0;
};
