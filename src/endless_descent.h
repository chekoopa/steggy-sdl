#pragma once

// Endless's adaptive descent controller, 0x435CD0 / 0x435D20. Its bounds
// apply to the cached bottom after adding grid Y and truncating to an int.
// The host owns pause and the separate movement gate after the first shot.
class EndlessDescent {
public:
    enum class Change { None, Faster, Slower };
    float rate() const { return rate_; }
    int cooldown() const { return cooldown_; }
    void setRate(float rate); // Literal Tutorial/bonus override; zero is allowed.
    Change update(float gridY, int cachedBottom);
private:
    float rate_ = 0.04f;
    int cooldown_ = 0; // Interval is 100; the first observation is not delayed.
};
