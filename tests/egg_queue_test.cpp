#include "egg_queue.h"

#include <iostream>
#include <stdexcept>

namespace {
void expect(bool condition, const char* message)
{
    if (!condition) { throw std::runtime_error(message); }
}
StompedRound round()
{
    StompedRound result;
    result.eggSequence.fill(20);
    result.grid.lastRow = 0;
    result.grid.setEggTypeLimit(4);
    result.grid.cells[0] = 1;
    result.grid.cells[100] = 2;
    return result;
}
struct ScriptedRandom : EggRandomSource {
    std::vector<unsigned> values;
    unsigned repeat = 2, calls = 0, fallbackCalls = 0;
    std::uint32_t fallbackValue = 13;
    std::vector<unsigned> bounds;
    unsigned range(unsigned bound) override
    {
        bounds.push_back(bound);
        const auto value = calls < values.size() ? values[calls] : repeat;
        ++calls;
        expect(value < bound,"Invalid scripted random input");
        return value;
    }
    std::uint32_t fallback() override { ++fallbackCalls; return fallbackValue; }
};
void testStreams()
{
    EggRandom random(12345,0);
    const unsigned prefix[] = {3,0,4,5,18,12,11,11,10,2,1,4};
    for (unsigned i = 0; i < 1000; ++i) {
        const auto value = random.range(20);
        if (i < 12) { expect(value == prefix[i],"55-word stream prefix differs from the EXE recurrence"); }
        if (i == 54 || i == 55 || i == 999) {
            expect(value == (i == 54 ? 8u : i == 55 ? 6u : 7u),"55-word wraparound differs");
        }
    }
    const std::uint32_t mtPrefix[] = {1362922229,2143450242,44471691,564929546,152112058,2115140544,539914770,268830360};
    for (unsigned i = 0; i < 1000; ++i) {
        const auto value = random.fallback();
        if (i < 8) { expect(value == mtPrefix[i],"Legacy MT stream prefix differs"); }
        if (i == 623 || i == 624 || i == 999) {
            expect(value == (i == 623 ? 730882493u : i == 624 ? 74634703u : 1309179303u),"Legacy MT block boundary differs");
        }
    }
    EggRandom zero(0,0), explicitDefault(0x40000000u,4357);
    for (unsigned i = 0; i < 100; ++i) {
        expect(zero.range(7) == explicitDefault.range(7) && zero.fallback() == explicitDefault.fallback(),
            "Seed masking or zero-to-4357 MT initialization differs");
    }
}
void testQueueAndCutoff()
{
    auto source = round();
    source.eggSequence[0] = 1; source.eggSequence[1] = 4;
    source.extraSequence[20] = 7; // EXE's fixed bonus-index scan does not extend the prefix here.
    EggQueue queue(source);
    ScriptedRandom random;
    expect(queue.next(source.grid,random).type == 1 && queue.next(source.grid,random).type == 4 && random.calls == 0,
        "Scripted queue consumed randomness or changed order");
    queue.fired(4);
    for (unsigned i = 0; i < 300; ++i) {
        const auto egg = queue.next(source.grid,random);
        expect(egg.type == 2 && egg.bonus == 0,"Generated suffix changed type or retained an ignored bonus");
    }
    expect(queue.position() == 2,"Random suffix advanced past the serialized prefix");
    auto resetRound = source;
    resetRound.eggSequence.fill(20);
    random = {};
    random.values = {4,2}; // 4 is the previous fired type, even after the next round starts.
    queue.reset(resetRound);
    expect(queue.next(source.grid,random).type == 2 && random.calls == 2 && queue.position() == 1,
        "Round reset lost the fired-type exclusion or failed to rewind the queue");
    source.extraSequence[1] = 9; // A bonus at the last nonrandom type retains all 256 entries.
    EggQueue extended(source);
    extended.next(source.grid,random);
    expect(extended.next(source.grid,random).bonus == 9,"Explicit bonus was lost");
    for (unsigned i = 2; i < 256; ++i) {
        const auto egg = extended.next(source.grid,random);
        if (i == 20) { expect(egg.bonus == 7,"Retained late bonus was lost"); }
    }
    expect(extended.position() == 256 && extended.next(source.grid,random).bonus == 0 && extended.position() == 256,
        "Full-length queue crossed its array boundary");
}
void testCandidateRules()
{
    auto source = round();
    source.grid.lastRow = 20;
    source.grid.cells.fill(0);
    source.grid.cells[9] = 1; // Above the last eleven rows: not eligible.
    source.grid.cells[10] = 2;
    source.grid.cells[120] = 0x1203; // Low byte is used despite bonus bits.
    source.grid.cells[220] = 18; source.grid.cells[320] = 19;
    EggQueue queue(source);
    queue.fired(2);
    ScriptedRandom random;
    random.values = {0,1,18,19,2,3};
    expect(queue.next(source.grid,random).type == 3 && random.calls == 6,
        "Empty/special/old-row/previous color rejection differs");

    source = round();
    source.grid.cells[100] = 0;
    EggQueue single(source);
    single.fired(1);
    random = {};
    random.repeat = 1;
    expect(single.next(source.grid,random).type == 1 && random.calls == 52,
        "One-color retry did not retain the 51+1-call fallback behavior");

    // A valid candidate arriving on call 51 is still replaced with the previous type.
    EggQueue late(source);
    late.fired(2);
    random = {};
    random.values.assign(50,0); random.values.push_back(1);
    expect(late.next(source.grid,random).type == 2 && random.calls == 51,
        "Accepted 51st candidate bypassed original fallback behavior");

    source.grid.cells.fill(0);
    source.grid.lastRow = -1;
    EggQueue initial(source);
    random = {}; random.repeat = 0;
    expect(initial.next(source.grid,random).type == 1 && random.calls == 52 && random.bounds.back() == 4,
        "No-previous-type fallback did not use range(limit)+1");
    EggQueue bomb(source);
    bomb.fired(0);
    random = {}; random.repeat = 0;
    expect(bomb.next(source.grid,random).type == 2 && random.calls == 52 && random.fallbackCalls == 1,
        "Previous bomb did not use the separate MT fallback");
}
void testSharedVisualStream()
{
    EggRandom visual(12345,24690), reference(12345,24690);
    for (unsigned i = 0; i < 120; ++i) {
        expect(visual.nextVisual() == reference.fallback(),"Visual effects did not use the shared app MT stream");
    }
    expect(visual.fallback() == reference.fallback(),"Visual draws did not advance the post-bomb fallback stream");
    EggRandom untouched(12345,24690);
    for (unsigned i = 0; i < 100; ++i) {
        expect(visual.range(20) == untouched.range(20),"Visual draws changed the independent color-selection stream");
    }
}
void testRewardBonus()
{
    struct Case { bool suffix; int bottom; std::vector<unsigned> values, bounds; unsigned bonus; };
    const Case cases[] = {
        {false,300,{2},{6},1}, {false,301,{0},{3},5},
        {false,301,{1,2},{3,6},1}, {false,301,{1,0,2},{3,6,3},10},
        {false,-100,{0,0},{6,3},8},
        {true,360,{2,2},{20,6},1}, {true,361,{2,0},{20,2},5},
        {true,376,{2,1,0,1},{20,2,6,3},9}, {true,377,{2,1},{20,2},5}
    };
    for (const auto& test : cases) {
        auto source = round(); source.eggSequence[0] = 1;
        EggQueue queue(source); ScriptedRandom random;
        if (test.suffix) { queue.next(source.grid,random); }
        random.values = test.values; queue.reward(); queue.reward();
        const auto egg = queue.next(source.grid,random,test.bottom);
        expect(egg.bonus == test.bonus && queue.pendingBonus() == 0 && random.bounds == test.bounds,
            "Reward selection changed a threshold, random bound/order or coalescing rule");
    }
    auto source = round();
    source.eggSequence[0] = 18; source.eggSequence[1] = 15; source.eggSequence[2] = 1;
    source.eggSequence[3] = 0; source.eggSequence[4] = 1; source.extraSequence[2] = 9;
    EggQueue queue(source); ScriptedRandom random; random.values = {2};
    queue.reward();
    expect(queue.next(source.grid,random).bonus == 0 && queue.next(source.grid,random).bonus == 0 &&
        queue.next(source.grid,random).bonus == 9 && queue.pendingBonus() == 20 && random.calls == 0,
        "A special or explicitly bonused egg consumed the pending reward");
    const auto bomb = queue.next(source.grid,random,0);
    expect(bomb.type == 0 && bomb.bonus == 1 && queue.pendingBonus() == 0 && random.calls == 1,
        "Native type<15 eligibility did not include a bomb");
    expect(queue.next(source.grid,random).bonus == 0,"One reward was applied twice");
    queue.reward(); queue.reset(source);
    expect(queue.pendingBonus() == 0,"Round reset retained a reward");
    queue.reward(); queue.clearReward(); expect(queue.pendingBonus() == 0,"Winning branch retained a reward");
}
void testSharedAppRandom()
{
    auto shared = std::make_shared<Sexy::LegacyMTRand>(24690);
    Sexy::LegacyMTRand reference(24690);
    EggRandom game(12345,0,shared);
    expect(game.nextVisual() == reference.Next() && shared->Next() == reference.Next(),"App and game did not share the MT stream");
    auto prepared = game; prepared.nextVisual();
    expect(game.nextVisual() == reference.Next(),"Preparing a round mutated the live app MT before commit");
    prepared.nextVisual(); game = std::move(prepared); reference.Next();
    expect(game.visualRandom() == shared && shared->Next() == reference.Next(),"Committing a round lost the shared MT identity or position");
}
} // namespace
int main()
{
    try { testStreams(); testQueueAndCutoff(); testCandidateRules(); testSharedVisualStream(); testRewardBonus(); testSharedAppRandom(); }
    catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
    std::cout << "Legacy game RNG streams, scripted queue and random color selection checks passed\n";
}
