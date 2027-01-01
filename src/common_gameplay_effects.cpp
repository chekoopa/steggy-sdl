#include "common_gameplay_effects.h"

void CommonGameplayEffects::destroy(int x,int y,std::uint32_t cell,unsigned mask,
    const EggDebris::NextRandom& next,const Sound& sound,const std::function<void()>& collect)
{
    debris.destroy(x,y,cell,mask,next,[this] { return nextOrder++; },collect);
    if((cell&0x100u)&&sound) { sound("mama1"); }
    const auto type=cell&255;
    if(type>=1&&type<=20) {
        for(unsigned piece=0;piece<4;++piece) {
            shells.emplace_back(x,y,type,piece);shells.back().drawOrder=nextOrder++;
            if(!shells.back().update()) { shells.pop_back(); }
        }
    }
}
void CommonGameplayEffects::removeDynamite(GridDynamites& attached,const StompedGrid& grid,int width,
    EggCellPosition cell,bool destroyed,const EggDebris::NextRandom& next)
{
    const auto dynamite=attached.take(cell);if(!dynamite) { return; }
    const auto xy=GridDynamites::world(*dynamite,grid,width);
    if(destroyed) {
        constexpr float speeds[]={0.15f,0.25f,0.3f,0.35f,0.5f};
        explosions.emplace_back(xy.first,xy.second,false,speeds[next()%5]);
        explosions.back().drawOrder=nextOrder++;explosions.back().update();
    }else {
        dynamites.emplace_back(xy.first,xy.second,dynamite->frame);
        dynamites.back().drawOrder=nextOrder++;
        if(!dynamites.back().update()) { dynamites.pop_back(); }
    }
}
void CommonGameplayEffects::updateAnimations()
{
    advanceGameplayEffects(explosions);advanceGameplayEffects(shells);advanceGameplayEffects(dynamites);
}
