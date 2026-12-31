#include "fossil_runtime.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace {
void expect(bool v,const char* text) { if(!v) { throw std::runtime_error(text); } }
FossilFragmentMask mask() { return {1,1,{0}}; }
bool sameRandom(EggRandom a,EggRandom b) { for(unsigned i=0;i<64;++i) { if(a.range(20)!=b.range(20) || a.fallback()!=b.fallback()) { return false; } }return true; }
bool sameSelection(EggRandom a,EggRandom b) { for(unsigned i=0;i<128;++i) { if(a.range(20)!=b.range(20)) { return false; } }return true; }
int prepare(FossilRuntime& game) {
    game.clearScriptedGrid();auto& grid=game.editField().grid;grid.originY=-50;grid.lastRow=2;
    const int columns=game.field().config.width/33;expect(columns>=3,"Native campaign fixture requires three columns");const int c=std::max(1,columns/2-1);
    grid.cells[std::size_t(c*100)]=1;grid.cells[std::size_t((c+1)*100)]=1;
    grid.cells[std::size_t((c-1)*100+1)]=50;grid.cells[std::size_t((c-1)*100+2)]=51;
    game.setScriptedReady(true);game.setGates({});game.editKroney().setDuration(100000);game.shots().reset(QueuedEgg{1,2},QueuedEgg{2,0});game.setScriptedHatch({c,0},100000000);
    for(int x=20;x<=470;++x) {
        const auto p=EggFlight::launch(250,EggFlight::aimAngle(250,x,30),1).predictLanding(grid,game.field().config.width);if(!p) { continue; }
        auto copy=grid;copy.cells[std::size_t(p->column*100+p->row)]=1;copy.lastRow=std::max(copy.lastRow,float(p->row));
        const auto r=resolveEggMatch(copy,*p,1);if(r.matched.size()==3 && r.detached.size()==2) { return x; }
    }
    throw std::runtime_error("No real campaign fragment-support trajectory");
}
void collect(FossilRuntime& game) {
    game.aim(prepare(game),30);expect(game.click().flightId.has_value(),"Campaign fixture did not launch an actual shot");
    for(unsigned i=0;i<200;++i) { game.update();if(!game.impacts().empty()) { break; } }
    expect(game.impacts().size()==1 && game.impacts().front().resolution.matched.size()==3 && game.fallingEggs().size()==2 &&
        !game.fragmentCollected(),"Actual support match did not detach both special cells before collection");
    bool sawDouble=false;
    for(unsigned i=0;i<300 && !game.fragmentCollected();++i) {
        sawDouble=sawDouble||game.bonuses().active(2);
        bool anchor=false;for(const auto& egg:game.fallingEggs()) { if(egg.type()==50) { anchor=true;expect(egg.y()<=650,"Fragment collected too late"); } }
        expect(anchor,"Detached fragment anchor vanished without collection");game.update();
    }
    expect(game.fragmentCollected() && game.collectionAlpha()==5 && game.collectionTicks()==0,"Offscreen anchor did not begin alpha5/hold0");
    expect(sawDouble && (game.field().config.part==3 ? game.bonuses().effects().empty()&&game.bonusMask()==0 : game.bonuses().active(2)),
        "Native third-part collection clear or first/second-part active-bonus retention differs");
    for(unsigned i=0;i<50;++i) { game.update(); }expect(game.collectionAlpha()==255 && game.collectionTicks()==0,"Collection old-alpha boundary differs");
    for(unsigned i=1;i<=400;++i) { game.update();expect(game.collectionTicks()==i,"Collection hold skipped a tick");
        if(i==199) { expect(!game.collectionBonusAwarded(),"Collection bonus appeared early"); }
        if(i==200) { expect(game.collectionBonusAwarded(),"Collection bonus missing at200"); }
        if(i<400) { expect(!game.museumRequested(),"Museum requested before400"); }
    }
    expect(game.museumRequested() && game.takeMuseumRequest() && !game.takeMuseumRequest(),"Museum request was absent or repeated");
    expect(game.babiesHatched()>0 && game.shots().loaded() && game.shots().feeder().held(),"Campaign fixture did not leave nonzero statistics and retained charges");
}
void progress(FossilMode mode) {
    constexpr unsigned seed=772;FossilRuntime game(fossilRound(mode,1,1),mask(),seed,false);
    constexpr unsigned fragments=fossilCampaignFossils*fossilPartsPerFossil;
    for(unsigned fragment=0;fragment<fragments;++fragment) {
        const auto completed=game.field().config;
        expect(game.fragmentOrdinal()==fragment+1&&game.fossilsAssembled()==fragment/3,
            "Native campaign ordinal or raw assembled statistic diverged");
        expect(completed.fossil==int(fragment/3+1)&&completed.part==int(fragment%3+1)&&game.roundGeneration()==fragment,
            "Campaign skipped or repeated a native table entry");
        const auto collected=fragment+1;const auto rawPoints=(collected/3)*400+(collected%3)*100;
        collect(game);expect(game.rawFossilPoints()==rawPoints,"Campaign collection bonus reset cumulative raw points");
        if(fragment+1==fragments) {
            expect(completed.fossil==15&&completed.part==3&&game.roundGeneration()==44&&!game.transitioning()&&game.fragmentCollected(),
                "Final collection created a non-native round46 or lost its terminal fragment");
            return; // Real terminal Museum/Rex/END_GAME is exercised by the SDL test.
        }
        const auto time=game.gameTime(),generation=game.roundGeneration(),babies=game.babiesHatched();const auto random=game.randomState();
        const auto loaded=*game.shots().loaded();const auto held=*game.shots().feeder().held();const auto oldWidth=game.field().config.width;
        expect(game.fragmentStarted() && game.shots().started(),"Collected round prematurely cleared native started flags");
        const auto next=fossilRound(mode,completed.part==3?completed.fossil+1:completed.fossil,completed.part==3?1:completed.part+1);game.advanceFragment(next,mask());
        expect(game.transitioning() && game.roundGeneration()==generation && !game.fragmentStarted() && game.shots().started() &&
            game.gameTime()==time && sameRandom(game.randomState(),random),"Scheduling transition regenerated immediately or reset live state/RNG");
        const auto frozenTick=game.ticks();const auto frozenAlpha=game.collectionAlpha();
        game.setPaused(true);for(unsigned i=0;i<5;++i) { game.update(); }
        game.setPaused(false);auto blocked=game.scriptGates();blocked.countdown336=1;game.setGates(blocked);for(unsigned i=0;i<5;++i) { game.update(); }
        blocked.countdown336=0;game.setGates(blocked);
        expect(game.ticks()==frozenTick&&game.gameTime()==time&&game.collectionAlpha()==frozenAlpha&&game.field().config.width==oldWidth&&sameRandom(game.randomState(),random),
            "Manual pause or game336 advanced pending transition clocks, geometry or RNG");
        unsigned updates=0;
        while(game.roundGeneration()==generation && updates<2000) {
            const auto width=game.field().config.width;auto expectedRandom=game.randomState();auto expectedTank=game.tank();
            expectedTank.update([&] { return expectedRandom.fallback(); });
            auto expectedMarks=game.hatchMarks();auto expectedGrid=game.field().grid;
            expectedMarks.updateWithPeriod(expectedGrid,width,game.field().hatchPeriodTicks,[&] { return expectedRandom.fallback(); });
            const bool commit=width==next.width&&game.collectionAlpha()<=5;
            std::optional<FossilField> expectedField;
            if(commit) { expectedField=makeFossilRound(next,mask(),[&] { return expectedRandom.fallback(); },game.field().grid.lastRow); }
            game.update();++updates;
            if(width!=next.width) { expect(game.roundGeneration()==generation,"Native width setup committed on the tick which only reached target width"); }
            expect(game.gameTime()==time+updates,"Transition lost native common-clock continuity");
            expect(sameRandom(game.randomState(),expectedRandom),"Transition changed MT budget beyond live Tank/hatch clocks and native field generation");
            if(expectedField) { expect(game.field().grid.cells==expectedField->grid.cells&&game.field().grid.originY==expectedField->grid.originY&&game.field().grid.lastRow==expectedField->grid.lastRow,
                "Campaign setup did not use the continuing stream and retained last-row native field generator"); }
        }
        expect(updates<2000 && updates>=unsigned(std::abs(next.width-oldWidth)) && game.roundGeneration()==generation+1 && !game.transitioning(),"Deferred native generation never committed exactly once");
        expect(game.field().config.fossil==next.fossil && game.field().config.part==next.part && !game.fragmentCollected() && !game.museumRequested() &&
            !game.shots().started() && !game.fragmentStarted(),"Committed round retained old fragment state or started flags");
        expect(game.shots().loaded() && game.shots().loaded()->type()==loaded.type() && game.shots().loaded()->bonus()==loaded.bonus() &&
            game.shots().feeder().held() && game.shots().feeder().held()->egg.type==held.egg.type && game.shots().feeder().held()->egg.bonus==held.egg.bonus &&
            game.pendingBonus()==next.pendingBonus && game.babiesHatched()==babies,"Deferred setup reselected charges, missed table reward or reset statistics");
        expect(sameSelection(game.randomState(),random),"Field setup reseeded/consumed selection RNG or requested another initial charge");
        expect(completed.part==3 ? game.bonuses().effects().empty() : game.bonuses().active(2),"Fragment setup cleared an active bonus independently of native third-part collection");
        expect(game.rawFossilPoints()==rawPoints,"Native field setup reset cumulative collection points");
        FossilRuntime fresh(next,mask(),seed,false);expect(!sameRandom(game.randomState(),fresh.randomState()),"Campaign reseeded instead of continuing existing application streams");
        const auto after=game.gameTime();game.update();expect(game.gameTime()==after,"New round time ran before its next accepted shot");
    }
}
}
int main(int argc,char** argv) {
    try { expect(argc==1 || argc==2,"Expected optional build directory");progress(FossilMode::Strategic);progress(FossilMode::Panic);
        if(argc==2) { std::ofstream out(std::filesystem::u8path(argv[1])/"fossil-campaign-headless.txt");out<<"Both modes:45 real fragment detach/collections,44 deferred native transitions and finite final collection passed\n"; }
        std::cout<<"Fossil full45-fragment campaigns in both modes: real shots, clocks,44 native transitions, charges, RNG/time/statistics and terminal collection passed\n";return 0;
    } catch(const std::exception& e) { std::cerr<<e.what()<<'\n';return 1; }
}
