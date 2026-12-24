#include "egg_resolution.h"

#include <array>
#include <cmath>
#include <stdexcept>

namespace {
bool valid(EggCellPosition p)
{
    return p.column >= 0 && p.column < StompedGrid::columns && p.row >= 0 && p.row < StompedGrid::rows;
}
std::size_t index(EggCellPosition p) { return std::size_t(p.column * StompedGrid::rows + p.row); }
int lastRow(const StompedGrid& grid)
{
    if (!std::isfinite(grid.lastRow) || grid.lastRow < -1 || grid.lastRow >= StompedGrid::rows) {
        throw std::invalid_argument("Unsupported egg grid row range");
    }
    // The EXE loops with integer row <= float lastRow, including no rows for negative values.
    return grid.lastRow < 0 ? -1 : int(grid.lastRow);
}
unsigned typeAt(const StompedGrid& grid, EggCellPosition p)
{
    return valid(p) ? grid.cells[index(p)] & 255 : 0;
}
std::array<EggCellPosition,6> neighbors(EggCellPosition p)
{
    const int shift = p.row % 2 ? 1 : -1;
    return {{{p.column-1,p.row}, {p.column+1,p.row},
        {p.column,p.row-1}, {p.column+shift,p.row-1},
        {p.column,p.row+1}, {p.column+shift,p.row+1}}};
}
void remove(StompedGrid& grid, EggCellPosition p, std::vector<RemovedEgg>& result)
{
    auto& word = grid.cells[index(p)];
    result.push_back({p,word});
    word &= 0xfffffe00u; // 0x416800 clears type and bit 8, retains bonus and higher bits.
}
void trimLastRow(StompedGrid& grid)
{
    int bottom = 0; // 0x415980 also leaves zero for an entirely empty grid.
    for (int row = 0, end = lastRow(grid); row <= end; ++row) {
        for (int col = 0; col < StompedGrid::columns; ++col) {
            if (typeAt(grid,{col,row})) { bottom = row; break; }
        }
    }
    grid.lastRow = float(bottom);
}

class CeilingSearch {
public:
    explicit CeilingSearch(const StompedGrid& grid) : grid_(grid) {}
    bool connected(EggCellPosition p)
    {
        // 0x430CB0 increments before empty/visited checks. The 400th call returns true.
        if (++calls_ > 399) { return true; }
        if (!typeAt(grid_,p)) { return false; }
        if (p.row == 0) { return true; }
        if (visited_[index(p)]) { return false; }
        visited_[index(p)] = true;
        // Preserve recursion order: vertical up/down, parity diagonals, left/right.
        if (connected({p.column,p.row-1}) || connected({p.column,p.row+1})) { return true; }
        const int diagonal = p.column + (p.row % 2 ? 1 : -1);
        if (diagonal >= 0 && diagonal < StompedGrid::columns &&
            (connected({diagonal,p.row-1}) || connected({diagonal,p.row+1}))) { return true; }
        if (p.column > 0 && connected({p.column-1,p.row})) { return true; }
        return p.column < StompedGrid::columns-1 && connected({p.column+1,p.row});
    }
private:
    const StompedGrid& grid_;
    std::array<bool,StompedGrid::columns * StompedGrid::rows> visited_{};
    unsigned calls_ = 0;
};
} // namespace

