#include "grid_objects.h"
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
void expect(bool v, const char* message) { if (!v) { throw std::runtime_error(message); } }
struct Random : EggRandomSource {
    unsigned calls = 0, mt = 0, first = 2, repeated = 2;
    std::vector<unsigned> bounds;
    unsigned range(unsigned bound) override {
        bounds.push_back(bound);
        const auto value = calls++ == 0 ? first : repeated;
        return value%bound;
    }
    std::uint32_t fallback() override { return mt++; }
};
void preparation()
{
    StompedGrid source;
    source.lastRow = 10; source.setEggTypeLimit(4);
    source.cells[0] = 0x12340014; source.cells[100+10] = 2;
    source.cells[200+2] = 1; // Above the seven-row palette; must not be accepted.
    source.cells[300+10] = 20; // lastRow is excluded from replacement.
    source.attachments = {{0,0},{1,10}};
    Random random; random.first = 1;
    auto ready = prepareStompedGrid(source,random);
    expect(ready.grid.cells[0] == 0x12340002 && ready.grid.cells[310] == 20,
        "Random grid color, flag preservation or final-row exclusion differs");
    expect(random.calls == 2 && random.mt == 2 && ready.dynamites.count() == 2,
        "Grid preparation changed random consumption or attachment count");
    expect(source.cells[0] == 0x12340014,"Preparation mutated the serialized source");
    source.cells.fill(0); source.lastRow = 9; source.cells[0] = 20;
    Random fallback;
    auto empty = prepareStompedGrid(source,fallback);
    expect(fallback.calls == 52 && fallback.bounds.back() == 4 && empty.grid.cells[0] == 3 && empty.grid.lastRow == 0,
        "Absent palette did not consume 51 candidates, fallback and trim empty bottom rows");
    source.cells[8] = 2;
    struct LastCandidate : Random {
        unsigned range(unsigned bound) override { bounds.push_back(bound); return ++calls == 51 ? 2 : 0; }
    } last;
    auto ignored = prepareStompedGrid(source,last);
    expect(last.calls == 52 && ignored.grid.cells[0] == 1,"The 51st candidate was incorrectly accepted");
}
void hatchMarks()
{
    expect(GridHatchMarks::period(0) == 10100 && GridHatchMarks::period(0.5f) == 5100 &&
        GridHatchMarks::period(1) == 100,"Stomped hatch period differs from x87 arithmetic");
    try { GridHatchMarks::period(1.01f); throw std::runtime_error("Invalid period accepted"); }
    catch (const std::invalid_argument&) {}
    StompedGrid grid;
    grid.originY = 25; grid.lastRow = 3; grid.serializedTail[0] = 160;
    grid.serializedTail[23] = 1; grid.cells[402] = 0x601;
    GridHatchMarks marks; marks.loaded(grid);
    const unsigned draws[] = {0,140,50,5};
    unsigned calls = 0;
    marks.update(grid,304,0,[&] { return draws[calls++]; });
    expect(calls == 4 && grid.cells[402] == 0x701 && marks.objects().size() == 1 &&
        marks.objects()[0].cell.column == 4 && marks.objects()[0].cell.row == 2 &&
        marks.objects()[0].remaining == 699,"Spawn position, bonus preservation, lifetime or birth tick differs");
    grid.serializedTail[23] = 0;
    const auto unexpected = []() -> std::uint32_t { throw std::runtime_error("Disabled hatch spawning consumed RNG"); };
    for (unsigned i = 0; i < 698; ++i) { marks.update(grid,304,0,unexpected); }
    expect(marks.objects()[0].remaining == 1 && (grid.cells[402]&0x100),"Hatch flag expired before its final tick");
    marks.update(grid,304,0,unexpected);
    expect(marks.objects().empty() && grid.cells[402] == 0x601,"Hatch timeout did not clear only its own flag");

    grid.serializedTail[23] = 1; calls = 0; marks.loaded(grid);
    marks.update(grid,304,0,[&] { return draws[calls++]; });
    calls = 0;
    marks.update(grid,304,0,[&] { return draws[calls++]; });
    expect(calls == 3 && marks.objects().size() == 1 && !(grid.cells[402]&0x100),
        "Rejected duplicate did not clear the flag without drawing a lifetime");
    grid.serializedTail[23] = 0; grid.cells[402] = 0x712;
    marks.loaded(grid); // Source body reload keeps old marker objects.
    marks.update(grid,304,0,unexpected);
    expect(marks.objects().size() == 1 && (grid.cells[402]&0x100),
        "Reload removed a live timer or special nonempty type expired it");
    grid.cells[402] = 0x700;
    marks.update(grid,304,0,unexpected);
    expect(marks.objects().empty() && grid.cells[402] == 0x600,"Empty cell did not cancel its old timer");

    // Failed construction with cached bottom <= 0 still destructs cell (0,0).
    grid.serializedTail[0] = 0; grid.serializedTail[23] = 1; grid.cells[0] = 0x101;
    marks.loaded(grid); calls = 0;
    marks.update(grid,304,0,[&] { ++calls; return 0; });
    expect(calls == 1 && grid.cells[0] == 1,"Nonpositive cached bottom consumed coordinates or skipped failed destruction");
    for (unsigned variant = 0; variant < 8; ++variant) {
        StompedGrid sample;
        sample.lastRow = 1; sample.serializedTail[0] = 100; sample.serializedTail[23] = 1; sample.cells[1] = 1;
        GridHatchMarks timer; timer.loaded(sample); unsigned n = 0;
        const unsigned script[] = {0,0,33,variant};
        timer.update(sample,304,0,[&] { return script[n++]; });
        expect(n == 4 && timer.objects()[0].remaining == 199+100*int(variant),"Hatch lifetime variant differs");
    }
    StompedGrid malformed;
    malformed.serializedTail[0] = malformed.serializedTail[1] = malformed.serializedTail[2] = 255;
    malformed.serializedTail[3] = 127; malformed.serializedTail[23] = 1;
    GridHatchMarks outside; outside.loaded(malformed); unsigned outsideCalls = 0;
    const unsigned outsideDraws[] = {0,0,2147483646};
    outside.update(malformed,304,0,[&] { return outsideDraws[outsideCalls++]; });
    expect(outsideCalls == 3 && outside.objects().empty(),"Out-of-grid cached coordinate indexed memory or selected a lifetime");
    // Odd rows apply their stagger before signed division, so x=0 maps to col 0.
    grid.serializedTail[0] = 100; grid.cells[1] = 1; marks.loaded(grid); calls = 0;
    const unsigned odd[] = {0,0,33,7};
    marks.update(grid,304,0,[&] { return odd[calls++]; });
    expect(calls == 4 && grid.cells[1] == 0x101 && marks.objects()[0].remaining == 899,
        "Odd-row signed division or maximum lifetime differs");
}
void shaking()
{
    EggShake random(1);
    expect(random.nextOffset() == std::pair<int,int>{1,4} && random.nextOffset() == std::pair<int,int>{3,0},
        "CRT shake sequence or x/y call order differs");
    for (unsigned i = 0; i < 1000; ++i) {
        const auto p = random.nextOffset();
        expect(p.first >= -4 && p.first <= 4 && p.second >= -4 && p.second <= 4,
            "Shake offset exceeded native bounds");
    }
}
void dynamites()
{
    GridDynamites objects;
    unsigned calls = 0;
    objects.load({{3,1},{4,2},{5,3}},[&] { return calls++; });
    expect(calls == 3 && objects.count() == 3,"Dynamite construction did not consume one MT value per entry");
    const auto first = *objects.at({3,1});
    expect(first.x == 131 && first.y == 33 && first.frame == 0 && first.vx < 0 && first.vy < 0,
        "Initial local coordinates or tilt differs");
    expect(objects.at({4,2})->frame == 1 && objects.at({5,3})->vx > 0,"Tilt variants differ");
    for (unsigned i = 0; i < 20; ++i) { objects.update(); }
    const auto fully = *objects.at({3,1});
    expect(fully.age == 5 && std::abs(fully.x-(first.x+first.vx*20)) < 0.001f,
        "Dynamite did not extend for exactly twenty updates");
    for (unsigned i = 0; i < 21; ++i) { objects.update(); }
    expect(objects.at({3,1})->x == fully.x && objects.at({3,1})->age == 5 &&
        std::abs(objects.at({3,1})->spark-0.15f) < 0.0001f,"Extension or spark wrap differs");
    StompedGrid grid; grid.originY = -0.75f;
    const auto world = GridDynamites::world(fully,grid,288);
    expect(world.first == int(fully.x)+106 && world.second == int(-0.75+int(fully.y)),
        "World position lost the source's two truncations");
    expect(objects.take({3,1}) && !objects.take({3,1}) && objects.count() == 2,"Removal left a live cell pointer");
    objects.load({{1,1},{1,1}},[&] { return calls++; });
    expect(objects.count() == 1 && objects.at({1,1})->frame == 1,"Duplicate cell did not keep its last serialized entry");
    auto before = calls;
    try { objects.load({{0,0},{15,0}},[&] { return calls++; }); throw std::runtime_error("Invalid cell accepted"); }
    catch (const std::invalid_argument&) {}
    expect(calls == before && objects.count() == 1,"Malformed attachment consumed RNG or replaced live objects");
    FallingDynamite falling(100,300,2);
    const auto gravity = falling.gravity;
    expect(falling.update() && falling.y == 300 && falling.vy == gravity,"Falling dynamite moved on its birth update");
    falling.update();
    expect(std::abs(falling.y-(300+gravity/6)) < 0.0001f,"Falling dynamite gravity differs");
    unsigned ticks = 0;
    while (falling.update() && ++ticks < 500) {}
    expect(falling.y > 650 && ticks < 500,"Falling dynamite never expired");
}
}
int main()
{
    try { preparation(); dynamites(); hatchMarks(); shaking(); std::cout << "Grid objects passed\n"; return 0; }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
