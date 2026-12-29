#pragma once
#include <utility>

// 0x40FA80: Grind or the last shot enables two MT draws. Grid danger alone
// does not translate the field unless the optional danger-line effect is on.
template<class Next> std::pair<int,int> fieldShakeOffset(bool gameOver, bool grinding, int remaining, const Next& next, bool dangerShake = false)
{
    if (gameOver || (!grinding && remaining != 1 && !dangerShake)) { return {0,0}; }
    const int x = int(next()&1u)-1;
    const int y = int(next()&1u)-1;
    return {x,y};
}
