#pragma once
#include <utility>

// 0x40FA80 supplies the offset and MT budget. Danger activation follows the
// user's observation; that additional trigger is not confirmed by static RE.
template<class Next> std::pair<int,int> fieldShakeOffset(bool gameOver, bool grinding, int remaining, bool danger, const Next& next)
{
    if (gameOver || (!grinding && remaining != 1 && !danger)) { return {0,0}; }
    const int x = int(next()&1u)-1;
    const int y = int(next()&1u)-1;
    return {x,y};
}
