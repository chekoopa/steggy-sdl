#pragma once

#include "stomped_score.h"

// Endless vtable+176 = 0x404C30. Its Easy divisor is five, unlike Stomped.
// Tutorial suppresses score/popup callbacks but retains common combo changes.
// Loss has no score-callback guard: late native events can still score.
class EndlessScore {
    friend struct StompedSnapshotCodec;
public:
    explicit EndlessScore(int difficulty, bool tutorial = false);
    static std::uint32_t calculate(unsigned base, unsigned detached, int comboIndex,
        int difficulty, bool allowCombo = true, unsigned multiplierMask = 0);
    std::uint32_t resolveShot(const EggResolution& resolution, unsigned type, unsigned multiplierMask = 0);
    std::uint32_t resolveBomb(const EggResolution& resolution, unsigned multiplierMask = 0);
    std::uint32_t awardPointBonus(unsigned type, unsigned multiplierMask = 0);
    std::uint32_t awardWhirley(unsigned multiplierMask = 0);
    std::int32_t total() const;
    int comboIndex() const { return comboIndex_; }
    int bestCombo() const { return bestCombo_; }
    int rank() const { return rank_; }
    int difficulty() const { return difficulty_; }
    bool rankChanged() const { return rankChanged_; }
    bool takeRankChanged() { const bool changed=rankChanged_; rankChanged_=false; return changed; }
    const std::vector<ScoreAward>& lastAwards() const { return awards_; }
private:
    std::uint32_t record(unsigned base, unsigned detached, bool allowCombo,
        unsigned mask, ScoreAward::Kind kind, EggCellPosition cell = {});
    void add(std::uint32_t points);
    int difficulty_, comboIndex_ = -1, bestCombo_ = 0, rank_ = 0;
    std::uint32_t total_ = 0;
    bool tutorial_ = false, rankChanged_ = false;
    std::vector<ScoreAward> awards_;
};
