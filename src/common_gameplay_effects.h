#pragma once
#include "egg_effects.h"
#include "egg_resolution.h"
#include "grid_objects.h"
#include <algorithm>
#include <optional>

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
    // Matched cells, or initial blast then each occupied target in resolver order.
    // Initial sound/Tank reaction and scoring remain at their caller sites.
    void resolveDestruction(std::optional<EggCellPosition>,const EggResolution&,const StompedGrid&,int width,
        const Sound&,const std::function<void(const RemovedEgg&)>& destroyTarget);
    void updateAnimations();
};

template<class List> void advanceGameplayEffects(List& list)
{
    list.erase(std::remove_if(list.begin(),list.end(),[](auto& item) { return !item.update(); }),list.end());
}
