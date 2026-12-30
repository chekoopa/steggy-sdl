#include "time_trial_motion.h"
#include "grid_entrance.h"
#include <cmath>
#include <stdexcept>

TimeTrialMotion::TimeTrialMotion(int targetY) : target_(targetY)
{
    if(targetY < -10000 || targetY > 10000) { throw std::invalid_argument("Unsupported Time Trial entry target"); }
}
void TimeTrialMotion::updateEntrance(StompedGrid& grid) { ready_=updateGridEntrance(grid,target_,ready_); }
void TimeTrialMotion::updatePlaying(StompedGrid& grid,int cachedBottom,int limit)
{
    if(!std::isfinite(grid.originY) || std::abs(grid.originY)>10000 || limit < -10000 || limit > 10000 ||
        cachedBottom < -10000 || cachedBottom > 10000) { throw std::invalid_argument("Unsupported Time Trial geometry"); }
    if(grid.originY<=30.f) { grid.originY+=1.f; }
    if(cachedBottom>limit) {
        grid.originY=float(double(grid.originY)-double((cachedBottom-limit)/3));
        target_=int(grid.originY);
    }
}
