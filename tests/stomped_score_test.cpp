#include "stomped_score.h"

#include <iostream>
#include <stdexcept>

namespace {
void expect(bool condition, const char* message)
{
    if (!condition) { throw std::runtime_error(message); }
}
EggResolution triple(unsigned detached = 0)
{
    EggResolution result;
    result.matched = {{{0,0},1},{{1,0},1},{{2,0},1}};
    for (unsigned i = 0; i < detached; ++i) { result.detached.push_back({{int(i),1},2}); }
    return result;
}
void testDifficultyAndDetached()
{
    expect(StompedScore::calculate(3,0,-1,1) == 10 && StompedScore::calculate(3,0,-1,2) == 30 &&
        StompedScore::calculate(3,0,-1,3) == 60,"Difficulty scaling or Easy truncation differs");
    expect(StompedScore::calculate(3,8,0,1) == 120 && StompedScore::calculate(3,8,0,2) == 240 &&
        StompedScore::calculate(3,8,0,3) == 480,"Detached count must multiply the matched count");
    expect(StompedScore::calculate(3,2,0,1) == 30 && StompedScore::calculate(1,0,0,1) == 10,
        "Single-value floor or drop multiplier differs");
    expect(StompedScore::calculate(3,0,2,2,true,2) == 120 &&
        StompedScore::calculate(3,0,2,2,true,14) == 1440 &&
        StompedScore::calculate(3,0,2,2,true,1) == 60,
        "Verified multiplier arithmetic or non-score mask handling differs");
    expect(StompedScore::calculate(3,0,7,2,false) == 30,"Combo flag was ignored");
}
void testComboCycle()
{
    StompedScore score(2);
    const unsigned awards[] = {30,30,60,70,90,110,130,180,30,30};
    std::uint64_t sum = 0;
    for (unsigned i = 0; i < 10; ++i) {
        sum += awards[i];
        expect(score.resolveShot(triple(),1) == awards[i] && score.total() == sum,
            "Consecutive-match award or combo reset at eight differs");
    }
    expect(score.bestCombo() == 8 && score.comboIndex() == 0,"Peak combo or wrapped index differs");
    score.resolveShot({},1);
    expect(score.comboIndex() == -1 && score.resolveShot(triple(),1) == 30,"Miss did not break the combo");
    score.resolveShot(triple(),1);
    score.resolveShot({},18);
    expect(score.comboIndex() == 1 && score.resolveShot(triple(),1) == 60,
        "Special egg incorrectly reset ordinary matching state");
}
void testBabyOrderAndRoundBonus()
{
    StompedScore normal(2);
    for (unsigned i = 0; i < 3; ++i) { normal.resolveShot(triple(),1); }
    auto baby = triple();
    baby.matched[0].cell |= 0x100;
    expect(normal.resolveShot(baby,1) == 350,"Bonus baby did not use the pre-match combo before the group award");
    for (int difficulty = 1; difficulty <= 3; ++difficulty) {
        StompedScore score(difficulty);
        expect(score.awardClearBonus() == 0,"Clear bonus awarded during play");
        score.resolveShot(triple(8),1);
        const auto initial = score.total();
        score.beginClear();
        const unsigned expected = difficulty == 1 ? 500 : difficulty == 2 ? 1000 : 2000;
        expect(score.comboIndex() == -1 && score.awardClearBonus() == expected && score.awardClearBonus() == 0,
            "Round bonus scaling, streak reset or duplicate guard differs");
        const auto lateMatch = StompedScore::calculate(3,0,-1,difficulty);
        expect(score.total() == initial+expected && score.resolveShot(triple(),1) == lateMatch,
            "An already flying egg stopped scoring during Cleared");
        score.startRound();
        expect(score.total() == initial+expected+lateMatch && score.resolveShot(triple(),1) != 0,
            "Next round lost total score");
    }
}
void testPointBonuses()
{
    constexpr unsigned expected[3][3] = {{20,50,70},{50,100,150},{100,200,300}};
    for (int difficulty = 1; difficulty <= 3; ++difficulty) {
        StompedScore score(difficulty);
        for (unsigned i = 0; i < 3; ++i) { score.resolveShot(triple(),1); }
        expect(score.comboIndex() == 2,"Point bonus fixture did not establish its combo");
        auto total = score.total();
        for (unsigned type = 8; type <= 10; ++type) {
            const auto base = expected[difficulty-1][type-8];
            expect(score.awardPointBonus(type) == base && score.comboIndex() == 2,
                "Point bonus included a combo, changed the streak or used the wrong difficulty rounding");
            expect(score.awardPointBonus(type,14) == base*24,"Point bonus ignored active multipliers");
            total += base*25;
        }
        expect(score.total() == total,"Point pickup awards did not reach the total");
        score.beginClear();
        expect(score.awardPointBonus(8) == 0 && score.total() == total,"Frozen winning phase accepted a point bonus");
        score.startRound();
        expect(score.awardPointBonus(8) == expected[difficulty-1][0],"Point awards stayed locked in the next round");
    }
}
void testBombScoring()
{
    constexpr unsigned blastAwards[] = {160,330,660}, babyAwards[] = {140,280,560};
    for (int difficulty = 1; difficulty <= 3; ++difficulty) {
        StompedScore score(difficulty);
        for (unsigned i = 0; i < 3; ++i) { score.resolveShot(triple(),1); }
        const auto initial = score.total();
        auto blast = triple(8);
        blast.bombHits = 3;
        expect(score.resolveBomb(blast) == blastAwards[difficulty-1] && score.comboIndex() == 2,
            "Bomb did not score raw=10*hits with the existing combo, or multiplied by detached eggs");
        expect(score.resolveBomb({}) == 0 && score.comboIndex() == 2,"Empty bomb reset or rewarded the combo");
        blast.matched[0].cell |= 0x100;
        expect(score.resolveBomb(blast,2) == 2*(blastAwards[difficulty-1]+babyAwards[difficulty-1]) &&
            score.comboIndex() == 2 && score.bestCombo() == 2,"Bomb baby award, multiplier or unchanged combo differs");
        expect(score.total() == initial+3*blastAwards[difficulty-1]+2*babyAwards[difficulty-1],
            "Bomb awards did not reach the total");
        EggResolution indestructible;
        indestructible.bombHits = 1;
        expect(score.resolveBomb(indestructible) == StompedScore::calculate(10,0,2,difficulty),
            "Occupied non-removable blast target was omitted from the score");
        score.beginClear();
        expect(score.resolveBomb(blast) == StompedScore::calculate(30,0,-1,difficulty)+StompedScore::calculate(25,0,-1,difficulty),
            "An already flying bomb stopped scoring during Cleared");
    }
}
void testPopupAwards()
{
    StompedScore score(1);
    auto group = triple();
    group.matched[0] = {{4,1},0x101};
    expect(score.resolveShot(group,1,14) == (120+10)*24,"Popup fixture score differs");
    const auto& awards = score.lastAwards();
    expect(awards.size() == 2 && awards[0].kind == ScoreAward::Kind::Baby && awards[0].cell.column == 4 &&
        awards[0].cell.row == 1 && awards[0].text() == "+120x2x3x4" && awards[1].kind == ScoreAward::Kind::Match &&
        awards[1].text() == "+10x2x3x4","Baby/group event order, location or unmultiplied popup text differs");
    score.resolveShot({},1);
    expect(score.lastAwards().empty(),"Miss repeated the previous popup awards");
    score.resolveBomb({});
    expect(score.lastAwards().empty(),"Empty bomb generated a popup");
    score.awardPointBonus(8,2);
    expect(score.lastAwards().size() == 1 && score.lastAwards()[0].kind == ScoreAward::Kind::Point &&
        score.lastAwards()[0].text() == "+20x2","Point pickup popup used the final multiplied total");
    score.beginClear(); score.awardClearBonus();
    expect(score.lastAwards().size() == 1 && score.lastAwards()[0].kind == ScoreAward::Kind::Clear &&
        score.lastAwards()[0].text() == "+500","Completion popup text differs");
    score.awardClearBonus();
    expect(score.lastAwards().empty(),"Repeated completion check generated a duplicate popup");
}
} // namespace
int main()
{
    try { testDifficultyAndDetached(); testComboCycle(); testBabyOrderAndRoundBonus(); testPointBonuses(); testBombScoring(); testPopupAwards(); }
    catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
    std::cout << "Stomped score, combos, detached multiplier, bonus baby and clear awards passed\n";
}