EggResolution resolveBombBlast(StompedGrid& grid, EggCellPosition landing)
{
    lastRow(grid); // Validate before the detachment scan.
    EggResolution result;
    if (!valid(landing)) { return result; }
    // 0x418100: six near cells, then twelve outer cells, excluding the empty impact cell.
    const int left = landing.row%2 ? 0 : -1;
    const std::array<EggCellPosition,18> offsets{{
        {left,-1},{left+1,-1},{-1,0},{1,0},{left,1},{left+1,1},
        {-1,-2},{0,-2},{1,-2},{left-1,-1},{left+2,-1},
        {-2,0},{2,0},{left-1,1},{left+2,1},
        {-1,2},{0,2},{1,2}
    }};
    for (const auto offset : offsets) {
        const EggCellPosition p{landing.column+offset.column,landing.row+offset.row};
        // 0x417020 tests row<80 and col<20. The port limits columns to its real allocation (15).
        if (!valid(p) || p.row >= 80) { continue; }
        const auto type = typeAt(grid,p);
        if (!type) { continue; }
        ++result.bombHits;
        result.bombTargets.push_back(p);
        if (type < 50) { remove(grid,p,result.matched); }
    }
    result.detached = detachUnanchoredEggs(grid);
    // 0x418100 does not trim lastRow after detachment.
    return result;
}

std::vector<RemovedEgg> detachUnanchoredEggs(StompedGrid& grid)
{
    std::vector<RemovedEgg> result;
    const int end = lastRow(grid);
    // 0x416B80 scans top to bottom, left to right, against the already modified grid.
    for (int row = 1; row <= end; ++row) {
        for (int col = 0; col < StompedGrid::columns; ++col) {
            const EggCellPosition p{col,row};
            if (!typeAt(grid,p) || typeAt(grid,{col,row-1}) ||
                typeAt(grid,{col+(row%2 ? 1 : -1),row-1})) { continue; }
            CeilingSearch search(grid);
            if (!search.connected(p)) { remove(grid,p,result); }
        }
    }
    return result;
}

EggResolution resolveEggMatch(StompedGrid& grid, EggCellPosition landing, unsigned type)
{
    EggResolution result;
    const int end = lastRow(grid);
    if (!valid(landing)) { return result; } // Port guard before indexing.
    if (typeAt(grid,landing) != type || type >= 18 || type == 0) {
        trimLastRow(grid);
        return result;
    }
    std::array<unsigned char,StompedGrid::columns * StompedGrid::rows> scratch{};
    for (std::size_t i = 0; i < scratch.size(); ++i) { scratch[i] = static_cast<unsigned char>(grid.cells[i]); }
    scratch[index(landing)] = 100;
    std::vector<EggCellPosition> group{landing};
    bool changed;
    do {
        changed = false;
        for (int row = 0; row <= end; ++row) {
            for (int col = 0; col < StompedGrid::columns; ++col) {
                const EggCellPosition p{col,row};
                if (scratch[index(p)] != type) { continue; }
                for (const auto neighbor : neighbors(p)) {
                    if (valid(neighbor) && scratch[index(neighbor)] == 100) {
                        scratch[index(p)] = 100;
                        group.push_back(p);
                        changed = true;
                        break;
                    }
                }
            }
        }
    } while (changed);
    if (group.size() < 3) { return result; }
    for (const auto p : group) { remove(grid,p,result.matched); }
    result.detached = detachUnanchoredEggs(grid);
    trimLastRow(grid);
    return result;
}

FallingEgg::FallingEgg(const RemovedEgg& egg, const StompedGrid& grid, int boardWidth) : cell_(egg.cell)
{
    if (!valid(egg.position) || boardWidth < 57 || boardWidth > 490 ||
        !std::isfinite(grid.originY) || std::abs(grid.originY) > 10000) {
        throw std::invalid_argument("Unsupported falling egg geometry");
    }
    const auto p = egg.position;
    x_ = float(250-boardWidth/2 + p.column*33 + (p.row%2 ? 16 : 0) + 16);
    y_ = float(int(double(grid.originY) + p.row*33) + 16);
    // Float constants at 0x4F7414 and 0x4F7410, x87 intermediates before float store.
    acceleration_ = float(double(y_) * double(0.015151516f) * double(0.1f) + 1.0);
}
bool FallingEgg::update()
{
    y_ = float(double(velocity_) * double(0.16666667f) + y_);
    velocity_ += acceleration_;
    return y_ <= 650.f;
}
