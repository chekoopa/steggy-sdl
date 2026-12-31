#include "fossil_runtime.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
void expect(bool v,const char* text) { if(!v) { throw std::runtime_error(text); } }
FossilFragmentMask mask() { return {1,1,{0}}; }
enum class Drops { None, Ordinary, Fragment };
bool sameRandom(EggRandom a,EggRandom b) { for(unsigned i=0;i<64;++i) { if(a.range(20)!=b.range(20)||a.fallback()!=b.fallback()) { return false; } }return true; }
void setup(FossilRuntime& game,unsigned type=1,unsigned bonus=0,bool baby=false,Drops drops=Drops::None) {
    game.clearScriptedGrid();auto& grid=game.editField().grid;grid.originY=-20;grid.lastRow=drops==Drops::None?0.f:2.f;grid.serializedTail[23]=0;
    game.setScriptedReady(true);game.setGates({});game.editKroney().setDuration(100000);game.editMotion().setImpulse(0);
    game.placeScriptedEgg({0,0},3);game.placeScriptedEgg({4,0},1);game.placeScriptedEgg({5,0},1);
    if(baby) { game.setScriptedHatch({4,0},100000000); }
    if(drops!=Drops::None) { grid.cells[301]=drops==Drops::Fragment?50:3;grid.cells[302]=drops==Drops::Fragment?51:3; }
    game.shots().reset(QueuedEgg{type,bonus},QueuedEgg{3,0});
}
int target(const FossilRuntime& game,unsigned type,unsigned matched,unsigned dropped=0,unsigned bombHits=0) {
    for(int x=100;x<=400;++x) {
        const auto landing=EggFlight::launch(250,EggFlight::aimAngle(250,x,30),type).predictLanding(game.field().grid,game.field().config.width);if(!landing) { continue; }
        auto grid=game.field().grid;EggResolution r;
        if(type==0) { r=resolveBombBlast(grid,*landing); }
        else { grid.cells[std::size_t(landing->column*100+landing->row)]=type;grid.lastRow=std::max(grid.lastRow,float(landing->row));r=resolveEggMatch(grid,*landing,type); }
        if(r.matched.size()==matched&&r.detached.size()==dropped&&r.bombHits==bombHits) { return x; }
    }
    throw std::runtime_error("No real Fossil scoring trajectory: type="+std::to_string(type)+", match="+std::to_string(matched)+", detach="+std::to_string(dropped)+", blast="+std::to_string(bombHits));
}
void fire(FossilRuntime& game,unsigned type=1,unsigned matched=3,unsigned dropped=0,unsigned bombHits=0) {
    game.aim(target(game,type,matched,dropped,bombHits),30);expect(game.click().flightId.has_value(),"Fossil score fixture did not launch a genuine egg");
    for(unsigned i=0;i<200;++i) { game.update();if(!game.impacts().empty()) { break; } }
    if(game.impacts().size()!=1) { throw std::runtime_error("Actual Fossil scoring flight produced no single impact for type="+std::to_string(type)); }
    const auto& actual=game.impacts().front().resolution;
    if(actual.matched.size()!=matched||actual.detached.size()!=dropped||actual.bombHits!=bombHits) {
        throw std::runtime_error("Actual Fossil scoring impact type="+std::to_string(type)+" expected match/detach/blast="+std::to_string(matched)+"/"+std::to_string(dropped)+"/"+std::to_string(bombHits)+
            " got="+std::to_string(actual.matched.size())+"/"+std::to_string(actual.detached.size())+"/"+std::to_string(actual.bombHits)+" phase="+std::to_string(unsigned(game.phase()))+" score="+std::to_string(game.score()));
    }
}
void pickup(FossilRuntime& game,unsigned type) {
    setup(game,1,type);fire(game);expect(game.bonuses().collections().size()==1&&game.bonuses().collections().front().ticks==19,"Pickup did not enter native20-tick flight");
    for(unsigned i=0;i<19;++i) { game.update(); }expect(game.bonuses().collections().empty(),"Pickup did not reach Kroney");game.update();
}
void samePhysics(const FossilRuntime& a,const FossilRuntime& b) {
    expect(sameRandom(a.randomState(),b.randomState())&&a.ticks()==b.ticks()&&a.gameTime()==b.gameTime()&&a.score()==b.score()&&a.comboIndex()==b.comboIndex()&&
        a.bestCombo()==b.bestCombo()&&a.scoreRank()==b.scoreRank(),"Score font callback changed Fossil RNG, clocks or scoring");
    expect(a.field().grid.cells==b.field().grid.cells&&a.field().grid.originY==b.field().grid.originY&&a.field().grid.lastRow==b.field().grid.lastRow&&
        a.field().grid.serializedTail==b.field().grid.serializedTail&&a.field().dynamites.count()==b.field().dynamites.count()&&a.dangerTicks()==b.dangerTicks(),"Score font callback changed Fossil grid");
    expect(a.shots().flights().size()==b.shots().flights().size()&&a.fallingEggs().size()==b.fallingEggs().size()&&a.shells().size()==b.shells().size()&&
        a.explosions().size()==b.explosions().size()&&a.debris().hatchlings.size()==b.debris().hatchlings.size()&&a.comboAnnouncements()==b.comboAnnouncements()&&
        a.fossilsAssembled()==b.fossilsAssembled()&&a.fragmentOrdinal()==b.fragmentOrdinal(),"Score font callback changed effects, announcements or campaign statistics");
}
void comboAndMeasure() {
    FossilRuntime a(initialFossilRound(FossilMode::Strategic),mask(),8381),b(initialFossilRound(FossilMode::Strategic),mask(),8381);
    unsigned measures=0;a.setScoreMeasure([&](const std::string&) { ++measures;return std::make_pair(37,19); });
    constexpr int points[]={30,30,60,70,90,110,130,180,30};int sum=0;
    for(unsigned shot=0;shot<9;++shot) {
        setup(a);setup(b);samePhysics(a,b);const int x=target(a,1,3);a.aim(x,30);b.aim(x,30);expect(a.click().flightId&&b.click().flightId,"Paired actual Fossil shot failed");
        for(unsigned tick=0;tick<200;++tick) { a.update();b.update();samePhysics(a,b);if(!a.impacts().empty()) { break; } }
        expect(a.impacts().size()==1&&a.impacts().front().resolution.matched.size()==3,"Combo fixture failed to make an actual match");sum+=points[shot];
        expect(a.score()==sum&&a.comboIndex()==(shot==8?-1:int(shot))&&a.bestCombo()==int(shot),"Fossil native combo award, peak or wrap differs");
        expect(a.comboAnnouncements()==(shot<2?std::vector<unsigned>{}:std::vector<unsigned>{shot-1}),"Fossil announcement used new rather than old combo");
        expect(!a.scorePopups().empty()&&!b.scorePopups().empty(),"Actual Fossil match omitted score presentation");const auto& p=a.scorePopups().back();const auto& q=b.scorePopups().back();
        expect(p.text=="+"+std::to_string(points[shot])&&p.remaining==149&&p.blink==24&&!p.yellow&&p.x==q.x-18&&std::abs(p.y-(q.y-9))<0.0001f,
            "Fossil impact popup birth, blue tint or integer font centering differs");
    }
    expect(measures==9&&a.bestCombo()==8,"Fossil font callback count or wrapped peak differs");setup(a);fire(a);expect(a.comboIndex()==0,"Post-wrap match did not restart");
    const auto before=a.score();setup(a,4);fire(a,4,0);expect(a.score()==before&&a.comboIndex()==-1&&a.comboAnnouncements().empty(),"Ordinary miss scored or retained combo");
    setup(a);fire(a);const auto combo=a.comboIndex();const auto scored=a.score();setup(a,18);fire(a,18,0);expect(a.score()==scored&&a.comboIndex()==combo,"Special18 altered ordinary scoring/combo");
}
void babiesBombsAndSpecialDrops() {
    for(const auto mode:{FossilMode::Strategic,FossilMode::Panic}) {
        for(const auto drops:{Drops::Ordinary,Drops::Fragment}) {
            FossilRuntime game(initialFossilRound(mode),mask(),618);setup(game,1,0,false,drops);fire(game,1,3,2);
            expect(game.score()==60&&game.comboIndex()==0&&game.fallingEggs().size()==2,"Fossil detach multiplier omitted special50/51 or ordinary cells");
            if(drops==Drops::Fragment) { expect(game.fallingEggs()[0].type()==50&&game.fallingEggs()[1].type()==51&&!game.fragmentCollected(),"Fossil detached-cell fixture did not release its actual fragment"); }
        }
    }
    FossilRuntime game(initialFossilRound(FossilMode::Strategic),mask(),741);
    for(unsigned i=0;i<3;++i) { setup(game);fire(game); }expect(game.score()==120&&game.comboIndex()==2,"Baby fixture did not establish old combo2");
    setup(game,1,0,true);fire(game);expect(game.score()==470&&game.comboIndex()==3&&game.babiesHatched()==1,"Baby raw25 did not precede the new-combo group award");
    auto n=game.scorePopups().size();expect(n>=2&&game.scorePopups()[n-2].text=="+280"&&game.scorePopups()[n-1].text=="+70","Baby/group callback order differs");
    setup(game,0,0,true);fire(game,0,2,0,2);expect(game.score()==1000&&game.comboIndex()==3&&game.babiesHatched()==2&&game.comboAnnouncements().empty(),"Bomb did not preserve combo or score baby290 plus hit240");
    n=game.scorePopups().size();expect(n>=2&&game.scorePopups()[n-2].text=="+290"&&game.scorePopups()[n-1].text=="+240","Bomb/baby popup ordering differs");
    setup(game,0);game.clearScriptedGrid();fire(game,0,0,0,0);expect(game.score()==1000&&game.comboIndex()==3,"Empty bomb scored or reset combo");
    FossilRuntime special(initialFossilRound(FossilMode::Strategic),mask(),42);setup(special,0,0,false,Drops::Fragment);fire(special,0,2,2,4);
    expect(special.score()==400&&special.comboIndex()==-1&&special.fallingEggs().size()==2,"Bomb occupied-hit score omitted indestructible50/51 targets or counted them as ordinary destruction");
}
void pointsAndPause() {
    FossilRuntime game(initialFossilRound(FossilMode::Strategic),mask(),6124);pickup(game,2);expect(game.bonusMask()==2&&game.score()==30,"Real double pickup differs");
    pickup(game,3);expect(game.bonusMask()==6&&game.score()==90,"Real triple pickup lost current mask");pickup(game,4);expect(game.bonusMask()==14&&game.score()==450,"Real quadruple pickup lost combo or earlier effects");
    setup(game,1,8);fire(game);expect(game.score()==2130&&game.bonuses().collections().front().ticks==19,"Point fixture group score differs");
    const auto frozen=game;game.setPaused(true);for(unsigned i=0;i<50;++i) { game.update(); }
    expect(game.score()==frozen.score()&&game.ticks()==frozen.ticks()&&sameRandom(game.randomState(),frozen.randomState())&&game.bonuses().collections().front().ticks==19&&
        game.scorePopups().size()==frozen.scorePopups().size(),"Pause advanced collection, score, popup or RNG");
    for(std::size_t i=0;i<game.scorePopups().size();++i) { const auto& a=game.scorePopups()[i];const auto& b=frozen.scorePopups()[i];expect(a.y==b.y&&a.blink==b.blink&&a.remaining==b.remaining&&a.yellow==b.yellow,"Pause advanced popup clocks"); }
    game.setPaused(false);for(unsigned i=0;i<19;++i) { game.update(); }expect(game.score()==2130,"Point award occurred on arrival rather than next active update");game.update();
    expect(game.score()==3330&&game.comboIndex()==3&&game.scoreRank()==2&&game.pointAwards().size()==1&&game.scorePopups().back().text=="+50x2x3x4"&&game.scorePopups().back().remaining==149,
        "Native point allowCombo=false, mask label, rank or popup creation tick differs");game.update();expect(game.score()==3330&&game.pointAwards().empty(),"Point score repeated");
}
void fragmentAwardsAndPersistence() {
    for(const int part:{1,3}) {
        FossilRuntime game(fossilRound(FossilMode::Strategic,1,part),mask(),772);
        for(unsigned i=0;i<2;++i) { setup(game);fire(game); }pickup(game,2);expect(game.score()==120&&game.comboIndex()==2,"Fragment fixture did not establish old combo and Double");
        setup(game,1,0,false,Drops::Fragment);fire(game,1,3,2);expect(game.score()==320&&game.comboIndex()==3&&game.bestCombo()==3,"Fragment support match lost common score/combo");
        for(unsigned i=0;i<300&&!game.fragmentCollected();++i) { game.update(); }
        expect(game.fragmentCollected()&&game.collectionAlpha()==5&&game.comboIndex()==-1&&game.bestCombo()==3,"Offscreen50 callback did not reset current combo while retaining best");
        expect(part==3?game.bonusMask()==0:game.bonusMask()==2,"Native third-part clear or earlier-part multiplier retention differs");
        for(unsigned i=0;i<50+199;++i) { game.update(); }expect(game.collectionTicks()==199&&game.score()==320,"Fragment score awarded before exact hold200");game.update();
        expect(game.collectionTicks()==200&&game.rawFossilPoints()==unsigned(part==3?200:100)&&game.score()==2320&&!game.scorePopups().empty(),"Fragment raw100/200, retained multiplier or reset-combo score differs");
        const auto popup=game.scorePopups().back();expect(popup.text==(part==3?"+2000":"+1000x2")&&popup.x==250&&popup.y==270&&popup.speed==0&&popup.remaining==200&&popup.blink==25&&!popup.yellow,
            "Collected fragment popup lost late stationary200, untouched blue tint, geometry or multiplier label");
        game.update();expect(game.score()==2320&&game.scorePopups().back().remaining==199&&game.scorePopups().back().blink==24&&game.scorePopups().back().y==270,"Collected popup aged on birth or repeated score");
        while(game.collectionTicks()<400) { game.update(); }expect(game.takeMuseumRequest(),"Collected score fixture did not reach actual Museum boundary");
        const auto next=fossilRound(FossilMode::Strategic,part==3?2:1,part==3?1:2);const auto time=game.gameTime();const auto generation=game.roundGeneration();
        const auto ordinal=game.fragmentOrdinal(),assembled=game.fossilsAssembled();game.advanceFragment(next,mask());
        expect(game.fragmentOrdinal()==ordinal+1&&game.fossilsAssembled()==assembled+unsigned(part==3)&&game.score()==2320,"Native ordinal/assembled statistics did not advance at scheduling or changed score");
        for(unsigned i=0;i<2000&&game.roundGeneration()==generation;++i) { game.update(); }
        expect(game.roundGeneration()==generation+1&&game.score()==2320&&game.comboIndex()==-1&&game.bestCombo()==3&&game.gameTime()>time&&
            game.fragmentOrdinal()==ordinal+1&&game.fossilsAssembled()==assembled+unsigned(part==3),"Native fragment setup reset cumulative score/peak/time/statistics or incremented assembled twice");
        setup(game);fire(game);expect(game.comboIndex()==0&&game.score()==(part==3?2350:2380),"Following fragment did not continue stored score and native bonus state");
    }
}
void lossCallbacks() {
    FossilRuntime game(initialFossilRound(FossilMode::Strategic),mask(),644);setup(game,1,8);game.editField().grid.originY=412;
    bool measuredPoint=false;int pointY=0;game.setScoreMeasure([&](const std::string& label) { if(label=="+50") { measuredPoint=true;pointY=game.bonusTarget().second; }return std::make_pair(0,0); });
    // Measure the real launch-to-impact clock on a copy, then launch early
    // enough that impact and the strict326th danger tick coincide.
    auto probe=game;fire(probe);const auto flightTicks=probe.ticks();expect(flightTicks>0&&flightTicks<326,"Loss fixture has no bounded actual flight");
    for(unsigned i=0;i<326-flightTicks;++i) { game.update(); }
    expect(game.dangerTicks()==326-flightTicks&&!game.lost(),"Loss score fixture crossed strict danger threshold early");
    fire(game);expect(game.phase()==FossilRuntime::Phase::Crushing&&game.score()==30&&game.bonuses().collections().front().ticks==19,"Existing projectile did not score on native304 loss tick");
    for(unsigned i=0;i<30&&game.pointAwards().empty();++i) { game.update(); }
    expect(game.phase()==FossilRuntime::Phase::GameOver&&game.score()==80&&game.pointAwards().size()==1&&measuredPoint&&pointY<-50,
        "Native post-loss point callback was suppressed or lost its current Kroney origin");
    expect(std::none_of(game.scorePopups().begin(),game.scorePopups().end(),[](const auto& popup) { return popup.text=="+50"; }),
        "Post-loss point popup survived its native offscreen birth update");
}
void tutorialAndDirectCompletion() {
    FossilRuntime game(initialFossilRound(FossilMode::Strategic),mask(),721,true);unsigned measures=0;
    game.setScoreMeasure([&](const std::string&) { ++measures;return std::make_pair(21,11); });
    for(unsigned i=0;i<9;++i) {
        setup(game,1,i==0?8:0,i==0);fire(game);
        expect(game.score()==0&&game.scorePopups().empty()&&game.scoreRank()==0&&game.comboIndex()==(i==8?-1:int(i))&&
            game.comboAnnouncements()==(i<2?std::vector<unsigned>{}:std::vector<unsigned>{i-1}),"Tutorial suppressed native combo/announcement or leaked ordinary score/rank/popup");
    }
    expect(game.bestCombo()==8&&game.babiesHatched()==1&&measures==0,"Tutorial lost real baby/peak or measured a suppressed label");pickup(game,10);
    expect(!game.pointAwards().empty()&&game.score()==0&&game.scorePopups().empty(),"Tutorial point callback escaped suppression");
    setup(game,1,0,false,Drops::Fragment);fire(game,1,3,2);for(unsigned i=0;i<800&&!game.museumRequested();++i) { game.update(); }
    expect(game.fragmentCollected()&&game.collectionTicks()==400&&game.rawFossilPoints()==100&&game.score()==0&&game.scorePopups().empty()&&game.comboIndex()==-1&&game.bestCombo()==8&&measures==0,
        "Tutorial fragment award escaped suppression or lost native collection/reset state");
    const auto random=game.randomState();const auto assembled=game.fossilsAssembled(),ordinal=game.fragmentOrdinal();game.awardCompletionBonus();game.awardCompletionBonus();
    expect(game.score()==10000&&game.completionBonusScore()==10000&&game.scoreRank()==4&&game.scorePopups().empty()&&measures==0&&sameRandom(random,game.randomState()),
        "Direct Rex award incorrectly used Tutorial callback guard, multipliers, popup, repeated score or RNG");
    expect(game.fossilsAssembled()==assembled&&game.fragmentOrdinal()==ordinal,"Terminal Rex award invented another assembled fossil or fragment ordinal");
    FossilRuntime ordinary(initialFossilRound(FossilMode::Strategic),mask(),824);unsigned ordinaryMeasures=0;
    ordinary.setScoreMeasure([&](const std::string&) { ++ordinaryMeasures;return std::make_pair(0,0); });pickup(ordinary,2);
    const auto points=ordinary.score();const auto popups=ordinary.scorePopups().size();const auto calls=ordinaryMeasures;const auto before=ordinary.randomState();
    ordinary.awardCompletionBonus();ordinary.awardCompletionBonus();
    expect(ordinary.score()==points+10000&&ordinary.bonusMask()==2&&ordinary.scorePopups().size()==popups&&ordinaryMeasures==calls&&sameRandom(before,ordinary.randomState()),
        "Direct ordinary Rex score multiplied, created presentation, repeated or changed RNG");
}
}
int main() {
    try { comboAndMeasure();babiesBombsAndSpecialDrops();pointsAndPause();fragmentAwardsAndPersistence();lossCallbacks();tutorialAndDirectCompletion();
        std::cout<<"Fossil actual match/miss/combo/baby/bomb/special/point/fragment/Rex scores, loss and Tutorial guards, native popup clocks and callback RNG invariance passed\n";return 0;
    } catch(const std::exception& e) { std::cerr<<e.what()<<'\n';return 1; }
}
