#include "endless_score.h"
#include <iostream>
#include <stdexcept>

namespace {
void expect(bool v,const char* message) { if(!v) { throw std::runtime_error(message); } }
template<class F> void rejected(F f,const char* message)
{
    bool failed=false;try { f(); } catch(const std::invalid_argument&) { failed=true; }expect(failed,message);
}
EggResolution group(unsigned matches=3,unsigned drops=0)
{
    EggResolution r;
    for(unsigned i=0;i<matches;++i) { r.matched.push_back({{int(i/100),int(i%100)},1}); }
    for(unsigned i=0;i<drops;++i) { r.detached.push_back({{int((i+matches)/100),int((i+matches)%100)},2}); }
    return r;
}
void arithmetic()
{
    expect(EndlessScore::calculate(24,0,-1,1)==40 && EndlessScore::calculate(25,0,-1,1)==50 &&
        EndlessScore::calculate(26,0,-1,1)==50,"Easy must divide by five before multiplying by ten");
    expect(EndlessScore::calculate(0,0,-1,1)==10 && EndlessScore::calculate(3,0,-1,1)==10 &&
        EndlessScore::calculate(3,0,-1,2)==30 && EndlessScore::calculate(3,0,-1,3)==60,"Skill scaling/floor differs");
    expect(EndlessScore::calculate(3,8,2,1)==50 && EndlessScore::calculate(3,8,2,2)==270 &&
        EndlessScore::calculate(3,8,2,3)==540,"Detached multiplier or combo-before-skill order differs");
    expect(EndlessScore::calculate(3,0,2,2,true,14)==1440 &&
        EndlessScore::calculate(3,0,2,2,true,2)==120 &&
        EndlessScore::calculate(3,0,2,2,true,0xfffffff1u)==60,"Independent multiplier bits differ");
    expect(EndlessScore::calculate(25,0,7,2,false)==250,"allowCombo false included streak points");
    rejected([] { EndlessScore invalid(0); },"Invalid skill accepted");
    rejected([] { EndlessScore::calculate(1501,0,0,2); },"Port event bounds were not enforced");
}
void combos()
{
    EndlessScore score(2);constexpr unsigned points[]={30,30,60,70,90,110,130,180,30,30};
    unsigned sum=0;
    for(unsigned i=0;i<10;++i) {
        sum+=points[i];expect(score.resolveShot(group(),1)==points[i] && score.total()==int(sum),"Combo cycle award differs");
        if(i==8) { expect(score.comboIndex()==-1 && score.bestCombo()==8,"Peak eight was lost before wrap"); }
    }
    expect(score.comboIndex()==0 && score.bestCombo()==8,"Wrapped combo state differs");
    score.resolveShot(group(2),1);expect(score.comboIndex()==-1,"Two eggs did not reset the ordinary combo");
    score.resolveShot(group(),1);score.resolveShot(group(),1);
    for(unsigned type:{0u,18u,19u,20u}) {
        expect(score.resolveShot({},type)==0 && score.comboIndex()==1 && score.lastAwards().empty(),"Special egg changed combo or repeated an award");
    }
    expect(score.resolveShot(group(),1)==60,"Special egg reset an ordinary streak");
}
void babiesAndBombs()
{
    EndlessScore score(2);for(unsigned i=0;i<3;++i) { score.resolveShot(group(),1); }
    auto marked=group();marked.matched[0]={{4,1},0x101};
    expect(score.resolveShot(marked,1,14)==8400,"Baby used the post-match combo or lost multipliers");
    const auto& a=score.lastAwards();
    expect(a.size()==2 && a[0].kind==ScoreAward::Kind::Baby && a[0].cell.column==4 && a[0].cell.row==1 &&
        a[0].text()=="+280x2x3x4" && a[1].kind==ScoreAward::Kind::Match && a[1].text()=="+70x2x3x4",
        "Baby/group popup ordering or pre-multiplier label differs");
    EggResolution blast=group(3,8);blast.bombHits=3;blast.matched[0].cell|=0x100;
    expect(score.resolveBomb(blast)==630 && score.comboIndex()==3 && score.bestCombo()==3,
        "Bomb must preserve combo and score baby plus ten per hit, without a drop multiplier");
    expect(score.lastAwards().size()==2 && score.lastAwards()[0].kind==ScoreAward::Kind::Baby &&
        score.lastAwards()[1].kind==ScoreAward::Kind::Bomb,"Bomb popup order differs");
    expect(score.resolveBomb({})==0 && score.lastAwards().empty() && score.comboIndex()==3,"Empty bomb changed combo or scored");
    EggResolution surviving;surviving.bombHits=1;
    expect(score.resolveBomb(surviving)==140,"Occupied surviving blast target was omitted from raw score");
    blast.bombHits=19;rejected([&] { score.resolveBomb(blast); },"Invalid blast accepted");
}
void pickupsAndWhirley()
{
    constexpr unsigned point[3][3]={{10,20,30},{50,100,150},{100,200,300}};
    constexpr unsigned bird[]={50,280,560};
    for(int skill=1;skill<=3;++skill) {
        EndlessScore score(skill);for(unsigned i=0;i<3;++i) { score.resolveShot(group(),1); }
        for(unsigned type=8;type<=10;++type) {
            expect(score.awardPointBonus(type)==point[skill-1][type-8] && score.comboIndex()==2,"Point bonus included or changed combo");
            expect(score.awardPointBonus(type,14)==point[skill-1][type-8]*24,"Point bonus ignored multiplier mask");
        }
        expect(score.awardWhirley()==bird[skill-1] && score.comboIndex()==2,"Whirley raw twenty-five lost current combo");
        expect(score.awardWhirley(14)==bird[skill-1]*24 && score.lastAwards().size()==1 &&
            score.lastAwards()[0].kind==ScoreAward::Kind::Whirley,"Whirley award kind or multiplier differs");
        rejected([&] { score.awardPointBonus(7); },"Non-point pickup accepted");
    }
}
void ranksAndWrap()
{
    constexpr int thresholds[]={1500,2500,5000,8000,12000,16000,20000,25000,30000,37000,
        50000,65000,70000,85000,100000,120000,145000,170000,200000};
    EndlessScore score(2);expect(score.rank()==0 && !score.takeRankChanged(),"Initial rank or flag differs");
    for(unsigned i=0;i<19;++i) {
        while(score.total()<thresholds[i]) { score.awardPointBonus(8); }
        expect(score.rank()==int(i),"Rank changed at an equal threshold instead of strictly above");
        score.takeRankChanged();score.awardPointBonus(8);
        expect(score.rank()==int(i+1) && score.takeRankChanged() && !score.takeRankChanged(),"Rank transition did not set a one-shot flag");
    }
    EndlessScore overflow(3);const auto large=group(750,750);
    for(unsigned i=0;i<8;++i) { overflow.resolveShot(large,1,14); }
    // Eight 750*750 hard awards, plus combo bonuses 3+4+6+8+10+15,
    // each scaled by 20*24: 2160022080 wraps to signed -2134945216.
    expect(overflow.total()==-2134945216 && overflow.rank()==19,"Native dword wrap or signed rank comparison differs");
    overflow.takeRankChanged();overflow.awardPointBonus(8);
    expect(overflow.total()==-2134945116 && overflow.rank()==19 && !overflow.rankChanged(),"Negative total reset a retained rank");
}
void tutorial()
{
    EndlessScore score(2,true);auto marked=group();marked.matched[0].cell|=0x100;
    for(unsigned i=0;i<9;++i) {
        expect(score.resolveShot(marked,1,14)==0 && score.total()==0 && score.lastAwards().empty(),"Tutorial emitted score/popup awards");
    }
    expect(score.bestCombo()==8 && score.comboIndex()==-1,"Tutorial incorrectly suppressed common combo state");
    auto bomb=marked;bomb.bombHits=3;
    expect(score.resolveBomb(bomb,14)==0 && score.awardPointBonus(10,14)==0 && score.awardWhirley(14)==0 &&
        score.total()==0 && score.rank()==0 && !score.rankChanged() && score.lastAwards().empty(),"Tutorial callback bypass leaked points or rank");
}
}
int main()
{
    try { arithmetic();combos();babiesAndBombs();pickupsAndWhirley();ranksAndWrap();tutorial(); }
    catch(const std::exception& e) { std::cerr<<e.what()<<'\n';return 1; }
    std::cout<<"Endless native score, Easy divisor, combo cycle, pickups, rank boundaries and dword wrap passed\n";
}
