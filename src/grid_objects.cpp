#include "grid_objects.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <limits>

namespace {
std::size_t index(EggCellPosition p)
{
    if (p.column < 0 || p.column >= StompedGrid::columns || p.row < 0 || p.row >= StompedGrid::rows) {
        throw std::invalid_argument("Unsupported dynamite cell");
    }
    return std::size_t(p.column*StompedGrid::rows+p.row);
}
}
unsigned selectBottomGridEggColor(const StompedGrid& grid, EggRandomSource& random,bool includeSpecial)
{
    const auto limit = grid.eggTypeLimit();
    if (limit < 1 || limit > 20) { throw std::invalid_argument("Unsupported random grid color limit"); }
    std::array<bool,20> present{};
    const int first = std::max(0,int(double(grid.lastRow)-6.0));
    for (int col = 0; col < StompedGrid::columns; ++col) {
        for (int row = first; double(row) <= grid.lastRow; ++row) {
            const auto type = grid.cell(col,row)&255;
            if (type && type < (includeSpecial ? 20u : 18u)) { present[type] = true; }
        }
    }
    // The 51st candidate is consumed but never accepted, even when present.
    for (unsigned attempt = 0; attempt < 51; ++attempt) {
        const auto candidate = random.range(20);
        if (attempt < 50 && candidate && present[candidate]) { return candidate; }
    }
    return random.range(limit)+1;
}
void GridDynamite::update()
{
    const double nextAge = double(age)+0.25;
    age = float(nextAge);
    if (nextAge <= 5.0) { x += vx; y += vy; }
    else { age = 5; }
    const double nextSpark = double(spark)+double(0.15f);
    spark = nextSpark >= 3.0 ? 0.f : float(nextSpark);
}
FallingDynamite::FallingDynamite(int px, int py, unsigned variant) : x(float(px)), y(float(py)), frame(variant)
{
    gravity = float(double(y)*double(0.015151516f)*double(0.1f)+1.0);
}
bool FallingDynamite::update()
{
    y = float(double(y)+double(vy)*double(0.16666667f));
    vy += gravity;
    return y <= 650;
}
void GridDynamites::load(const std::vector<EggCellPosition>& cells, const NextRandom& next)
{
    for (const auto p : cells) { index(p); }
    lookup_.fill(-1); objects_.clear();
    for (const auto p : cells) { append(p,next); }
}
void GridDynamites::append(EggCellPosition p, const NextRandom& next)
{
    const unsigned frame = next()%3;
    constexpr unsigned angles[] = {315,335,5};
    const double radians = double(3.1415925f)*angles[frame]/180.0;
    lookup_[index(p)] = int(objects_.size());
    objects_.push_back({p,float(p.column*33+(p.row%2 ? 16 : 0)+16),float(p.row*33),
        float(std::sin(radians)),float(-std::cos(radians)),0,0,frame,true});
}
void GridDynamites::replace(EggCellPosition p, const NextRandom& next)
{
    index(p); take(p); append(p,next);
}
void GridDynamites::update() { for (auto& d : objects_) { if (d.alive) { d.update(); } } }
void GridDynamites::insertTwoRows(int lastRow)
{
    if (lastRow < -1 || lastRow > 97) { throw std::invalid_argument("Unsupported scrolling dynamite rows"); }
    for (const auto& d : objects_) { if (d.alive && d.cell.row > 97) { throw std::invalid_argument("Dynamite outside scrolling range"); } }
    for (int row = lastRow; row >= 0; --row) { for (int col = 0; col < 15; ++col) {
        lookup_[std::size_t(col*100+row+2)] = lookup_[std::size_t(col*100+row)];
        lookup_[std::size_t(col*100+row)] = -1;
    } }
    for (auto& d : objects_) { if (d.alive) { d.cell.row += 2; d.y += 66.f; } }
}
const GridDynamite* GridDynamites::at(EggCellPosition p) const
{
    const int i = lookup_[index(p)];
    return i < 0 ? nullptr : &objects_[std::size_t(i)];
}
std::optional<GridDynamite> GridDynamites::take(EggCellPosition p)
{
    auto& i = lookup_[index(p)];
    if (i < 0) { return std::nullopt; }
    auto& d = objects_[std::size_t(i)];
    const auto result = d;
    d.alive = false; i = -1;
    return result;
}
std::size_t GridDynamites::count() const
{
    return std::size_t(std::count_if(lookup_.begin(),lookup_.end(),[](int i) { return i >= 0; }));
}
std::pair<int,int> GridDynamites::world(const GridDynamite& d, const StompedGrid& grid, int width)
{
    return {int(d.x)+250-width/2,int(double(grid.originY)+int(d.y))};
}
PreparedStompedGrid prepareStompedGrid(const StompedGrid& source, EggRandomSource& random)
{
    if (!std::isfinite(source.lastRow) || source.lastRow < -1 || source.lastRow >= StompedGrid::rows) {
        throw std::invalid_argument("Unsupported prepared grid row range");
    }
    PreparedStompedGrid result{source,{}};
    result.dynamites.load(source.attachments,[&] { return random.fallback(); });
    for (int col = 0; col < StompedGrid::columns; ++col) {
        // The source deliberately excludes row == lastRow from replacement.
        for (int row = 0; double(row) < result.grid.lastRow; ++row) {
            auto& cell = result.grid.cells[std::size_t(col*StompedGrid::rows+row)];
            if ((cell&255) == 20) { cell = (cell&~255u)|selectBottomGridEggColor(result.grid,random); }
        }
    }
    int bottom = 0;
    for (int row = 0; double(row) <= result.grid.lastRow; ++row) {
        for (int col = 0; col < StompedGrid::columns; ++col) {
            if (result.grid.cell(col,row)&255) { bottom = row; break; }
        }
    }
    result.grid.lastRow = float(bottom);
    return result;
}

