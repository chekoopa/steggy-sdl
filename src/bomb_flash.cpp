#include "bomb_flash.h"

namespace {
std::int32_t decrement(std::int32_t value) {
    const auto raw=std::uint32_t(value)-1u;
    return std::int32_t(raw<=0x7fffffffu?std::int64_t(raw):std::int64_t(raw)-0x100000000ll);
}
}
BombFlash::BombFlash(std::uint32_t originalType) { state_.originalType=originalType; }
BombFlash::Update BombFlash::update()
{
    if(!active_) { return {false,false,false,{}}; }
    Update result;
    state_.toggleTicks=decrement(state_.toggleTicks);
    if(state_.toggleTicks<=0) {
        state_.toggleTicks=15;state_.bomb=!state_.bomb;
        result.toggled=true;result.loadedType=state_.bomb?0:state_.originalType;
    }
    state_.remaining=decrement(state_.remaining);
    if(state_.remaining<0) {
        // Native false return is followed by 0x407E60 destruction, which
        // forces a bomb even when the last visible phase was the original egg.
        active_=false;result.active=false;result.expired=true;result.loadedType=0;
    }
    return result;
}
