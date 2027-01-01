#include "common_gameplay_effects.h"
#include "stomped_score.h"

std::pair<int,int> gameplayCellOrigin(const StompedGrid& grid,int width,EggCellPosition cell)
{
    return {250-width/2+cell.column*33+(cell.row%2?16:0),int(double(grid.originY)+cell.row*33)};
}
std::pair<int,int> gameplayCellCenter(const StompedGrid& grid,int width,EggCellPosition cell)
{
    const auto xy=gameplayCellOrigin(grid,width,cell);return {xy.first+16,xy.second+16};
}

std::optional<std::pair<int,int>> gameplayScorePosition(const ScoreAward& award,const EggResolution* resolution,
    const StompedGrid& grid,int width,std::pair<int,int> fallback)
{
    using Kind=ScoreAward::Kind;
    if(award.kind==Kind::Baby) {
        const auto xy=gameplayCellOrigin(grid,width,award.cell);
        return std::pair<int,int>{xy.first+16,xy.second+6};
    }
    if(award.kind!=Kind::Match&&award.kind!=Kind::Bomb) { return fallback; }
    if(!resolution) { return std::nullopt; }
    std::int64_t x=0,y=0,count=0;
    const auto collect=[&](EggCellPosition cell) {
        const auto xy=gameplayCellOrigin(grid,width,cell);
        x+=xy.first;y+=xy.second;++count;
    };
    if(award.kind==Kind::Bomb) { for(const auto cell:resolution->bombTargets) { collect(cell); } }
    else { for(const auto& egg:resolution->matched) { collect(egg.position); } }
    if(!count) { return std::nullopt; }
    return std::pair<int,int>{int(x/count),int(y/count)};
}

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

void CommonGameplayEffects::resolveDestruction(std::optional<EggCellPosition> impact,const EggResolution& resolution,
    const StompedGrid& grid,int width,const Sound& sound,
    const std::function<void(const RemovedEgg&)>& destroyTarget)
{
    if(!impact) {
        for(const auto& egg:resolution.matched) { destroyTarget(egg); }
        return;
    }
    const auto explode=[&](EggCellPosition cell,bool large) {
        const auto [x,y]=gameplayCellCenter(grid,width,cell);
        explosions.emplace_back(x,y,large);explosions.back().drawOrder=nextOrder++;
        explosions.back().update();
    };
    explode(*impact,true);
    for(const auto cell:resolution.bombTargets) {
        explode(cell,false);if(sound) { sound("explosion"); }
        const auto egg=std::find_if(resolution.matched.begin(),resolution.matched.end(),[&](const auto& value) {
            return value.position.column==cell.column&&value.position.row==cell.row;
        });
        if(egg!=resolution.matched.end()) { destroyTarget(*egg); }
    }
}

void CommonGameplayEffects::detach(const EggResolution& resolution,GridDynamites& attached,
    const StompedGrid& grid,int width,std::vector<FallingEgg>& falling,
    const EggDebris::NextRandom& next)
{
    for(const auto& egg:resolution.detached) {
        falling.emplace_back(egg,grid,width);falling.back().sceneOrder=nextOrder++;
        removeDynamite(attached,grid,width,egg.position,false,next);
    }
}
