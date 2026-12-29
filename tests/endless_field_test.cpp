#include "endless_field.h"
#include "LegacyMTRand.h"
#include <iostream>
#include <stdexcept>

namespace {
void expect(bool v, const char* message) { if (!v) { throw std::runtime_error(message); } }
void starts()
{
    for (int difficulty = 1; difficulty <= 3; ++difficulty) {
        unsigned calls = 0;
        auto field = makeEndlessField(difficulty,[&] { ++calls; return 0u; });
        // All-one field: each row's horizontal matching attachments alternate.
        // Vertical neighbors affect later rows, so pin the full callback count.
        expect(field.grid.originY == -214 && field.grid.lastRow == 5 && field.width == 306 && field.center == 250,"Endless starting geometry changed");
        unsigned eggs = 0;
        for (int col = 0; col < 15; ++col) { for (int row = 0; row < 100; ++row) {
            const auto word = field.grid.cell(col,row);
            if (word) { ++eggs; expect(word == 1 && row < 6 && col < (row%2 ? 8 : 9),"Initial row has wrong type, stagger or extent"); }
        } }
        expect(eggs == 51 && field.dynamites.count() == 36 && calls == 87,"Initial field lost colors/attachment MT draws");
        expect(field.grid.eggTypeLimit() == unsigned(difficulty == 1 ? 3 : difficulty == 2 ? 4 : 6),"Endless difficulty palette differs");
        expect(field.pendingBonus == unsigned(difficulty != 3) && field.kroneySeconds == 60,"Normal Endless startup reward or Kroney differs");
        expect(field.hatchPeriodTicks == unsigned(difficulty == 1 ? 2000 : difficulty == 2 ? 1000 : 400),"Endless hatch period differs");
        expect(field.descent.rate() == 0.04f && field.descent.cooldown() == 0,"Endless initial descent differs");
    }
}
void tutorialAndRng()
{
    Sexy::LegacyMTRand a(12345), b(12345);
    const auto normal = makeEndlessField(1,[&] { return a.Next(); });
    auto tutor = makeEndlessField(1,[&] { return b.Next(); },true);
    expect(normal.grid.cells == tutor.grid.cells && a.Next() == b.Next(),"Tutorial startup changed generation or MT order");
    expect(tutor.pendingBonus == 0 && tutor.kroneySeconds == 100000 && tutor.hatchPeriodTicks == 5000000,"Tutorial setup overrides differ");
    const auto oldCells = tutor.grid.cells;
    const float oldY = tutor.grid.originY;
    insertGeneratedRows(tutor.grid,tutor.dynamites,tutor.hatchMarks,tutor.width,[&] { return b.Next(); });
    for (int col = 0; col < 15; ++col) { for (int row = 0; row < 6; ++row) {
        expect(tutor.grid.cell(col,row+2) == oldCells[std::size_t(col*100+row)],"Endless scroll did not preserve the initial field");
    } }
    expect(tutor.grid.originY == oldY && tutor.grid.lastRow == 7,"Scroll helper performed the caller's separate Y translation");
    unsigned calls = 0; bool rejected = false;
    try { makeEndlessField(0,[&] { return ++calls; }); } catch (const std::invalid_argument&) { rejected = true; }
    expect(rejected && calls == 0,"Invalid difficulty consumed random state");
}
}
int main()
{
    try { starts(); tutorialAndRng(); std::cout << "Endless starting field, difficulty, Tutorial overrides and shared MT continuation passed\n"; return 0; }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
