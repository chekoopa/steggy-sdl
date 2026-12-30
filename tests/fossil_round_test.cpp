#include "fossil_round.h"
#include <iostream>
#include <stdexcept>

namespace {
void expect(bool v, const char* message) { if (!v) { throw std::runtime_error(message); } }
FossilField generated(FossilMode mode)
{
    unsigned draws = 0;
    auto f = generateFossilPipe(initialFossilRound(mode),[&] { return draws++; });
    expect(f.grid.lastRow == 4 && f.grid.originY == -181 && f.config.width == 288,"PIPE geometry changed");
    expect(f.grid.serializedTail[23] == 1 && f.grid.serializedTail[28] == 0,"Fossil grid flags changed");
    unsigned count = 0;
    for (int col = 0; col < 15; ++col) { for (int row = 0; row < 100; ++row) {
        const auto type = f.grid.cell(col,row)&255;
        if (type) { ++count; expect(col >= 2 && col <= 5 && row < 5,"PIPE cell escaped its centered rectangle"); }
    } }
    expect(count == 20 && draws >= 20,"PIPE lost a placement or skipped color RNG");
    return f;
}
void configsAndStreams()
{
    const auto s = generated(FossilMode::Strategic), p = generated(FossilMode::Panic);
    expect(s.grid.eggTypeLimit() == 4 && s.hatchPeriodTicks == 800 && s.config.kroneySeconds == 50 &&
        s.config.fallSpeed == 0.02f && s.config.fallSpeedUp == 0.01f,"Strategic first table changed");
    expect(p.grid.eggTypeLimit() == 3 && p.hatchPeriodTicks == 1000 && p.config.kroneySeconds == 20 &&
        p.config.fallSpeedUp == 0.04f,"Panic first table changed");
    unsigned draws = 0;
    const auto f = generateFossilPipe(initialFossilRound(FossilMode::Strategic),[&] { ++draws; return 0u; });
    // Every color draw is immediately followed by native SetCell. Identical
    // colors produce attached dynamites, whose variants share this stream.
    expect(draws > 20 && draws == 20+f.dynamites.count(),"Dynamite variants did not share the color stream");
    bool threw = false; auto unsupported = initialFossilRound(FossilMode::Strategic); unsupported.part = 2;
    try { generateFossilPipe(unsupported,[] { return 0u; }); } catch (const std::invalid_argument&) { threw = true; }
    expect(threw,"Unverified Fossil fragment was accepted");
}
void footprint()
{
    auto f = generated(FossilMode::Strategic);
    FossilFragmentMask mask{188,152,std::vector<std::uint8_t>(188*152)};
    const auto set = [&](int x, int y, unsigned alpha) { mask.alpha[std::size_t(y*mask.width+x)] = std::uint8_t(alpha); };
    set(71,112,11); set(81,112,11); set(61,112,11); set(71,127,10); // Three strict >10 samples.
    const auto original = f.grid.cell(2,4);
    placeFossilFragment(f,mask);
    expect(f.grid.cell(2,4) == original && (f.grid.cell(3,4)&255) == 50,"Three samples stamped shape, or anchor missing");
    f.grid.cells[204] = 0x1f02u; // Preserve bit8 and bonus bits during a native byte write.
    set(71,127,11);
    const auto beforeY = f.grid.originY, beforeRow = f.grid.lastRow;
    placeFossilFragment(f,mask);
    expect(f.grid.cell(2,4) == 0x1f33u,"Four samples did not stamp51 while retaining upper bits");
    expect(f.grid.originY == beforeY && f.grid.lastRow == beforeRow,"Stamp changed grid geometry");
    auto invalid = mask; invalid.alpha.pop_back(); bool threw = false;
    const auto cells = f.grid.cells;
    try { placeFossilFragment(f,invalid); } catch (const std::invalid_argument&) { threw = true; }
    expect(threw && f.grid.cells == cells,"Malformed mask mutated the grid");
}
}
int main()
{
    try { configsAndStreams(); footprint(); std::cout << "Fossil first tables, PIPE shared RNG, alpha footprint and anchor passed\n"; return 0; }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
