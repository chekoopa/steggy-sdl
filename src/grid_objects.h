#pragma once

#include "egg_queue.h"
#include <functional>
#include <optional>

struct GridDynamite {
    EggCellPosition cell;
    float x, y, vx, vy, age = 0, spark = 0;
    unsigned frame;
    bool alive = true;
    void update();
};
struct FallingDynamite {
    FallingDynamite(int x, int y, unsigned frame);
    bool update();
    float x, y, vy = 0, gravity;
    unsigned frame;
};
class GridDynamites {
public:
    using NextRandom = std::function<std::uint32_t()>;
    GridDynamites() { lookup_.fill(-1); }
    void load(const std::vector<EggCellPosition>& cells, const NextRandom& next);
    void update();
    const GridDynamite* at(EggCellPosition cell) const;
    std::optional<GridDynamite> take(EggCellPosition cell);
    std::size_t count() const;
    static std::pair<int,int> world(const GridDynamite& dynamite, const StompedGrid& grid, int width);
private:
    std::array<int,StompedGrid::columns*StompedGrid::rows> lookup_;
    std::vector<GridDynamite> objects_;
};
struct PreparedStompedGrid {
    StompedGrid grid;
    GridDynamites dynamites;
};
// 0x4171C0: construct attachments before resolving type 20, then trim lastRow.
PreparedStompedGrid prepareStompedGrid(const StompedGrid& source, EggRandomSource& random);