void GridHatchMarks::insertTwoRows()
{
    for (const auto& mark : objects_) { if (mark.cell.row > 97) { throw std::invalid_argument("Hatch marker outside scrolling range"); } }
    for (auto& mark : objects_) { mark.cell.row += 2; }
}
unsigned GridHatchMarks::period(float parameter)
{
    // The x87 arithmetic before 0x40FCF9 is missing from Hex-Rays pseudocode.
    const double value = (1.0-double(parameter))*10000.0+100.0;
    if (!std::isfinite(value) || value < 1 || value > std::numeric_limits<int>::max()) {
        throw std::invalid_argument("Unsupported Stomped hatch probability");
    }
    return unsigned(value);
}
void GridHatchMarks::loaded(const StompedGrid& grid)
{
    std::uint32_t value = 0;
    for (unsigned i = 0; i < 4; ++i) { value |= std::uint32_t(grid.serializedTail[i])<<(8*i); }
    cachedBottom_ = int(value <= 0x7fffffffu ? std::int64_t(value) : std::int64_t(value)-0x100000000ll);
}
bool GridHatchMarks::mark(StompedGrid& grid, EggCellPosition cell, int remaining)
{
    auto& word = grid.cells[index(cell)];
    if (!(word&255) || remaining <= 0) {
        // The rejected fixed constructor is destroyed by its caller.
        word &= ~0x100u; return false;
    }
    word |= 0x100u; objects_.push_back({cell,remaining}); return true;
}
void GridHatchMarks::spawn(StompedGrid& grid, int width, const NextRandom& next)
{
    EggCellPosition cell{0,0};
    if (cachedBottom_ > 0) {
        const int x = int(next()%unsigned(width));
        const int y = int(next()%unsigned(cachedBottom_));
        cell.row = int((std::int64_t(y)+16)/33);
        cell.column = (x-(cell.row%2 ? 16 : 0))/33; // Signed division truncates toward zero.
    }
    // Invalid source geometry must not index beyond the port's fixed grid.
    if (cell.column < 0 || cell.column >= StompedGrid::columns || cell.row < 0 || cell.row >= StompedGrid::rows) { return; }
    auto& word = grid.cells[index(cell)];
    const auto type = word&255;
    if (cachedBottom_ > 0 && type > 0 && type < 18 && !(word&0x100)) {
        const int lifetime = 100*int((next()&7)+2);
        word |= 0x100;
        objects_.push_back({cell,lifetime});
    } else {
        // Even a rejected constructor runs its destructor, clearing this flag.
        // In particular, picking an already marked cell cancels its shaking.
        word &= ~0x100u;
    }
}
void GridHatchMarks::update(StompedGrid& grid, int width, float parameter, const NextRandom& next)
{
    updateWithPeriod(grid,width,grid.serializedTail[23] == 1 ? period(parameter) : 1,next);
}
void GridHatchMarks::updateWithPeriod(StompedGrid& grid, int width, unsigned periodTicks, const NextRandom& next)
{
    if (width < 57 || width > 490 || !std::isfinite(grid.originY) || std::abs(grid.originY) > 10000 ||
        !std::isfinite(grid.lastRow) || grid.lastRow < -1 || grid.lastRow >= StompedGrid::rows || !periodTicks) {
        throw std::invalid_argument("Unsupported hatch grid geometry");
    }
    if (grid.serializedTail[23] == 1 && next()%periodTicks == 0) { spawn(grid,width,next); }
    objects_.erase(std::remove_if(objects_.begin(),objects_.end(),[&](GridHatchMark& mark) {
        auto& word = grid.cells[index(mark.cell)];
        if (--mark.remaining > 0 && (word&255)) { return false; }
        word &= ~0x100u;
        return true;
    }),objects_.end());
    // The next spawn samples the previous grid tick's cached world bottom.
    cachedBottom_ = int(double(int(double(grid.lastRow)*33.0-16.0))+double(grid.originY));
}
unsigned EggShake::next()
{
    state_ = state_*214013u+2531011u;
    return (state_>>16)&0x7fff;
}
std::pair<int,int> EggShake::nextOffset()
{
    const int x = int(next()%9)-4;
    const int y = int(next()%9)-4;
    return {x,y};
}
