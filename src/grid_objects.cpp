#include "grid_objects.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace {
std::size_t index(EggCellPosition p)
{
    if (p.column < 0 || p.column >= StompedGrid::columns || p.row < 0 || p.row >= StompedGrid::rows) {
        throw std::invalid_argument("Unsupported dynamite cell");
    }
    return std::size_t(p.column*StompedGrid::rows+p.row);
}
unsigned gridColor(const StompedGrid& grid, EggRandomSource& random)
{
    const auto limit = grid.eggTypeLimit();
    if (limit < 1 || limit > 20) { throw std::invalid_argument("Unsupported random grid color limit"); }
    std::array<bool,20> present{};
    const int first = std::max(0,int(double(grid.lastRow)-6.0));
    for (int col = 0; col < StompedGrid::columns; ++col) {
        for (int row = first; double(row) <= grid.lastRow; ++row) {
            const auto type = grid.cell(col,row)&255;
            if (type && type < 18) { present[type] = true; }
        }
    }
    // The 51st candidate is consumed but never accepted, even when present.
    for (unsigned attempt = 0; attempt < 51; ++attempt) {
        const auto candidate = random.range(20);
        if (attempt < 50 && candidate && present[candidate]) { return candidate; }
    }
    return random.range(limit)+1;
}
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
    for (const auto p : cells) {
        const unsigned frame = next()%3;
        constexpr unsigned angles[] = {315,335,5};
        const double radians = double(3.1415925f)*angles[frame]/180.0;
        lookup_[index(p)] = int(objects_.size());
        objects_.push_back({p,float(p.column*33+(p.row%2 ? 16 : 0)+16),float(p.row*33),
            float(std::sin(radians)),float(-std::cos(radians)),0,0,frame,true});
    }
}
void GridDynamites::update() { for (auto& d : objects_) { if (d.alive) { d.update(); } } }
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
            if ((cell&255) == 20) { cell = (cell&~255u)|gridColor(result.grid,random); }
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
