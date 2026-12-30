#pragma once
#include "generated_grid.h"

// Time Trial Init 0x412840: finite grid, fixed width, no random baby spawning.
struct TimeTrialField {
    static constexpr int center=250;
    int difficulty=2,width=416,rows=30,initialTargetY=-990;
    StompedGrid grid;
    GridDynamites dynamites;
    GridHatchMarks hatchMarks;
    unsigned hatchPeriodTicks=200; // Grid ctor 0x415770; spawn flag is zero.
};
TimeTrialField makeTimeTrialField(int difficulty,const GridDynamites::NextRandom& next,bool tutorial=false);
