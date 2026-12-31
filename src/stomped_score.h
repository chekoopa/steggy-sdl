#pragma once

struct StompedSnapshotCodec;

#include "egg_resolution.h"
#include <string>

struct ScoreAward {
    enum class Kind { Match, Baby, Bomb, Point, Clear, Whirley };
    Kind kind;
    EggCellPosition cell;
    std::uint64_t basePoints;
    unsigned multiplierMask;
    std::string text() const;
};

// Ordinary Stomped awards, 0x417BD0 -> 0x404F40 -> 0x40F0C0.
class StompedScore {
    friend struct StompedSnapshotCodec;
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
    const std::vector<ScoreAward>& lastAwards() const { return awards_; }
private:
    void add(std::uint64_t points);
    std::uint64_t record(unsigned base, unsigned detached, int comboIndex, bool allowCombo,
        unsigned mask, ScoreAward::Kind kind, EggCellPosition cell = {});
    int difficulty_, comboIndex_ = -1, bestCombo_ = 0;
    std::uint64_t total_ = 0;
    bool clearing_ = false, bonusGiven_ = false;
    std::vector<ScoreAward> awards_;
};
