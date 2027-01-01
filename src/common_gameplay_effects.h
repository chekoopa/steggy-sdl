#pragma once
#include "egg_effects.h"
#include "egg_resolution.h"
#include "grid_objects.h"
#include <algorithm>
#include <optional>
#include <utility>

// Local native field geometry; preserve truncation after adding row offset.
std::pair<int,int> gameplayCellOrigin(const StompedGrid&,int width,EggCellPosition);
std::pair<int,int> gameplayCellCenter(const StompedGrid&,int width,EggCellPosition);

struct ScoreAward;
// Match/bomb awards require nonempty resolver targets; other awards use
// the caller's mode-specific fallback, except the baby cell offset.
std::optional<std::pair<int,int>> gameplayScorePosition(const ScoreAward&,const EggResolution*,
    const StompedGrid&,int width,std::pair<int,int> fallback);

// Borrowed common gameplay state. Modes retain ownership and archive layout.
struct CommonGameplayEffects {
    EggDebris& debris;
    std::vector<EggShellFragment>& shells;
    std::vector<EggExplosion>& explosions;
    std::vector<FallingDynamite>& dynamites;
    std::uint64_t& nextOrder;
    template<class Game> static CommonGameplayEffects from(Game& game) {
        return {game.debris_,game.shells_,game.explosions_,game.fallingDynamites_,game.nextSceneOrder_};
    }
    using Sound=std::function<void(const char*)>;
    void destroy(int x,int y,std::uint32_t cell,unsigned mask,const EggDebris::NextRandom&,
        const Sound&,const std::function<void()>& collect={});
    void removeDynamite(GridDynamites&,const StompedGrid&,int width,EggCellPosition,bool destroyed,
        const EggDebris::NextRandom&);
    // Matched cells, or initial blast then each occupied target in resolver order.
    // Initial sound/Tank reaction and scoring remain at their caller sites.
    void resolveDestruction(std::optional<EggCellPosition>,const EggResolution&,const StompedGrid&,int width,
        const Sound&,const std::function<void(const RemovedEgg&)>& destroyTarget);
    void detach(const EggResolution&,GridDynamites&,const StompedGrid&,int width,
        std::vector<FallingEgg>&,const EggDebris::NextRandom&);
    void updateAnimations();
};

template<class List,class Expired> void advanceGameplayEffects(List& list,Expired expired)
{
    list.erase(std::remove_if(list.begin(),list.end(),[&](auto& item) {
        if(item.update()) { return false; }
        expired(item);return true;
    }),list.end());
}

template<class List> void advanceGameplayEffects(List& list)
{
    advanceGameplayEffects(list,[](const auto&) {});
}
