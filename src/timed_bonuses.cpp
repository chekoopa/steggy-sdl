#include "timed_bonuses.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

void TimedBonuses::collect(const RemovedEgg& egg, const StompedGrid& grid, int width, std::uint64_t drawOrder)
{
    collectTo(egg,grid,width,250+width/2,190,drawOrder);
}
void TimedBonuses::collectTo(const RemovedEgg& egg, const StompedGrid& grid, int width, int targetX, int targetY, std::uint64_t drawOrder)
{
    const auto type = (egg.cell >> 9) & 15;
    if (type == 0 || !supports(type)) { return; }
    const auto p = egg.position;
    if (p.column < 0 || p.column >= StompedGrid::columns || p.row < 0 || p.row >= StompedGrid::rows ||
        width < 57 || width > 490 || !std::isfinite(grid.originY) || std::abs(grid.originY) > 10000) {
        throw std::invalid_argument("Unsupported timed bonus collection geometry");
    }
    const int x = 250-width/2 + p.column*33 + (p.row%2 ? 16 : 0) + 16;
    const int y = int(double(grid.originY)+p.row*33) + 6;
    collections_.push_back({float(x),float(y),float(double(targetX-x)*double(0.05f)),
        float(double(targetY-y)*double(0.05f)),20,type,drawOrder});
}
std::vector<BonusScoreAward> TimedBonuses::updateActive(unsigned radiusLimit)
{
    if (radiusLimit != 45 && radiusLimit != 65) { throw std::invalid_argument("Unsupported native bonus orbit radius"); }
    std::vector<BonusScoreAward> awards;
    mask_ = 0;
    for (auto& effect : effects_) {
        // 0x4038D0 caps at 65; mode zero (Stomped) further caps at 45.
        effect.radius = std::min(radiusLimit,effect.radius+1);
        --effect.remaining;
        if (effect.remaining < 0) { continue; }
        // 0x4038D0 invokes scoring and returns false immediately for IDs 8..10.
        // 0x406AA0 ORs each surviving flag only after that effect's Update returns.
        if (effect.type >= 8) {
            awards.push_back({effect.type,mask_});
            effect.remaining = -1;
            continue;
        }
        mask_ |= 1u << (effect.type-1);
        if (effect.remaining < 500 && --effect.blinkTicks <= 0) {
            effect.blinkTicks = 15;
            effect.visible = !effect.visible;
        }
    }
    effects_.erase(std::remove_if(effects_.begin(),effects_.end(),
        [](const TimedBonusEffect& effect) { return effect.remaining < 0; }),effects_.end());
    return awards;
}
void TimedBonuses::updateScene()
{
    angle_ = (angle_+1) % 360;
    for (auto& icon : collections_) {
        if (--icon.ticks == 0) {
            constexpr int durations[] = {0,6000,3000,3000,3000,400,33,33,150,300,450};
            effects_.push_back({durations[icon.type],0,0,nextOffset_,true,icon.type});
            nextOffset_ = (nextOffset_+20) % 360;
        } else {
            icon.x += icon.vx;
            icon.y += icon.vy;
        }
    }
    collections_.erase(std::remove_if(collections_.begin(),collections_.end(),
        [](const TimedBonusCollection& icon) { return icon.ticks == 0; }),collections_.end());
}
void TimedBonuses::clearEffects()
{
    effects_.clear();
    mask_ = 0;
}
std::pair<int,int> TimedBonuses::orbitPosition(const TimedBonusEffect& effect, int centerX, int centerY) const
{
    const double radians = double(3.1415925f) * ((angle_+effect.offset)%360) / 180.0;
    const float s = float(std::sin(radians)), c = float(-std::cos(radians));
    // 0x403BA0 passes these as image top-left coordinates, without subtracting half-size.
    return {int(centerX+double(s)*effect.radius),int(centerY+double(c)*effect.radius)};
}
