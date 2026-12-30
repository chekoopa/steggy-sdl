#pragma once
#include "generated_grid.h"
#include "endless_descent.h"

// Field setup portion of Endless::Init 0x40D420. The caller supplies the
// existing app MT at the point where row generation begins; this does not
// simulate random draws made by the rest of the application constructor.
struct EndlessField {
    static constexpr int center = 250;
    int width = 306; // Native game+104; Widen/Narrow leave center fixed.
    StompedGrid grid; // Shared grid storage; this is not a Stomped round.
    GridDynamites dynamites;
    GridHatchMarks hatchMarks;
    EndlessDescent descent;
    unsigned hatchPeriodTicks = 0;
    unsigned pendingBonus = 0;
    float kroneySeconds = 60;
};
EndlessField makeEndlessField(int difficulty, const GridDynamites::NextRandom& next, bool tutorial = false);
