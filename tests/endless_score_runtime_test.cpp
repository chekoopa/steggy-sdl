#include "endless_runtime.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
void expect(bool v,const char* text) { if(!v) { throw std::runtime_error(text); } }
bool sameRandom(EggRandom a,EggRandom b) {
    for(unsigned i=0;i<64;++i) { if(a.range(20)!=b.range(20) || a.fallback()!=b.fallback()) { return false; } }return true;
}
void samePhysics(const EndlessRuntime& a,const EndlessRuntime& b) {
    expect(sameRandom(a.randomState(),b.randomState()) && a.ticks()==b.ticks() && a.gameTime()==b.gameTime() &&
        a.score()==b.score() && a.comboIndex()==b.comboIndex() && a.bestCombo()==b.bestCombo() && a.scoreRank()==b.scoreRank(),"Score measurement changed RNG, counters or scoring");
    expect(a.field().grid.cells==b.field().grid.cells && a.field().grid.originY==b.field().grid.originY &&
        a.field().grid.lastRow==b.field().grid.lastRow && a.field().grid.serializedTail==b.field().grid.serializedTail &&
        a.field().dynamites.count()==b.field().dynamites.count() && a.dangerTicks()==b.dangerTicks(),"Score measurement changed the native field");
    expect(a.shots().flights().size()==b.shots().flights().size() && a.fallingEggs().size()==b.fallingEggs().size() &&
        a.shells().size()==b.shells().size() && a.explosions().size()==b.explosions().size() &&
        a.debris().whites.size()==b.debris().whites.size() && a.debris().hatchlings.size()==b.debris().hatchlings.size() &&
        a.comboAnnouncements()==b.comboAnnouncements(),"Score measurement changed gameplay effects or announcements");
}
void setup(EndlessRuntime& game,unsigned type=2,unsigned bonus=0,bool baby=false,bool drops=false) {
    game.clearScriptedGrid();game.editField().grid.lastRow=5;game.editField().grid.originY=-11;
    game.editField().hatchMarks={};game.editField().grid.serializedTail[23]=0;game.editField().descent.setRate(0);
    game.editMotion().setReady(true);game.setGates({});game.editKroney().setDuration(100000);
    game.placeScriptedEgg({0,0},3);game.placeScriptedEgg({4,0},2);game.placeScriptedEgg({5,0},2);
    if(baby) { game.setScriptedHatch({4,0},100000000); }
    if(drops) { game.placeScriptedEgg({4,1},3);game.placeScriptedEgg({4,2},3); }
    game.shots().reset(QueuedEgg{type,bonus},QueuedEgg{3,0});
}
int target(const EndlessRuntime& game,unsigned type,unsigned matched,unsigned dropped=0,unsigned bombHits=0) {
    for(int x=100;x<=400;++x) {
        const auto candidate=EggFlight::launch(250,EggFlight::aimAngle(250,x,30),type);
        const auto landing=candidate.predictLanding(game.field().grid,game.field().width);if(!landing) { continue; }
        auto grid=game.field().grid;EggResolution result;
        if(type==0) { result=resolveBombBlast(grid,*landing); }
        else { grid.cells[std::size_t(landing->column*100+landing->row)]=type;grid.lastRow=std::max(grid.lastRow,float(landing->row));result=resolveEggMatch(grid,*landing,type); }
        if(result.matched.size()==matched && result.detached.size()==dropped && result.bombHits==bombHits) { return x; }
    }
    throw std::runtime_error("No actual trajectory for scoring fixture");
}
void fire(EndlessRuntime& game,unsigned type=2,unsigned matched=3,unsigned dropped=0,unsigned bombHits=0) {
    game.aim(target(game,type,matched,dropped,bombHits),30);expect(bool(game.click().flightId),"Score fixture did not launch a real projectile");
    for(unsigned i=0;i<200;++i) { game.update();if(!game.impacts().empty()) { break; } }
    expect(game.impacts().size()==1 && game.impacts().front().resolution.matched.size()==matched &&
        game.impacts().front().resolution.detached.size()==dropped && game.impacts().front().resolution.bombHits==bombHits,"Actual score impact differed from prediction");
}
void comboAndMeasure() {
    EndlessRuntime a(2,8381),b(2,8381);unsigned measurements=0;
    a.setScoreMeasure([&](const std::string&) { ++measurements;return std::make_pair(37,19); });
    constexpr int points[]={30,30,60,70,90,110,130,180,30};int sum=0;
    for(unsigned shot=0;shot<9;++shot) {
        setup(a);setup(b);samePhysics(a,b);const int pointer=target(a,2,3);a.aim(pointer,30);b.aim(pointer,30);
        expect(a.click().flightId && b.click().flightId,"Paired combo shot failed");
        for(unsigned tick=0;tick<200;++tick) { a.update();b.update();samePhysics(a,b);if(!a.impacts().empty()) { break; } }
        expect(a.impacts().size()==1 && a.impacts().front().resolution.matched.size()==3,"Combo practice did not really match three eggs");
        sum+=points[shot];expect(a.score()==sum && a.comboIndex()==(shot==8?-1:int(shot)) && a.bestCombo()==int(shot),"Real-shot combo cycle award/peak/wrap differs");
        expect(a.comboAnnouncements()==(shot<2?std::vector<unsigned>{}:std::vector<unsigned>{shot-1}),"Combo announcement used the new index instead of the old one");
        expect(!a.scorePopups().empty() && !b.scorePopups().empty(),"Real match did not create its late-list popup");
        const auto& x=a.scorePopups().back();const auto& y=b.scorePopups().back();
        expect(x.text=="+"+std::to_string(points[shot]) && x.remaining==149 && x.blink==24 && !x.yellow &&
            x.x==y.x-18 && std::abs(x.y-(y.y-9))<0.0001f,"Impact popup birth tick or integer-half font centering differs");
    }
    expect(measurements==9 && a.bestCombo()==8,"Font callback count or wrapped peak differs");
    setup(a,4);const auto before=a.score();fire(a,4,0);
    expect(a.score()==before && a.comboIndex()==-1 && a.comboAnnouncements().empty(),"Ordinary miss scored or retained the combo");
    setup(a);fire(a);expect(a.score()==before+30 && a.comboIndex()==0,"Match following a miss did not restart from zero");
}
void babiesBombsAndDetach() {
    constexpr int detachedPoints[]={10,60,120};
    for(int skill=1;skill<=3;++skill) {
        EndlessRuntime game(skill,618);setup(game,2,0,false,true);fire(game,2,3,2);
        expect(game.score()==detachedPoints[skill-1] && game.comboIndex()==0 && game.fallingEggs().size()==2,"Detached multiplier or Endless Easy divisor differs");
    }
    EndlessRuntime game(2,741);
    for(unsigned i=0;i<3;++i) { setup(game);fire(game); }
    expect(game.score()==120 && game.comboIndex()==2,"Baby fixture did not establish the old combo");
    setup(game,2,0,true);fire(game);
    expect(game.score()==470 && game.comboIndex()==3 && game.babiesHatched()==1 && game.scorePopups().size()>=2,
        "Baby did not score old-combo280 before new-combo70 match");
    auto n=game.scorePopups().size();expect(game.scorePopups()[n-2].text=="+280" && game.scorePopups()[n-1].text=="+70","Baby/group popup callback order differs");
    setup(game,0,0,true);fire(game,0,2,0,2);
    expect(game.score()==1000 && game.comboIndex()==3 && game.comboAnnouncements().empty(),"Bomb did not preserve combo or score baby290 plus hit240");
    n=game.scorePopups().size();expect(n>=2 && game.scorePopups()[n-2].text=="+290" && game.scorePopups()[n-1].text=="+240","Bomb/baby popup ordering differs");
    setup(game,0);fire(game,0,0,0,0);
    expect(game.score()==1000 && game.comboIndex()==3 && game.comboAnnouncements().empty(),"Empty bomb scored, reset or announced a combo");
}
void collect(EndlessRuntime& game,unsigned type) {
    setup(game,2,type);fire(game);
    expect(game.bonuses().collections().size()==1 && game.bonuses().collections().front().ticks==19,"Pickup did not enter the actual 20-tick collection path");
    for(unsigned i=0;i<19;++i) { game.update(); }
    expect(game.bonuses().collections().empty(),"Pickup collection did not arrive");
    game.update();
}
void pointMultipliersAndPause() {
    EndlessRuntime game(2,6124);collect(game,2);expect(game.bonusMask()==2 && game.score()==30,"Real double pickup activated or scored incorrectly");
    collect(game,3);expect(game.bonusMask()==6 && game.score()==90,"Real triple pickup lost the existing multiplier");
    collect(game,4);expect(game.bonusMask()==14 && game.score()==450,"Real quadruple pickup lost combo or earlier effects");
    setup(game,2,8);fire(game);expect(game.score()==2130 && game.bonuses().collections().front().ticks==19,"Point fixture group score differs");
    const auto frozen=game;game.setPaused(true);
    for(unsigned i=0;i<50;++i) { game.update(); }
    expect(game.score()==frozen.score() && game.ticks()==frozen.ticks() && sameRandom(game.randomState(),frozen.randomState()) &&
        game.bonuses().collections().front().ticks==19 && game.scorePopups().size()==frozen.scorePopups().size(),"Pause advanced collection, popups, score or RNG");
    for(std::size_t i=0;i<game.scorePopups().size();++i) { const auto& a=game.scorePopups()[i];const auto& b=frozen.scorePopups()[i];
        expect(a.y==b.y && a.blink==b.blink && a.remaining==b.remaining && a.yellow==b.yellow,"Pause advanced a score popup clock"); }
    game.setPaused(false);for(unsigned i=0;i<19;++i) { game.update(); }
    expect(game.score()==2130,"Point award happened on collection arrival instead of the next active update");game.update();
    expect(game.score()==3330 && game.comboIndex()==3 && game.scoreRank()==2 && game.pointAwards().size()==1 &&
        game.scorePopups().back().text=="+50x2x3x4" && game.scorePopups().back().remaining==149,"Point allowCombo=false, mask label, rank or creation tick differs");
    const auto points=game.score();game.update();expect(game.score()==points && game.pointAwards().empty(),"Instant point award repeated on the following tick");
}
void tutorialSuppression() {
    EndlessRuntime game(2,721,true);unsigned measures=0;
    game.setScoreMeasure([&](const std::string&) { ++measures;return std::make_pair(20,10); });
    for(unsigned i=0;i<9;++i) {
        setup(game,2,i==0?8:0,i==0);fire(game);
        expect(game.score()==0 && game.scorePopups().empty() && game.comboIndex()==(i==8?-1:int(i)) &&
            game.comboAnnouncements()==(i<2?std::vector<unsigned>{}:std::vector<unsigned>{i-1}),"Tutorial suppressed common combos/announcements or created score presentation");
    }
    expect(game.bestCombo()==8 && game.babiesHatched()==1 && measures==0,"Tutorial lost real baby/peak or measured a suppressed label");
    collect(game,10);expect(!game.pointAwards().empty() && game.score()==0 && game.scorePopups().empty(),"Tutorial instant point path escaped suppression");
    setup(game,0,0,true);const auto combo=game.comboIndex();fire(game,0,2,0,2);
    expect(game.score()==0 && game.comboIndex()==combo && game.scorePopups().empty() && measures==0,"Tutorial bomb/baby path escaped suppression");
}
void actualWhirley() {
    EndlessRuntime game(2,4231);for(unsigned i=0;i<3;++i) { setup(game);fire(game); }
    game.clearScriptedGrid();game.editField().grid.lastRow=0;game.editField().grid.originY=-100;game.editField().descent.setRate(0);
    game.shots().reset({},{});expect(game.click().accepted,"Native empty accepted click did not start Kroney");game.editKroney().setDuration(0.05f);
    for(unsigned i=0;i<250 && game.whirleys().empty();++i) { game.update(); }
    expect(game.whirleys().size()==1,"Real elapsed Kroney did not spawn Whirley");game.editKroney().setDuration(100000);
    for(unsigned i=0;i<100 && game.whirleys().front().y()>380;++i) { game.update(); }
    expect(game.whirleys().front().y()<380,"Whirley did not arrive");game.stopFirstTutorialWhirley();game.update();
    game.shots().reset(QueuedEgg{2,0},QueuedEgg{3,0});unsigned launches=0;
    for(unsigned i=0;i<250 && !game.whirleysShot();++i) {
        if(game.shots().loaded() && game.shots().flights().empty()) { const auto p=game.whirleys().front().carryCenter();game.aim(p.x,p.y);if(game.click().flightId) { ++launches; } }
        game.update();
    }
    expect(launches>0 && game.whirleysShot()==1 && game.whirleys().front().phase()==Whirley::Phase::Shot &&
        game.score()==400 && game.comboIndex()==2 && game.comboAnnouncements().empty(),"Real Whirley interception lost raw25/current-combo award or altered the combo");
    expect(!game.scorePopups().empty() && game.scorePopups().back().text=="+280" && game.scorePopups().back().remaining==150 &&
        game.scorePopups().back().blink==25,"Whirley late creation tick was treated as an impact popup");
    const auto birth=game.scorePopups().back();game.update();
    expect(game.scorePopups().back().remaining==149 && game.scorePopups().back().blink==24 &&
        std::abs(game.scorePopups().back().y-(birth.y-birth.speed))<0.0001f,"Whirley popup did not start moving on the following tick");
    for(unsigned i=0;i<100 && !game.whirleys().empty();++i) { game.update(); }
    expect(game.whirleys().empty() && game.score()==400,"Whirley departure repeated its score award");
}
}
int main() {
    try { comboAndMeasure();babiesBombsAndDetach();pointMultipliersAndPause();tutorialSuppression();actualWhirley();
        std::cout<<"Endless real shots, full combos, baby/bomb/detach/point/Whirley score, Tutorial suppression, popup clocks and callback RNG invariance passed\n";return 0;
    } catch(const std::exception& e) { std::cerr<<e.what()<<'\n';return 1; }
}
