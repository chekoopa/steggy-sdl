#pragma once

struct StompedSnapshotCodec;

#include "egg_queue.h"
#include "scene_effect_order.h"
#include <functional>
#include <optional>

// Bottom-seven-row selector: native prepared-grid path and Time Trial 0x4121B0.
// Time Trial also accepts special types18/19; prepared Stomped retains <18.
unsigned selectBottomGridEggColor(const StompedGrid&,EggRandomSource&,bool includeSpecial=false);

struct GridDynamite {
    EggCellPosition cell;
    float x, y, vx, vy, age = 0, spark = 0;
    unsigned frame;
    bool alive = true;
    void update();
};
struct FallingDynamite : SceneEffectOrder {
    FallingDynamite(int x, int y, unsigned frame);
    bool update();
    float x, y, vy = 0, gravity;
    unsigned frame;
};
class GridDynamites {
    friend struct StompedSnapshotCodec;
public:
    using NextRandom = std::function<std::uint32_t()>;
    GridDynamites() { lookup_.fill(-1); }
    void load(const std::vector<EggCellPosition>& cells, const NextRandom& next);
    // 0x416590: a newly placed matching cell replaces its own attachment.
    void replace(EggCellPosition cell, const NextRandom& next);
    void insertTwoRows(int lastRow); // 0x418020: lookup shift and +66 local Y.
    void update();
    const GridDynamite* at(EggCellPosition cell) const;
    std::optional<GridDynamite> take(EggCellPosition cell);
    std::size_t count() const;
    static std::pair<int,int> world(const GridDynamite& dynamite, const StompedGrid& grid, int width);
private:
    void append(EggCellPosition cell, const NextRandom& next);
    std::array<int,StompedGrid::columns*StompedGrid::rows> lookup_;
    std::vector<GridDynamite> objects_;
};
struct PreparedStompedGrid {
    StompedGrid grid;
    GridDynamites dynamites;
};
// 0x4171C0: construct attachments before resolving type 20, then trim lastRow.
PreparedStompedGrid prepareStompedGrid(const StompedGrid& source, EggRandomSource& random);

struct GridHatchMark { EggCellPosition cell; int remaining; };

// 0x4174C0/0x4349D0/0x434B40: temporary baby flags, using the app MT stream.
class GridHatchMarks {
    friend struct StompedSnapshotCodec;
public:
    using NextRandom = GridDynamites::NextRandom;
    static unsigned period(float parameter);
    void loaded(const StompedGrid& grid); // Body reload retains existing marker objects.
    void update(StompedGrid& grid, int width, float parameter, const NextRandom& next);
    void updateWithPeriod(StompedGrid& grid, int width, unsigned periodTicks, const NextRandom& next);
    bool mark(StompedGrid& grid, EggCellPosition cell, int remaining); // Fixed constructor 0x434AC0, no RNG.
    const std::vector<GridHatchMark>& objects() const { return objects_; }
    void insertTwoRows(); // 0x418020 shifts each existing marker's row by two.
private:
    void spawn(StompedGrid& grid, int width, const NextRandom& next);
    int cachedBottom_ = 0;
    std::vector<GridHatchMark> objects_;
};

// 0x4D9992: a separate CRT draw stream; never advances either gameplay RNG.
class EggShake {
    friend struct StompedSnapshotCodec;
public:
    explicit EggShake(std::uint32_t seed) : state_(seed) {}
    std::pair<int,int> nextOffset();
private:
    unsigned next();
    std::uint32_t state_;
};
