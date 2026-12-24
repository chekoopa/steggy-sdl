#include "timed_bonuses.h"
#include "stomped_score.h"

#include <iostream>
#include <stdexcept>

namespace {
void expect(bool condition, const char* message)
{
    if (!condition) { throw std::runtime_error(message); }
}
StompedGrid grid()
{
    StompedGrid result;
    result.originY = 25;
    return result;
}
void collect(TimedBonuses& bonuses, unsigned type)
{
    bonuses.collect({{4,2},1u | (type<<9)},grid(),306);
}
void tick(TimedBonuses& bonuses, unsigned count)
{
    for (unsigned i = 0; i < count; ++i) { bonuses.updateActive(); bonuses.updateScene(); }
}
EggResolution triple()
{
    EggResolution result;
    result.matched = {{{4,0},1},{{4,1},1},{{4,2},1}};
    return result;
}
void testTypesAndDurations()
{
    TimedBonuses bonuses;
    for (unsigned type = 1; type <= 4; ++type) { collect(bonuses,type); }
    collect(bonuses,6);
    expect(bonuses.collections().size() == 4 && !TimedBonuses::supports(6),"Unsupported effect entered the timed bonus list");
    tick(bonuses,19);
    expect(bonuses.mask() == 0 && bonuses.effects().empty(),"Multiplier became active before collection arrival");
    tick(bonuses,1);
    expect(bonuses.mask() == 0 && bonuses.effects().size() == 4,"Arrival skipped the next-update flag delay");
    for (unsigned i = 0; i < 4; ++i) {
        const auto& effect = bonuses.effects()[i];
        expect(effect.type == i+1 && effect.offset == i*20 && effect.remaining == (i == 0 ? 6000 : 3000),
            "Effect type, offset or initial duration differs");
    }
    tick(bonuses,1);
    expect(bonuses.mask() == 15 && bonuses.active(1) && bonuses.active(4),"Timed effect masks were not combined with OR");
    tick(bonuses,2999);
    expect(bonuses.mask() == 15 && bonuses.effects()[1].remaining == 0,"Multiplier expired before the zero-remaining update");
    tick(bonuses,1);
    expect(bonuses.mask() == 1 && bonuses.effects().size() == 1 && bonuses.effects()[0].type == 1,
        "Multiplier expiry also removed the longer lightbulb effect");
}
void testDuplicatesAndBlinking()
{
    TimedBonuses bonuses;
    collect(bonuses,2);
    tick(bonuses,21);
    collect(bonuses,2);
    tick(bonuses,121);
    expect(bonuses.effects().size() == 2 && bonuses.mask() == 2 && !bonuses.active(1),
        "Duplicate multiplier changed its bit or enabled the lightbulb");
    const int first = bonuses.effects()[0].remaining, second = bonuses.effects()[1].remaining;
    expect(second-first == 21,"Duplicate multiplier refreshed the first effect instead of retaining a separate timer");
    tick(bonuses,unsigned(first)+1);
    expect(bonuses.effects().size() == 1 && bonuses.mask() == 2 && bonuses.effects()[0].remaining == 20,
        "First duplicate expiry removed or refreshed the second effect");
    tick(bonuses,21);
    expect(bonuses.mask() == 0,"Final duplicate expiry retained its score multiplier");

    collect(bonuses,4);
    tick(bonuses,20);
    tick(bonuses,2500);
    expect(bonuses.effects()[0].remaining == 500 && bonuses.effects()[0].visible,"Multiplier blink started before remaining<500");
    tick(bonuses,1);
    expect(!bonuses.effects()[0].visible && bonuses.mask() == 8,"Blink disabled the effect's scoring mask");
    tick(bonuses,15);
    expect(bonuses.effects()[0].visible,"Multiplier blink period differs");
}
void testScoringAndClear()
{
    TimedBonuses bonuses;
    StompedScore score(2);
    expect(score.resolveShot(triple(),1,bonuses.mask()) == 30,"Initial match was multiplied before collection");
    collect(bonuses,2);
    tick(bonuses,21);
    expect(score.resolveShot(triple(),1,bonuses.mask()) == 60,"Active x2 was not applied to the next match");
    collect(bonuses,3); collect(bonuses,4);
    tick(bonuses,21);
    expect(bonuses.mask() == 14 && score.resolveShot(triple(),1,bonuses.mask()) == 1440,
        "Combined x2/x3/x4 did not multiply the third-match combo award by 24");
    collect(bonuses,3);
    bonuses.clearEffects();
    expect(bonuses.mask() == 0 && bonuses.collections().size() == 1,"Round clearing lost an in-transit multiplier");
    score.beginClear();
    expect(score.awardClearBonus() == 1000,"Cleared multipliers affected the round completion bonus");
    tick(bonuses,21);
    expect(bonuses.mask() == 4 && bonuses.effects()[0].type == 3,"In-transit multiplier lost its type during clearing");
}
void testRaiseDuration()
{
    TimedBonuses bonuses;
    collect(bonuses,5);
    tick(bonuses,20);
    expect(bonuses.mask() == 0 && bonuses.effects().size() == 1 && bonuses.effects()[0].remaining == 400,
        "Raise did not use its own 400-tick timer after collection");
    tick(bonuses,1);
    expect(bonuses.active(5) && bonuses.mask() == 16 && !bonuses.effects()[0].visible,
        "Raise must blink from its first active update without losing its flag");
    StompedScore score(2);
    expect(score.resolveShot(triple(),1,bonuses.mask()) == 30,"Raise flag altered scoring");
    tick(bonuses,399);
    expect(bonuses.active(5) && bonuses.effects()[0].remaining == 0,"Raise expired before remaining reached zero");
    tick(bonuses,1);
    expect(bonuses.mask() == 0 && bonuses.effects().empty(),"Raise survived its 401st active update");
}
} // namespace
int main()
{
    try { testTypesAndDurations(); testDuplicatesAndBlinking(); testScoringAndClear(); testRaiseDuration(); }
    catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
    std::cout << "Timed multiplier types, masks, independent expiry, blinking and scoring checks passed\n";
}
