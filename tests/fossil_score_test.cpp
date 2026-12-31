#include "fossil_score.h"
#include <iostream>
#include <stdexcept>

namespace {
void expect(bool v,const char* text) { if(!v) { throw std::runtime_error(text); } }
template<class F> void reject(F f,const char* text) {
    bool failed=false;try { f(); }catch(const std::invalid_argument&) { failed=true; }expect(failed,text);
}
EggResolution group(unsigned matches=3,unsigned drops=0) {
    EggResolution r;
    for(unsigned i=0;i<matches;++i) { r.matched.push_back({{int(i/100),int(i%100)},1}); }
    for(unsigned i=0;i<drops;++i) { r.detached.push_back({{int((i+matches)/100),int((i+matches)%100)},2}); }
    return r;
}
void arithmetic() {
    expect(FossilScore::calculate(24,0,-1,1)==120&&FossilScore::calculate(25,0,-1,1)==120&&FossilScore::calculate(26,0,-1,1)==130,
        "Fossil Easy did not divide by2 before multiplying by10");
    expect(FossilScore::calculate(0,0,-1,1)==10&&FossilScore::calculate(3,0,-1,1)==10&&
        FossilScore::calculate(3,0,-1,2)==30&&FossilScore::calculate(3,0,-1,3)==60,"Fossil skill scaling/minimum changed");
    expect(FossilScore::calculate(3,8,2,1)==130&&FossilScore::calculate(3,8,2,2)==270&&FossilScore::calculate(3,8,2,3)==540,
        "Detached multiplier or combo-before-skill order changed");
    expect(FossilScore::calculate(3,0,2,2,true,14)==1440&&FossilScore::calculate(25,0,7,2,false)==250&&
        FossilScore::calculate(3,0,2,2,true,0xfffffff1u)==60,"Bonus bits or allowCombo gate changed");
    reject([] { FossilScore invalid(0); },"Invalid skill accepted");reject([] { FossilScore invalid(4); },"Invalid skill accepted");
    reject([] { FossilScore::calculate(1501,0,0,2); },"Model event bounds ignored");
    expect(FossilScore::calculate(1500,1500,7,3,true,14)==1080007200u,
        "Largest bounded per-callback arithmetic no longer fits the native DWORD");
}
void combosAndCollection() {
    FossilScore score;constexpr unsigned points[]={30,30,60,70,90,110,130,180,30,30};unsigned total=0;
    for(unsigned i=0;i<10;++i) {
        total+=points[i];expect(score.resolveShot(group(),1)==points[i]&&score.total()==int(total),"Common Fossil combo cycle changed");
        if(i==8) { expect(score.comboIndex()==-1&&score.bestCombo()==8,"Peak8 was not stored before wrapping"); }
    }
    expect(score.comboIndex()==0&&score.bestCombo()==8,"Wrapped combo state changed");
    score.resolveShot(group(2),1);expect(score.comboIndex()==-1,"Non-match did not reset ordinary combo");
    for(int i=0;i<3;++i) { score.resolveShot(group(),1); }
    for(unsigned type:{0u,18u,19u,20u}) { expect(score.resolveShot({},type)==0&&score.comboIndex()==2&&score.lastAwards().empty(),"Special egg changed combo or emitted an award"); }
    score.beginCollection();expect(score.comboIndex()==-1&&score.bestCombo()==8,"Fallen fragment reset bestcombo or retained current combo");
    expect(score.awardFragment(1)==1000&&score.comboIndex()==-1,"Collection raw100 bonus changed combo");
    for(int i=0;i<3;++i) { score.resolveShot(group(),1); }
    expect(score.awardFragment(2)==1030&&score.comboIndex()==2,"Late collection flight combo was ignored by fragment scoring");
    expect(score.awardFragment(3,14)==48720&&score.lastAwards().size()==1&&score.lastAwards()[0].kind==ScoreAward::Kind::Clear&&
        score.lastAwards()[0].text()=="+2030x2x3x4","Part3 raw200 or current-combo popup text changed");
    reject([&] { score.awardFragment(0); },"Invalid fragment accepted");reject([&] { score.awardFragment(4); },"Invalid fragment accepted");
}
void babiesBombsAndFootprint() {
    FossilScore score;for(int i=0;i<3;++i) { score.resolveShot(group(),1); }
    auto marked=group();marked.matched[0]={{4,1},0x101};
    expect(score.resolveShot(marked,1,14)==8400,"Marked baby did not score before the combo increment");
    const auto& a=score.lastAwards();expect(a.size()==2&&a[0].kind==ScoreAward::Kind::Baby&&a[0].cell.column==4&&a[0].cell.row==1&&
        a[0].text()=="+280x2x3x4"&&a[1].kind==ScoreAward::Kind::Match&&a[1].text()=="+70x2x3x4","Baby/group award order or label changed");
    auto blast=group(3,8);blast.bombHits=3;blast.matched[0].cell|=0x100;
    expect(score.resolveBomb(blast)==630&&score.comboIndex()==3,"Bomb included detachment multiplier or reset combo");
    expect(score.lastAwards().size()==2&&score.lastAwards()[0].kind==ScoreAward::Kind::Baby&&score.lastAwards()[1].kind==ScoreAward::Kind::Bomb,
        "Bomb award order changed");
    expect(score.resolveBomb({})==0&&score.comboIndex()==3&&score.lastAwards().empty(),"Empty bomb scored or reset combo");
    EggResolution surviving;surviving.bombHits=1;expect(score.resolveBomb(surviving)==140,"Surviving occupied bomb target was omitted");
    FossilScore detached;auto footprint=group(3,3);footprint.detached[0].cell=50;footprint.detached[1].cell=51;
    expect(detached.resolveShot(footprint,1)==90,"Detached fossil anchor/footprint were excluded from callback multiplier");
    blast.bombHits=19;reject([&] { score.resolveBomb(blast); },"Unsupported bomb target count accepted");
    auto large=group(1500,1);reject([&] { score.resolveShot(large,1); },"Oversized resolution accepted");
}
void pointsAndRex() {
    constexpr unsigned point[3][3]={{20,50,70},{50,100,150},{100,200,300}};
    for(int skill=1;skill<=3;++skill) {
        FossilScore score(skill);for(int i=0;i<3;++i) { score.resolveShot(group(),1); }
        for(unsigned type=8;type<=10;++type) {
            expect(score.awardPointBonus(type)==point[skill-1][type-8]&&score.comboIndex()==2,"Point bonus changed or included combo");
            expect(score.awardPointBonus(type,14)==point[skill-1][type-8]*24,"Independent multiplier bits lost");
        }
        const auto before=score.total();expect(score.awardCompletionBonus()==10000&&score.total()==before+10000&&score.lastAwards().empty()&&
            score.completionBonusGiven()&&score.comboIndex()==2,"Rex direct10000 was scaled, emitted popup or changed combo");
        expect(score.awardCompletionBonus()==0&&score.total()==before+10000&&score.lastAwards().empty(),"Rex completion bonus repeated");
        reject([&] { score.awardPointBonus(7); },"Non-point pickup accepted");
    }
}
void ranksAndWrap() {
    constexpr int thresholds[]={1500,2500,5000,8000,12000,16000,20000,25000,30000,37000,
        50000,65000,70000,85000,100000,120000,150000,180000,200000};
    FossilScore score;expect(score.rank()==0&&!score.takeRankChanged(),"Initial rank state changed");
    for(unsigned i=0;i<19;++i) {
        while(score.total()<thresholds[i]) { score.awardPointBonus(8); }
        expect(score.rank()==int(i),"Fossil rank changed at equality or used Endless145000/170000 thresholds");
        score.takeRankChanged();score.awardPointBonus(8);
        expect(score.rank()==int(i+1)&&score.takeRankChanged()&&!score.takeRankChanged(),"Rank transition flag was not one-shot");
    }
    FossilScore overflow(3);const auto large=group(750,750);for(int i=0;i<8;++i) { overflow.resolveShot(large,1,14); }
    expect(overflow.total()==-2134945216&&overflow.rank()==19,"Native total DWORD wrap or signed rank comparisons changed");
    overflow.takeRankChanged();overflow.awardPointBonus(8);expect(overflow.total()==-2134945116&&overflow.rank()==19&&!overflow.rankChanged(),
        "Nonpositive wrapped total reset the stored rank");
    expect(overflow.awardCompletionBonus()==10000&&overflow.total()==-2134935116&&overflow.rank()==19,"Direct Rex award failed to preserve wrapping/signed-rank rules");
}
void tutorial() {
    FossilScore score(2,true);auto marked=group();marked.matched[0].cell|=0x100;
    for(int i=0;i<9;++i) { expect(score.resolveShot(marked,1,14)==0&&score.total()==0&&score.lastAwards().empty(),"Tutorial emitted score/popup"); }
    expect(score.bestCombo()==8&&score.comboIndex()==-1,"Tutorial incorrectly suppressed common combo state");
    auto bomb=marked;bomb.bombHits=3;
    expect(score.resolveBomb(bomb,14)==0&&score.awardPointBonus(10,14)==0&&score.awardFragment(3,14)==0&&score.total()==0&&score.rank()==0&&score.lastAwards().empty(),
        "Tutorial callback bypass leaked score or popup");
    // Rex directly writes Sidebar, outside the guarded callback. Actual Tutorial
    // never reaches this terminal Museum, but the native entry has no such guard.
    expect(score.awardCompletionBonus()==10000&&score.total()==10000&&score.rank()==4&&score.lastAwards().empty(),"Direct Rex entry invented a Tutorial callback guard");
}
}
int main() {
    try { arithmetic();combosAndCollection();babiesBombsAndFootprint();pointsAndRex();ranksAndWrap();tutorial(); }
    catch(const std::exception& e) { std::cerr<<e.what()<<'\n';return 1; }
    std::cout<<"Native Fossil scoring, collection combo reset, fragment/Rex distinction, rank thresholds and DWORD wrap passed\n";
}
