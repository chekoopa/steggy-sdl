#include "generated_grid.h"
#include <iostream>
#include <stdexcept>

namespace {
void expect(bool v, const char* message) { if (!v) { throw std::runtime_error(message); } }
void randomOrder()
{
    StompedGrid grid; grid.setEggTypeLimit(2); GridDynamites d;
    const unsigned draws[] = {0,0,2,1}; unsigned count = 0;
    const auto next = [&] { expect(count < 4,"Extra color or dynamite draw"); return draws[count++]; };
    expect(generateEggRow(grid,d,0,99,next) == 3 && count == 4,"Row RNG consumption changed");
    expect(grid.cell(0,0) == 1 && grid.cell(1,0) == 1 && grid.cell(2,0) == 2,"Attachment draw was not interleaved with colors");
    expect(d.count() == 1 && d.at({1,0}) && d.at({1,0})->frame == 2 && d.at({1,0})->x == 49,"Generated dynamite variant or position changed");
    const auto noDraw = []() -> std::uint32_t { throw std::runtime_error("Unexpected MT draw"); };
    // Same-colored neighbor has its own dynamite, so it cannot produce one here.
    placeGeneratedEgg(grid,d,{2,0},1,0,noDraw);
    expect(d.count() == 1,"Attached neighbor created another dynamite");
}
void geometryAndFlags()
{
    for (const int width : {32,33,48,49,65,66,306,437,490}) { for (int row : {0,1,98,99}) {
        StompedGrid grid; grid.lastRow = -1; grid.setEggTypeLimit(3); GridDynamites d;
        unsigned calls = 0;
        const auto count = generateEggRow(grid,d,row,width,[&] { return calls++; });
        const unsigned expected = unsigned((width-(row%2 ? 16 : 0))/33);
        expect(count == expected && grid.lastRow == float(row),"Staggered width boundary or empty-row lastRow changed");
        expect(grid.cell(int(count),row) == 0,"Row extended beyond native right edge");
    } }
    StompedGrid grid; grid.lastRow = 10; grid.setEggTypeLimit(3); grid.cells[402] = 0xabcdef14;
    GridDynamites d;
    unsigned calls = 0;
    placeGeneratedEgg(grid,d,{4,2},19,5,[&] { return calls++; });
    expect(grid.cell(4,2) == ((0xabcdef14u&0xffffe000u)|19|(5<<9)) && grid.lastRow == 10 && grid.eggTypeLimit() == 19 && calls == 0,
        "SetCell flags, lastRow retention, special type or palette changed");
    // Both stagger parities, including the lower diagonal, count as neighbors.
    for (const auto p : {EggCellPosition{4,2},EggCellPosition{4,3}}) {
        for (int delta : {-1,1}) {
            grid = {}; grid.setEggTypeLimit(3); d = {};
            const int diagonal = p.row%2 ? p.column+1 : p.column-1;
            grid.cells[std::size_t(diagonal*100+p.row+delta)] = 2;
            placeGeneratedEgg(grid,d,p,2,0,[&] { return calls++; });
            expect(d.count() == 1 && d.at(p),"Staggered attachment neighbor was missed");
        }
    }
}
void scroll()
{
    StompedGrid grid; grid.setEggTypeLimit(2); grid.originY = -9; grid.lastRow = 3;
    grid.cells[0] = 0x40000001; grid.cells[3] = 0x1202; grid.cells[1403] = 19;
    GridDynamites d; d.load({{0,0}},[] { return 2u; });
    GridHatchMarks marks;
    // Create a native-style temporary mark through the existing marker API.
    grid.serializedTail[0] = 160; grid.serializedTail[23] = 1;
    unsigned i = 0; const unsigned markDraws[] = {0,0,0,5};
    marks.loaded(grid); marks.update(grid,306,0,[&] { expect(i < 4,"Extra hatch draw"); return markDraws[i++]; });
    expect(marks.objects().size() == 1,"Could not construct scroll marker");
    const auto oldMark = marks.objects().front();
    const auto oldDynamite = *d.at({0,0}); const auto oldCells = grid.cells;
    const auto next = [] { return 1u; };
    insertGeneratedRows(grid,d,marks,306,next);
    expect(grid.originY == -9 && grid.lastRow == 5,"Row insertion changed Y or added the wrong row count");
    for (int col = 0; col < 15; ++col) { for (int row = 0; row <= 3; ++row) {
        expect(grid.cell(col,row+2) == oldCells[std::size_t(col*100+row)],"Scroll lost cell flags or an off-width cell");
    } }
    expect(d.at({0,2}) && d.at({0,2})->y == oldDynamite.y+66 && d.at({0,2})->frame == oldDynamite.frame,"Scroll rebuilt the existing dynamite");
    expect(marks.objects().front().cell.row == oldMark.cell.row+2 && marks.objects().front().remaining == oldMark.remaining,
        "Scroll lost marker identity or lifetime");
    expect(grid.cell(8,0) != 0 && grid.cell(7,1) != 0 && grid.cell(9,0) == 0 && grid.cell(8,1) == 0,"New row width changed");
    // Native lastRow is increased only after both generators have updated it.
    for (float previous : {-1.f,0.f,1.f}) {
        grid = {}; grid.lastRow = previous; grid.setEggTypeLimit(3); d = {}; marks = {};
        insertGeneratedRows(grid,d,marks,306,next);
        expect(grid.lastRow == 3,"Empty/short grid lost native lastRow update order");
    }
    grid.lastRow = 98; const auto before = grid.cells;
    bool rejected = false; try { insertGeneratedRows(grid,d,marks,306,next); } catch (const std::invalid_argument&) { rejected = true; }
    expect(rejected && grid.cells == before,"Unsupported scroll partially overwrote the grid");
}
}
int main()
{
    try { randomOrder(); geometryAndFlags(); scroll(); std::cout << "Generated rows: MT interleaving, attachments, width/parity and two-row scroll passed\n"; return 0; }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
