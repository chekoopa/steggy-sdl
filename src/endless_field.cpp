#include "endless_field.h"
#include <stdexcept>

EndlessField makeEndlessField(int difficulty, const GridDynamites::NextRandom& next, bool tutorial)
{
    if (difficulty < 1 || difficulty > 3) { throw std::invalid_argument("Unsupported Endless difficulty"); }
    EndlessField field;
    constexpr unsigned palettes[] = {3,4,6}, hatchPeriods[] = {2000,1000,400};
    field.grid.setEggTypeLimit(palettes[difficulty-1]);
    field.grid.serializedTail[23] = 1; // grid+18092: enable random baby marks.
    field.grid.serializedTail[28] = 0; // grid+18128: no ceiling placement.
    for (int row = 0; row <= 5; ++row) { generateEggRow(field.grid,field.dynamites,row,field.width,next); }
    field.grid.originY = float(-((double(field.grid.lastRow)+1.0)*33.0+16.0));
    field.hatchPeriodTicks = tutorial ? 5000000 : hatchPeriods[difficulty-1];
    field.pendingBonus = tutorial || difficulty == 3 ? 0 : 1;
    field.kroneySeconds = tutorial ? 100000.f : 60.f;
    return field;
}
