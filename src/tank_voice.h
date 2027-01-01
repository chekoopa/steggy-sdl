#pragma once
#include "tank.h"

// Query immediately after react(): no RNG, output or retained audio state.
inline const char* tankReactionSound(const Tank& tank)
{
    if(tank.pose()!=Tank::Pose::Speaking) { return nullptr; }
    constexpr const char* names[]={"","fireinthehole","charge","kaboom","blastit"};
    return names[tank.wordFrame()];
}
