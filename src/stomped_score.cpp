#include "stomped_score.h"

#include <algorithm>
#include <limits>
#include <stdexcept>

std::string ScoreAward::text() const
{
    auto label = "+"+std::to_string(basePoints);
    if (multiplierMask&2) { label += "x2"; }
    if (multiplierMask&4) { label += "x3"; }
    if (multiplierMask&8) { label += "x4"; }
    return label;
}
std::uint64_t StompedScore::record(unsigned base, unsigned detached, int comboIndex, bool allowCombo,
    unsigned mask, ScoreAward::Kind kind, EggCellPosition cell)
{
    const auto unmultiplied = calculate(base,detached,comboIndex,difficulty_,allowCombo);
    awards_.push_back({kind,cell,unmultiplied,mask});
    return calculate(base,detached,comboIndex,difficulty_,allowCombo,mask);
}

StompedScore::StompedScore(int difficulty) : difficulty_(difficulty)
{
    if (difficulty < 1 || difficulty > 3) { throw std::invalid_argument("Unsupported Stomped score difficulty"); }
}
std::uint64_t StompedScore::calculate(unsigned base, unsigned detached, int comboIndex,
    int difficulty, bool allowCombo, unsigned multiplierMask)
{
    if (base > 1500 || detached > 1500 || difficulty < 1 || difficulty > 3) {
        throw std::invalid_argument("Unsupported Stomped score event");
    }
    std::uint64_t value = detached ? std::uint64_t(base)*detached : base;
    constexpr unsigned comboBonuses[] = {3,4,6,8,10,15};
    if (allowCombo && comboIndex >= 2 && comboIndex <= 7) { value += comboBonuses[comboIndex-2]; }
    if (difficulty == 1) { value = std::max(std::uint64_t(1),value/2); }
    else if (difficulty == 3) { value *= 2; }
    value *= 10;
    // Independent active bonus bits combine multiplicatively; duplicate effects share one bit.
    if (multiplierMask & 2) { value *= 2; }
    if (multiplierMask & 4) { value *= 3; }
    if (multiplierMask & 8) { value *= 4; }
    return value;
}
void StompedScore::add(std::uint64_t points)
{
    if (points > std::numeric_limits<std::uint64_t>::max()-total_) { throw std::overflow_error("Stomped score overflow"); }
    total_ += points;
}
std::uint64_t StompedScore::resolveShot(const EggResolution& resolution, unsigned type, unsigned multiplierMask)
{
    awards_.clear();
    // Special eggs return before the ordinary match callback in 0x417BD0.
    if (type == 0 || type >= 18 || clearing_) { return 0; }
    if (resolution.matched.size()+resolution.detached.size() > StompedGrid::columns*StompedGrid::rows) {
        throw std::invalid_argument("Stomped score removal list exceeds the grid");
    }
    if (resolution.matched.size() < 3) { comboIndex_ = -1; return 0; }
    std::uint64_t points = 0;
    // 0x415A20 awards each bonus baby before 0x404F40 increments the combo index.
    for (const auto& egg : resolution.matched) {
        if (egg.cell & 0x100u) { points += record(25,0,comboIndex_,true,multiplierMask,ScoreAward::Kind::Baby,egg.position); }
    }
    const int next = comboIndex_+1;
    const int newCombo = next >= 8 ? -1 : next;
    points += record(unsigned(resolution.matched.size()),unsigned(resolution.detached.size()),
        newCombo,true,multiplierMask,ScoreAward::Kind::Match);
    add(points);
    bestCombo_ = std::max(bestCombo_,next);
    comboIndex_ = newCombo;
    return points;
}
std::uint64_t StompedScore::resolveBomb(const EggResolution& resolution, unsigned multiplierMask)
{
    awards_.clear();
    if (clearing_) { return 0; }
    if (resolution.bombHits > 18 || resolution.matched.size() > resolution.bombHits) {
        throw std::invalid_argument("Unsupported Stomped blast result");
    }
    std::uint64_t points = 0;
    for (const auto& egg : resolution.matched) {
        if (egg.cell & 0x100u) { points += record(25,0,comboIndex_,true,multiplierMask,ScoreAward::Kind::Baby,egg.position); }
    }
    // Stomped's virtual +208 is a no-op: bombs preserve the combo, including on an empty blast.
    // 0x418100 scores BEFORE detachment, using raw=10*occupied hits, allowCombo=true.
    if (resolution.bombHits) { points += record(10*resolution.bombHits,0,comboIndex_,true,multiplierMask,ScoreAward::Kind::Bomb); }
    add(points);
    return points;
}
std::uint64_t StompedScore::awardPointBonus(unsigned type, unsigned multiplierMask)
{
    awards_.clear();
    if (type < 8 || type > 10) { throw std::invalid_argument("Unsupported Stomped point bonus"); }
    if (clearing_) { return 0; }
    // 0x4038D0 calls the score callback with raw 5/10/15, detached=0, allowCombo=false.
    const auto points = record((type-7)*5,0,comboIndex_,false,multiplierMask,ScoreAward::Kind::Point);
    add(points);
    return points;
}
void StompedScore::beginClear()
{
    clearing_ = true;
    bonusGiven_ = false;
    comboIndex_ = -1;
}
std::uint64_t StompedScore::awardClearBonus()
{
    awards_.clear();
    if (!clearing_ || bonusGiven_) { return 0; }
    const auto points = record(100,0,comboIndex_,true,0,ScoreAward::Kind::Clear);
    add(points);
    bonusGiven_ = true;
    return points;
}
