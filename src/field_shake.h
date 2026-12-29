#pragma once
#include <utility>

// 0x40FA80: two app MT draws per rendered frame, before the generic game draw.
template<class Next> std::pair<int,int> fieldShakeOffset(bool gameOver, bool grinding, int remaining, const Next& next)
{
    if (gameOver || (!grinding && remaining != 1)) { return {0,0}; }
    const int x = int(next()&1u)-1;
    const int y = int(next()&1u)-1;
    return {x,y};
}
