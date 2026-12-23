#include "lightbulb_bonus.h"
#include "egg_flight.h"

#include <cmath>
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
    result.lastRow = 0;
    return result;
}
void testCollectionAndLifetime()
{
    auto board = grid();
    LightbulbBonus bonus;
    bonus.collect({{4,2},1},board,306);
    expect(bonus.collections().empty(),"Ordinary egg spawned a lightbulb");
    bonus.collect({{4,2},0x201},board,306);
    expect(bonus.collections().size() == 1 && bonus.collections()[0].x == 245 && bonus.collections()[0].y == 97,
        "Collection did not start at the original cell offset");
    for (unsigned i = 0; i < 19; ++i) { bonus.updateScene(); }
    expect(bonus.effects().empty() && std::abs(bonus.collections()[0].x-395.1f) < 0.001f &&
        std::abs(bonus.collections()[0].y-185.35f) < 0.001f,"Collection integration or lifetime differs");
    bonus.updateScene();
    expect(bonus.collections().empty() && bonus.effects().size() == 1 && !bonus.active(),
        "Collection must activate after 20 ticks, with its flag visible next update");
    bonus.updateActive();
    expect(bonus.active() && bonus.effects()[0].remaining == 5999 && bonus.effects()[0].radius == 1,
        "New lightbulb timer did not enter the active update");
    for (unsigned i = 1; i < 5500; ++i) { bonus.updateActive(); }
    expect(bonus.effects()[0].remaining == 500 && bonus.effects()[0].visible && bonus.effects()[0].radius == 45,
        "Stomped radius or blink threshold differs");
    bonus.updateActive();
    expect(!bonus.effects()[0].visible,"Last 499 ticks did not start blinking");
    for (unsigned i = 0; i < 15; ++i) { bonus.updateActive(); }
    expect(bonus.effects()[0].visible,"Blink did not toggle after fifteen updates");
    while (bonus.effects()[0].remaining > 0) { bonus.updateActive(); }
    expect(bonus.active(),"Zero-remaining tick expired too early");
    bonus.updateActive();
    expect(!bonus.active() && bonus.effects().empty(),"Expired lightbulb retained its bonus flag");
}
void testClearingAndStacking()
{
    const auto board = grid();
    LightbulbBonus bonus;
    bonus.collect({{4,2},0x201},board,306);
    for (unsigned i = 0; i < 20; ++i) { bonus.updateScene(); }
    bonus.updateActive();
    bonus.collect({{5,2},0x201},board,306);
    bonus.clearEffects();
    expect(!bonus.active() && bonus.effects().empty() && bonus.collections().size() == 1,
        "Winning clear discarded an in-transit icon or retained an active effect");
    for (unsigned i = 0; i < 20; ++i) { bonus.updateScene(); }
    expect(bonus.effects().size() == 1 && bonus.effects()[0].offset == 20,
        "Subsequent collection lost its persistent orbit offset");
    bonus.updateActive();
    expect(bonus.active(),"In-transit collection could not activate after effect clearing");
    bonus.collect({{4,2},0x201},board,306);
    for (unsigned i = 0; i < 20; ++i) { bonus.updateScene(); }
    expect(bonus.effects().size() == 2 && bonus.effects()[1].offset == 40,"Repeated lightbulbs did not stack");
}
void testPredictionAndBonusWord()
{
    for (int angle : {0,60,300,87,273}) {
        auto board = grid();
        board.cells[400] = 0x80001f00u;
        const auto cells = board.cells;
        const auto tail = board.serializedTail;
        auto egg = EggFlight::launch(250,angle,4,1);
        const auto expected = egg.predictLanding(board,306);
        expect(expected.has_value() && board.cells == cells && board.serializedTail == tail && board.lastRow == 0,
            "Prediction changed the real grid or failed to find a landing");
        for (unsigned i = 0; i < 4097 && egg.state() == EggFlight::State::Flying; ++i) { egg.update(board,306); }
        expect(egg.state() == EggFlight::State::Attached && egg.landing().column == expected->column &&
            egg.landing().row == expected->row && ((board.cell(expected->column,expected->row)>>9)&15) == 1,
            "Predicted cell differs from flight or insertion lost the lightbulb");
    }
    auto board = grid();
    board.cells[400] = board.cells[401] = 4;
    board.lastRow = 1;
    auto egg = EggFlight::launch(250,0,4,1);
    for (unsigned i = 0; i < 200 && egg.state() == EggFlight::State::Flying; ++i) { egg.update(board,306); }
    const auto resolution = resolveEggMatch(board,egg.landing(),4);
    LightbulbBonus bonus;
    for (const auto& removed : resolution.matched) { bonus.collect(removed,board,306); }
    expect(resolution.matched.size() == 3 && bonus.collections().size() == 1,
        "Matching a bonus triple did not collect exactly one lightbulb");
}
} // namespace
int main()
{
    try { testCollectionAndLifetime(); testClearingAndStacking(); testPredictionAndBonusWord(); }
    catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
    std::cout << "Lightbulb transport, activation, lifetime, bonus word and landing prediction checks passed\n";
}
