#include "generated_grid.h"
#include <cmath>
#include <stdexcept>

namespace {
void validate(const StompedGrid& grid, int row)
{
    if (row < 0 || row >= StompedGrid::rows || !std::isfinite(grid.lastRow) || grid.lastRow < -1 || grid.lastRow >= 100) {
        throw std::invalid_argument("Unsupported generated grid row");
    }
}
}
void placeGeneratedEgg(StompedGrid& grid, GridDynamites& dynamites, EggCellPosition cell,
    unsigned type, unsigned bonus, const GridDynamites::NextRandom& next)
{
    validate(grid,cell.row);
    if (cell.column < 0 || cell.column >= StompedGrid::columns || type < 1 || type > 20 || bonus > 15) {
        throw std::invalid_argument("Unsupported generated egg");
    }
    auto& word = grid.cells[std::size_t(cell.column*100+cell.row)];
    word = (word&0xffffe000u)|type|(bonus<<9);
    if (cell.row > grid.lastRow) { grid.lastRow = float(cell.row); }
    if (type > grid.eggTypeLimit()) { grid.setEggTypeLimit(type); }
    const auto eligible = [&](int column, int row) {
        return column >= 0 && column < 15 && row >= 0 && row < 100 &&
            (grid.cell(column,row)&255) == type && !dynamites.at({column,row});
    };
    const int diagonal = cell.row%2 ? cell.column+1 : cell.column-1;
    if (type < 18 && (eligible(cell.column-1,cell.row) || eligible(cell.column+1,cell.row) ||
        eligible(cell.column,cell.row-1) || eligible(diagonal,cell.row-1) ||
        eligible(cell.column,cell.row+1) || eligible(diagonal,cell.row+1))) {
        dynamites.replace(cell,next);
    }
}
unsigned generateEggRow(StompedGrid& grid, GridDynamites& dynamites, int row, int width,
    const GridDynamites::NextRandom& next)
{
    validate(grid,row);
    if (width < 1 || width > 490 || grid.eggTypeLimit() < 1 || grid.eggTypeLimit() > 20) {
        throw std::invalid_argument("Unsupported generated grid width or palette");
    }
    int right = row%2 ? 16 : 0;
    unsigned count = 0;
    for (int column = 0; column < 15; ++column) {
        right += 33;
        if (right > width) { break; }
        const auto type = next()%grid.eggTypeLimit()+1;
        placeGeneratedEgg(grid,dynamites,{column,row},type,0,next);
        ++count;
    }
    if (row > grid.lastRow) { grid.lastRow = float(row); }
    return count;
}
void insertGeneratedRows(StompedGrid& grid, GridDynamites& dynamites, GridHatchMarks& marks,
    int width, const GridDynamites::NextRandom& next)
{
    validate(grid,0);
    if (grid.lastRow > 97 || width < 1 || width > 490 || grid.eggTypeLimit() < 1 || grid.eggTypeLimit() > 20) {
        throw std::invalid_argument("Unsupported generated grid scroll");
    }
    // Work on copies so an unsupported marker/attachment cannot leave a
    // partially scrolled field. Random generation retains the native order.
    auto shifted = grid;
    auto shiftedDynamites = dynamites;
    auto shiftedMarks = marks;
    shiftedDynamites.insertTwoRows(int(grid.lastRow));
    shiftedMarks.insertTwoRows();
    for (int row = int(grid.lastRow); row >= 0; --row) { for (int col = 0; col < 15; ++col) {
        shifted.cells[std::size_t(col*100+row+2)] = grid.cell(col,row);
    } }
    generateEggRow(shifted,shiftedDynamites,0,width,next);
    generateEggRow(shifted,shiftedDynamites,1,width,next);
    // Native addition occurs AFTER generating row 1 (which can raise lastRow).
    shifted.lastRow += 2.f;
    grid = std::move(shifted); dynamites = std::move(shiftedDynamites); marks = std::move(shiftedMarks);
}
