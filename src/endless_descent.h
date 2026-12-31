#pragma once

// Endless's adaptive descent controller, 0x435CD0 / 0x435D20. Its bounds
// apply to the cached bottom after adding grid Y and truncating to an int.
// The host owns pause and the separate movement gate after the first shot.
class EndlessDescent {
    friend struct StompedSnapshotCodec;
public:
    enum class Change { None, Faster, Slower };
    float rate() const { return rate_; }
    int cooldown() const { return cooldown_; }
    void setRate(float rate); // Literal Tutorial/bonus override; zero is allowed.
    void whirleyShot(); // 0x435E70: changes bounds, retaining current rate/cooldown.
    void whirleyEscaped(); // 0x435EB0.
    float minimum() const { return minimum_; }
    int upperThreshold() const { return upperThreshold_; }
    Change update(float gridY, int cachedBottom);
private:
    float rate_ = 0.04f;
    float minimum_ = 0.04f;
    int upperThreshold_ = 200;
    int cooldown_ = 0; // Interval is 100; the first observation is not delayed.
};
