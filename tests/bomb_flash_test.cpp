#include "bomb_flash.h"
#include <iostream>
#include <limits>
#include <stdexcept>
namespace {
void expect(bool v,const char* s) { if(!v) { throw std::runtime_error(s); } }
void timeline(std::uint32_t original) {
    BombFlash flash(original);unsigned changes=0;
    expect(flash.active()&&!flash.visible()&&flash.type()==0&&flash.state().originalType==original&&
        flash.state().remaining==175&&flash.state().toggleTicks==15&&flash.state().bomb,"Native flash constructor state differs");
    for(int tick=1;tick<=175;++tick) {
        const auto result=flash.update();const bool bomb=((tick/15)%2)==0;
        expect(result.active&&!result.expired&&flash.active()&&flash.state().remaining==175-tick,"Flash ended before signed remaining became negative");
        expect(flash.state().bomb==bomb&&flash.bomb()==bomb&&flash.visible()==!bomb&&flash.type()==(bomb?0:original),"Native 15-update loaded type/bolt phase differs");
        expect(flash.state().toggleTicks==15-tick%15,"Native toggle counter differs between phase boundaries");
        if(tick%15==0) {
            ++changes;expect(result.toggled&&result.loadedType&&*result.loadedType==(bomb?0:original),"Flash did not write loaded type on toggle boundary");
        } else { expect(!result.toggled&&!result.loadedType,"Flash rewrote the loaded egg outside native toggle boundaries"); }
        const auto before=flash.state();for(int read=0;read<4;++read) { (void)flash.visible();(void)flash.type(); }
        expect(before.remaining==flash.state().remaining&&before.toggleTicks==flash.state().toggleTicks,"Draw queries advanced the flash clock");
    }
    expect(changes==11&&flash.visible()&&flash.state().remaining==0&&flash.state().toggleTicks==5,"Tick175 did not retain the final original-egg/bolt phase");
    const auto expired=flash.update();
    expect(!expired.active&&expired.expired&&!expired.toggled&&expired.loadedType&&*expired.loadedType==0&&
        !flash.active()&&!flash.visible()&&!flash.bomb()&&flash.type()==0&&flash.state().remaining==-1&&flash.state().toggleTicks==4,
        "Update176 did not combine native false return with destructor-forced bomb");
    const auto inert=flash.update();expect(!inert.active&&!inert.expired&&!inert.toggled&&!inert.loadedType&&flash.state().remaining==-1,"Expired flash replayed output or advanced clocks");
}
void savedState() {
    const BombFlash::State state{161,true,1,0xf1234567u};BombFlash restored(state);
    expect(restored.state().remaining==161&&restored.type()==0&&!restored.visible(),"Saved flash initialization replayed constructor state");
    const auto result=restored.update();expect(result.active&&result.toggled&&result.loadedType==0xf1234567u&&restored.state().remaining==160&&
        !restored.state().bomb&&restored.visible()&&restored.state().toggleTicks==15,"Saved flash lost original full DWORD or toggle ordering");
    BombFlash boundary(BombFlash::State{0,true,1,7});const auto ended=boundary.update();
    expect(ended.toggled&&ended.expired&&!ended.active&&ended.loadedType==0&&boundary.state().remaining==-1&&!boundary.state().bomb,"Expiry failed to override a simultaneous original-type toggle");
    BombFlash zeroType(BombFlash::State{10,false,2,0});expect(zeroType.visible()&&zeroType.type()==0,"Bolt visibility was incorrectly inferred from egg type instead of flash flag");
    BombFlash negative(BombFlash::State{-2,false,-3,19});const auto dead=negative.update();
    expect(dead.toggled&&dead.expired&&dead.loadedType==0&&negative.state().remaining==-3&&negative.state().toggleTicks==15,"Signed native countdown restore was clamped or treated unsigned");
}
void signedWrap() {
    const auto low=std::numeric_limits<std::int32_t>::min();const auto high=std::numeric_limits<std::int32_t>::max();
    BombFlash flash(BombFlash::State{low,true,low,5});const auto result=flash.update();
    expect(result.active&&!result.expired&&!result.toggled&&!result.loadedType&&flash.state().remaining==high&&flash.state().toggleTicks==high,
        "Native signed timer decrement failed DWORD wrap semantics");
}
}
int main() {
    try { for(const std::uint32_t type:{0u,1u,19u,0xf1234567u}) { timeline(type); }savedState();signedWrap();
        std::cout<<"Native Thunderbolt 15-tick toggles, signed175/176 expiry, saved-state/full-type and passive Draw queries passed\n";return 0;
    } catch(const std::exception& e) { std::cerr<<e.what()<<'\n';return 1; }
}
