#pragma once

#include "egg_resolution.h"

// Ordinary Stomped awards, 0x417BD0 -> 0x404F40 -> 0x40F0C0.
class StompedScore {
public:
    explicit StompedScore(int difficulty);
    static std::uint64_t calculate(unsigned base, unsigned detached, int comboIndex,
        int difficulty, bool allowCombo = true, unsigned multiplierMask = 0);
    std::uint64_t resolveShot(const EggResolution& resolution, unsigned type, unsigned multiplierMask = 0);
    std::uint64_t resolveBomb(const EggResolution& resolution, unsigned multiplierMask = 0);
    std::uint64_t awardPointBonus(unsigned type, unsigned multiplierMask = 0);
    void beginClear();
    std::uint64_t awardClearBonus();
    void startRound() { clearing_ = bonusGiven_ = false; }
    std::uint64_t total() const { return total_; }
    int comboIndex() const { return comboIndex_; }
    int bestCombo() const { return bestCombo_; }
private:
    void add(std::uint64_t points);
    int difficulty_, comboIndex_ = -1, bestCombo_ = 0;
    std::uint64_t total_ = 0;
    bool clearing_ = false, bonusGiven_ = false;
};
