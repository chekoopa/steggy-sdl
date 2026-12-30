#include "time_trial_field.h"
#include <stdexcept>

TimeTrialField makeTimeTrialField(int difficulty,const GridDynamites::NextRandom& next,bool tutorial)
{
    if(difficulty<1 || difficulty>3 || !next) { throw std::invalid_argument("Unsupported Time Trial difficulty or random source"); }
    constexpr unsigned colors[]={5,7,9}; constexpr int rows[]={60,30,15};
    TimeTrialField field;field.difficulty=difficulty;field.rows=rows[difficulty-1];field.initialTargetY=-field.rows*33;
    field.grid.setEggTypeLimit(colors[difficulty-1]);
    field.grid.serializedTail[23]=0; // grid+18092: random baby spawning disabled.
    field.grid.serializedTail[28]=1; // grid+18128: visible ceiling.
    field.hatchPeriodTicks=tutorial ? 5000000 : 200;
    for(int row=0;row<field.rows;++row) { generateEggRow(field.grid,field.dynamites,row,field.width,next); }
    field.grid.originY=float(-((double(field.grid.lastRow)+1.0)*33.0+16.0));
    return field;
}
