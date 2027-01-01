#pragma once
#include "stomped_score.h"

// Fossil callback vtable+176 = 0x408020. Ordinary mode fixes difficulty2;
// the callback retains common Easy/Hard scaling for imported/scripted state.
class FossilScore {
public:
    explicit FossilScore(int difficulty = 2, bool tutorial = false);
    static std::uint32_t calculate(unsigned base, unsigned detached, int comboIndex,
        int difficulty, bool allowCombo = true, unsigned multiplierMask = 0);
    std::uint32_t resolveShot(const EggResolution&, unsigned type, unsigned multiplierMask = 0);
    std::uint32_t resolveBomb(const EggResolution&, unsigned multiplierMask = 0);
    std::uint32_t awardPointBonus(unsigned type, unsigned multiplierMask = 0);
    // Type50 fallen callback0x407FD0, only when owner has not lost304.
    // Collection resets current combo, retaining best; round setup does not.
    void beginCollection() { comboIndex_=-1; }
    // Native hold200 event, raw100/100/200; popup Kind::Clear, current combo.
    std::uint32_t awardFragment(int part, unsigned multiplierMask = 0);
    // Rex bypasses popup/multiplier/Tutorial callback and adds10000 once.
    std::uint32_t awardCompletionBonus();
    std::int32_t total() const;
    int difficulty() const { return difficulty_; }
    int comboIndex() const { return comboIndex_; }
    int bestCombo() const { return bestCombo_; }
    int rank() const { return rank_; }
    bool rankChanged() const { return rankChanged_; }
    bool takeRankChanged() { const bool changed=rankChanged_;rankChanged_=false;return changed; }
    bool completionBonusGiven() const { return completionBonusGiven_; }
    const std::vector<ScoreAward>& lastAwards() const { return awards_; }
private:
    friend struct StompedSnapshotCodec;
    std::uint32_t record(unsigned base,unsigned detached,bool allowCombo,unsigned mask,
        ScoreAward::Kind kind,EggCellPosition cell = {});
    void add(std::uint32_t points);
    int difficulty_,comboIndex_=-1,bestCombo_=0,rank_=0;
    std::uint32_t total_=0;
    bool tutorial_=false,rankChanged_=false,completionBonusGiven_=false;
    std::vector<ScoreAward> awards_;
};
