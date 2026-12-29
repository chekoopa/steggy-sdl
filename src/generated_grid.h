#pragma once
#include "grid_objects.h"

// 0x416590: shared runtime cell placement, including the dynamite eligibility
// check. Unlike parsing an EGG, this can consume the app's MT immediately.
void placeGeneratedEgg(StompedGrid& grid, GridDynamites& dynamites, EggCellPosition cell,
    unsigned type, unsigned bonus, const GridDynamites::NextRandom& next);

// 0x416B00: fill one row in column order. Colors and attachment variants use
// the SAME next() callback, interleaved as the native SetCell calls occur.
unsigned generateEggRow(StompedGrid& grid, GridDynamites& dynamites, int row, int width,
    const GridDynamites::NextRandom& next);

// 0x418020 only: insert/fill two rows and move existing effects. Does not
// subtract 66 from originY: that is a separate command in Endless::Update.
void insertGeneratedRows(StompedGrid& grid, GridDynamites& dynamites, GridHatchMarks& marks,
    int width, const GridDynamites::NextRandom& next);
