#include "endless_score.h"
#include <algorithm>
#include <stdexcept>

namespace {
void validateCounts(const EggResolution& r)
{
    if(r.matched.size()+r.detached.size()>StompedGrid::columns*StompedGrid::rows) {
        throw std::invalid_argument("Endless score removal list exceeds the grid");
    }
}
}
EndlessScore::EndlessScore(int difficulty,bool tutorial) : difficulty_(difficulty),tutorial_(tutorial)
{
    if(difficulty<1 || difficulty>3) { throw std::invalid_argument("Unsupported Endless score difficulty"); }
}
std::uint32_t EndlessScore::calculate(unsigned base,unsigned detached,int comboIndex,
    int difficulty,bool allowCombo,unsigned mask)
{
    // Port bounds: a board has 1500 cells; native raw pickups are at most 180.
    if(base>1500 || detached>1500 || difficulty<1 || difficulty>3) {
        throw std::invalid_argument("Unsupported Endless score event");
    }
    std::uint32_t value=detached ? base*detached : base;
    constexpr unsigned bonus[]={3,4,6,8,10,15};
    if(allowCombo && comboIndex>=2 && comboIndex<=7) { value+=bonus[comboIndex-2]; }
    // 0x404CCF divides by five. Bounded event values remain nonnegative.
    if(difficulty==1) { value=std::max(1u,value/5); }
    else if(difficulty==3) { value*=2; }
    value*=10;
    if(mask&2) { value*=2; }
    if(mask&4) { value*=3; }
    if(mask&8) { value*=4; }
    return value;
}
std::int32_t EndlessScore::total() const
{
    return std::int32_t(total_<=0x7fffffffu ? std::int64_t(total_) : std::int64_t(total_)-0x100000000ll);
}
void EndlessScore::add(std::uint32_t points)
{
    total_+=points; // Native 0x404DE9 adds one dword: modulo 2^32.
    constexpr std::int32_t thresholds[]={0,1500,2500,5000,8000,12000,16000,20000,25000,30000,
        37000,50000,65000,70000,85000,100000,120000,145000,170000,200000};
    const int previous=rank_;
    // Strict signed compares; retain the old rank if no threshold is passed.
    for(unsigned i=0;i<20;++i) { if(total()>thresholds[i]) { rank_=int(i); } }
    if(rank_!=previous) { rankChanged_=true; }
}
std::uint32_t EndlessScore::record(unsigned base,unsigned detached,bool allowCombo,
    unsigned mask,ScoreAward::Kind kind,EggCellPosition cell)
{
    // Native 0x404C4E returns before presentation, total and rank in Tutorial.
    if(tutorial_) { return 0; }
    const auto unmultiplied=calculate(base,detached,comboIndex_,difficulty_,allowCombo);
    const auto points=calculate(base,detached,comboIndex_,difficulty_,allowCombo,mask);
    awards_.push_back({kind,cell,unmultiplied,mask});add(points);
    return points;
}
std::uint32_t EndlessScore::resolveShot(const EggResolution& r,unsigned type,unsigned mask)
{
    awards_.clear();
    if(type==0 || type>=18) { return 0; } // 0x417C2D: no ordinary combo callback.
    validateCounts(r);
    if(r.matched.size()<3) { comboIndex_=-1;return 0; }
    std::uint32_t points=0;
    for(const auto& egg:r.matched) {
        if(egg.cell&0x100u) { points+=record(25,0,true,mask,ScoreAward::Kind::Baby,egg.position); }
    }
    // Baby callbacks precede 0x404F40; peak 8 is stored before wrapping to -1.
    const int next=comboIndex_+1;
    bestCombo_=std::max(bestCombo_,next);comboIndex_=next>=8 ? -1 : next;
    points+=record(unsigned(r.matched.size()),unsigned(r.detached.size()),true,mask,ScoreAward::Kind::Match);
    return points;
}
std::uint32_t EndlessScore::resolveBomb(const EggResolution& r,unsigned mask)
{
    awards_.clear();validateCounts(r);
    if(r.bombHits>18 || r.matched.size()>r.bombHits) {
        throw std::invalid_argument("Unsupported Endless blast result");
    }
    std::uint32_t points=0;
    for(const auto& egg:r.matched) {
        if(egg.cell&0x100u) { points+=record(25,0,true,mask,ScoreAward::Kind::Baby,egg.position); }
    }
    // Virtual +208 adjusts descent only. Bombs preserve combo, even empty.
    // The bomb callback uses raw 10*hits and detached 0, before detachment.
    if(r.bombHits) { points+=record(10*r.bombHits,0,true,mask,ScoreAward::Kind::Bomb); }
    return points;
}
std::uint32_t EndlessScore::awardPointBonus(unsigned type,unsigned mask)
{
    awards_.clear();
    if(type<8 || type>10) { throw std::invalid_argument("Unsupported Endless point bonus"); }
    return record((type-7)*5,0,false,mask,ScoreAward::Kind::Point);
}
std::uint32_t EndlessScore::awardWhirley(unsigned mask)
{
    awards_.clear();
    // 0x441EC9..0x441ED4 passes 25,0,true without a combo mutation.
    return record(25,0,true,mask,ScoreAward::Kind::Whirley);
}
