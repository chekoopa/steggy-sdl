#include "stomped_progress.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace {
void validate(const StompedGrid& grid, int width)
{
    if (width < 57 || width > 490 || !std::isfinite(grid.lastRow) || grid.lastRow < -1 ||
        grid.lastRow >= StompedGrid::rows || !std::isfinite(grid.originY) || std::abs(grid.originY) > 10000 ||
        grid.serializedTail[29] != 0) {
        throw std::invalid_argument("Unsupported Stomped completion geometry or grid mode");
    }
}
}
StompedProgress::StompedProgress(const StompedLevels& levels, int difficulty)
    : first_(levels.startingRound(difficulty)), index_(first_), count_(levels.rounds.size()) {}

unsigned StompedProgress::countOrdinaryEggs(StompedGrid& grid, int boardWidth)
{
    validate(grid,boardWidth);
    // 0x4174C0: count bottom eleven rows; if zero, trim lastRow and retry once.
    for (unsigned pass = 0; pass < 2; ++pass) {
        unsigned count = 0;
        const int first = std::max(0,int(double(grid.lastRow)-10.0));
        for (int row = first; double(row) <= grid.lastRow; ++row) {
            for (int col = 0; col < boardWidth/33+1; ++col) {
                const auto type = grid.cell(col,row) & 255;
                if (type > 0 && type < 18) { ++count; }
            }
        }
        if (count || pass == 1) { return count; }
        int bottom = 0; // 0x415980: any nonzero type, all fifteen columns; empty -> zero.
        for (int row = 0; double(row) <= grid.lastRow; ++row) {
            for (int col = 0; col < StompedGrid::columns; ++col) {
                if (grid.cell(col,row) & 255) { bottom = row; break; }
            }
        }
        grid.lastRow = float(bottom);
    }
    return 0;
}
bool StompedProgress::beginClear(StompedGrid& grid, int boardWidth)
{
    if (clearing_) { return false; }
    validate(grid,boardWidth);
    // Grid +12 is computed before the counting pass and cached during the winning branch.
    const int bottom = int(int(double(grid.lastRow)*33.0-16.0)+double(grid.originY));
    const auto count = countOrdinaryEggs(grid,boardWidth);
    if (!fired_ || count != 0) { return false; }
    cachedBottom_ = bottom;
    clearing_ = true;
    fade_ = settlementTicks_ = 0;
    return true;
}
bool StompedProgress::updateClear(StompedGrid& grid)
{
    if (!clearing_) { return false; }
    if (settlementTicks_ == 400) { return true; }
    fade_ = std::min(255u,fade_+5);
    if (cachedBottom_ > -30) { grid.originY -= 2.f; }
    if (fade_ == 255 && grid.originY < -20.f) { ++settlementTicks_; }
    return settlementTicks_ == 400;
}
void StompedProgress::advance()
{
    if (!clearing_ || settlementTicks_ != 400) { throw std::logic_error("Stomped round is not ready to advance"); }
    const auto next = nextIndex();
    if (next == first_) { ++cycles_; }
    index_ = next;
    ++roundNumber_;
    clearing_ = fired_ = false;
    fade_ = settlementTicks_ = 0;
}
int StompedProgress::interval(int base) const
{
    const auto cycles = std::min(cycles_,std::uint64_t(std::numeric_limits<int>::max()));
    return int(std::max(std::int64_t(3),std::int64_t(base)-2*std::int64_t(cycles)));
}
