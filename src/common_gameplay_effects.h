#pragma once
#include "egg_effects.h"
#include "grid_objects.h"
#include <algorithm>

// Borrowed common gameplay state. Modes retain ownership and archive layout.
struct CommonGameplayEffects {
    EggDebris& debris;
    std::vector<EggShellFragment>& shells;
    std::vector<EggExplosion>& explosions;
    std::vector<FallingDynamite>& dynamites;
    std::uint64_t& nextOrder;
    using Sound=std::function<void(const char*)>;
    void destroy(int x,int y,std::uint32_t cell,unsigned mask,const EggDebris::NextRandom&,
        const Sound&,const std::function<void()>& collect={});
    void removeDynamite(GridDynamites&,const StompedGrid&,int width,EggCellPosition,bool destroyed,
        const EggDebris::NextRandom&);
    void updateAnimations();
};

template<class List> void advanceGameplayEffects(List& list)
{
    list.erase(std::remove_if(list.begin(),list.end(),[](auto& item) { return !item.update(); }),list.end());
}
