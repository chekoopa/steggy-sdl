#include "fossil_score.h"
#include <algorithm>
#include <stdexcept>

namespace {
void validateCounts(const EggResolution& r)
{
    if(r.matched.size()+r.detached.size()>StompedGrid::columns*StompedGrid::rows) {
        throw std::invalid_argument("Fossil score removal list exceeds the grid");
    }
}
}
FossilScore::FossilScore(int difficulty,bool tutorial) : difficulty_(difficulty),tutorial_(tutorial)
{
    if(difficulty<1 || difficulty>3) { throw std::invalid_argument("Unsupported Fossil score difficulty"); }
}
std::uint32_t FossilScore::calculate(unsigned base,unsigned detached,int comboIndex,int difficulty,bool allowCombo,unsigned mask)
{
    // 0x40805C..0x40816E equals Stomped's per-event arithmetic, including
    // Easy division by2. Within the shared1500-cell bounds the largest award
    // is1,080,007,200, so the helper's wider intermediates have identical bits.
    return std::uint32_t(StompedScore::calculate(base,detached,comboIndex,difficulty,allowCombo,mask));
}
std::int32_t FossilScore::total() const
{
    return std::int32_t(total_<=0x7fffffffu?std::int64_t(total_):std::int64_t(total_)-0x100000000ll);
}
void FossilScore::add(std::uint32_t points)
{
    total_+=points; // 0x4081E7 and Rex0x42D4E4 are wrapping DWORD additions.
    constexpr std::int32_t thresholds[]={0,1500,2500,5000,8000,12000,16000,20000,25000,30000,
        37000,50000,65000,70000,85000,100000,120000,150000,180000,200000};
    const int previous=rank_;
    for(unsigned i=0;i<20;++i) { if(total()>thresholds[i]) { rank_=int(i); } }
    if(rank_!=previous) { rankChanged_=true; }
}
std::uint32_t FossilScore::record(unsigned base,unsigned detached,bool allowCombo,unsigned mask,ScoreAward::Kind kind,EggCellPosition cell)
{
    // Native app+4244 returns before the popup, total and rank paths.
    if(tutorial_) { return 0; }
    const auto unmultiplied=calculate(base,detached,comboIndex_,difficulty_,allowCombo);
    const auto points=calculate(base,detached,comboIndex_,difficulty_,allowCombo,mask);
    awards_.push_back({kind,cell,unmultiplied,mask});add(points);return points;
}
std::uint32_t FossilScore::resolveShot(const EggResolution& r,unsigned type,unsigned mask)
{
    awards_.clear();
    if(type==0 || type>=18) { return 0; }
    validateCounts(r);
    if(r.matched.size()<3) { comboIndex_=-1;return 0; }
    std::uint32_t points=0;
    for(const auto& egg:r.matched) {
        if(egg.cell&0x100u) { points+=record(25,0,true,mask,ScoreAward::Kind::Baby,egg.position); }
    }
    const int next=comboIndex_+1;bestCombo_=std::max(bestCombo_,next);comboIndex_=next>=8?-1:next;
    points+=record(unsigned(r.matched.size()),unsigned(r.detached.size()),true,mask,ScoreAward::Kind::Match);return points;
}
std::uint32_t FossilScore::resolveBomb(const EggResolution& r,unsigned mask)
{
    awards_.clear();validateCounts(r);
    if(r.bombHits>18 || r.matched.size()>r.bombHits) { throw std::invalid_argument("Unsupported Fossil blast result"); }
    std::uint32_t points=0;
    for(const auto& egg:r.matched) {
        if(egg.cell&0x100u) { points+=record(25,0,true,mask,ScoreAward::Kind::Baby,egg.position); }
    }
    // Fossil+208 modifies impulse, not the common combo; dropped cells do not
    // multiply the bomb's raw10 points per occupied target.
    if(r.bombHits) { points+=record(10*r.bombHits,0,true,mask,ScoreAward::Kind::Bomb); }
    return points;
}
std::uint32_t FossilScore::awardPointBonus(unsigned type,unsigned mask)
{
    awards_.clear();if(type<8 || type>10) { throw std::invalid_argument("Unsupported Fossil point bonus"); }
    return record((type-7)*5,0,false,mask,ScoreAward::Kind::Point);
}
std::uint32_t FossilScore::awardFragment(int part,unsigned mask)
{
    awards_.clear();if(part<1 || part>3) { throw std::invalid_argument("Unsupported Fossil fragment bonus"); }
    return record(part==3?200:100,0,true,mask,ScoreAward::Kind::Clear);
}
std::uint32_t FossilScore::awardCompletionBonus()
{
    awards_.clear();if(completionBonusGiven_) { return 0; }
    completionBonusGiven_=true;add(10000);return 10000;
}
