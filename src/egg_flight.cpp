#include "egg_flight.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace {
// 0x42BB50 builds float sin/-cos tables using this float value of pi.
constexpr float pi = 3.1415925f;
bool valid(EggCellPosition p)
{
    return p.column >= 0 && p.column < StompedGrid::columns && p.row >= 0 && p.row < StompedGrid::rows;
}
EggCellPosition tile(int x, int y)
{
    const int row = (y + 16) / 33; // 0x415890: signed division, truncates toward zero.
    return {(x - (row % 2 ? 16 : 0)) / 33, row};
}
EggCellPosition tileAt(float x, float y, const StompedGrid& grid, int width)
{
    return tile(int(x) + width / 2 - 250, int(int(y) - double(grid.originY)));
}
int collision(int x, int y, const StompedGrid& grid, int width, bool preview, const EggFlight::DynamicCollision& dynamic)
{
    const int localX = x + width / 2 - 250;
    const int localY = int(y - double(grid.originY));
    // 0x4169C0: walls precede ceiling; cell hit boxes are half-open 33x33 rectangles.
    if (localX <= 8) { return 1; }
    if (localX >= width - 23) { return 2; }
    if (localY <= 0) { return 4; }
    if (dynamic) { const int kind = dynamic(x,y,preview); if (kind) { return kind; } }
    const auto p = tile(localX, localY);
    if (!valid(p) || !(grid.cell(p.column,p.row) & 255)) { return 0; }
    const int left = p.column * 33 + (p.row % 2 ? 16 : 0), top = p.row * 33;
    return localX >= left && localX < left + 33 && localY >= top && localY < top + 33 ? 16 : 0;
}
int probe(float x, float y, const StompedGrid& grid, int width, bool rewind, bool preview, const EggFlight::DynamicCollision& dynamic)
{
    const int side = rewind ? 16 : 9, upperX = rewind ? 10 : 7, lowerX = rewind ? 9 : 5;
    const float top = rewind ? -18.f : -9.f, lower = rewind ? 9.f : 5.f;
    // First sample's Y is lost in Hex-Rays; x87 instructions confirm -15/-24.
    int flags = collision(int(x),int(y - (rewind ? 24.f : 15.f)),grid,width,preview,dynamic);
    flags |= collision(int(x)-upperX,int(y+top),grid,width,preview,dynamic);
    flags |= collision(int(x)+upperX,int(y+top),grid,width,preview,dynamic);
    flags |= collision(int(x)-side,int(y-1.f),grid,width,preview,dynamic);
    flags |= collision(int(x)+side,int(y-1.f),grid,width,preview,dynamic);
    flags |= collision(int(x)-lowerX,int(y+lower),grid,width,preview,dynamic);
    flags |= collision(int(x)+lowerX,int(y+lower),grid,width,preview,dynamic);
    return flags | collision(int(x),int(y+(rewind ? 12.f : 7.f)),grid,width,preview,dynamic);
}
void reflect(float& vx, int flags)
{
    if (flags & 1) { vx = std::abs(vx); }
    if (flags & 2) { vx = -std::abs(vx); }
}
} // namespace

int EggFlight::aimAngle(int centerX, int pointerX, int pointerY)
{
    // 0x401E40 / 0x42BBC0: target stays at least 10 pixels above the sling.
    const double dx = double(pointerX) - centerX, dy = double(std::min(pointerY,422)) - 432;
    const double degrees = std::abs(std::atan(dx / dy) / double(pi) * 180.0);
    return int(dx >= 0 ? degrees : 360.0 - degrees) % 360;
}

EggFlight EggFlight::launch(int centerX, int angle, unsigned type, unsigned bonus)
{
    if (centerX < -10000 || centerX > 10000 || angle < 0 || angle >= 360 || type > 19 || bonus > 15) {
        throw std::invalid_argument("Unsupported egg or bomb flight");
    }
    EggFlight result;
    const double radians = double(pi) * angle / 180.0;
    result.vx_ = float(std::sin(radians));
    result.vy_ = float(-std::cos(radians));
    // Loaded egg 0x401D30; launch copies its position in 0x4012A0.
    result.x_ = float(centerX - double(result.vx_) * 25.0);
    result.y_ = float(432 - float(double(result.vy_) * 25.0));
    result.type_ = type;
    result.bonus_ = bonus;
    return result;
}

void EggFlight::placeLoaded(float x, float y)
{
    if (ticks_ || state_ != State::Flying || !std::isfinite(x) || !std::isfinite(y) || std::abs(x) > 10000 || std::abs(y) > 10000) {
        throw std::invalid_argument("Unsupported loaded egg position");
    }
    x_ = x; y_ = y;
}
void EggFlight::update(StompedGrid& grid, int boardWidth, const DynamicCollision& dynamic)
{
    advance(grid,boardWidth,false,dynamic);
}
std::optional<EggCellPosition> EggFlight::predictLanding(const StompedGrid& grid, int boardWidth, const DynamicCollision& dynamic) const
{
    auto simulated = *this;
    auto simulatedGrid = grid;
    while (simulated.state() == State::Flying) { simulated.advance(simulatedGrid,boardWidth,true,dynamic); }
    if (simulated.state() == State::Attached || simulated.state() == State::Detonated) { return simulated.landing(); }
    return std::nullopt;
}
EggAimTrace EggFlight::traceAim(const StompedGrid& grid, int boardWidth, int centerX, int cutoffY, const DynamicCollision& dynamic) const
{
    // 0x402D90: one-pixel preview steps, two points at each change of vx,
    // then a point 25 pixels behind the terminal position. No live grid/RNG.
    auto simulated = *this;
    auto copy = grid;
    EggAimTrace trace;
    simulated.advance(copy,boardWidth,true,dynamic);
    trace.points.push_back({float(centerX),432});
    float previousVx = simulated.vx_;
    while (simulated.state_ == State::Flying) {
        simulated.advance(copy,boardWidth,true,dynamic);
        if (simulated.state_ != State::Flying || float(cutoffY) > simulated.y_) { break; }
        if (previousVx != simulated.vx_) {
            previousVx = simulated.vx_;
            trace.points.push_back({float(double(simulated.vx_)*25.0+simulated.x_),float(double(simulated.y_)-double(simulated.vy_)*25.0)});
            trace.points.push_back({simulated.x_+simulated.vx_,simulated.y_-simulated.vy_});
        }
    }
    trace.endY = simulated.y_;
    trace.points.push_back({float(double(simulated.x_)-double(simulated.vx_)*25.0),float(double(simulated.y_)-double(simulated.vy_)*25.0)});
    if (simulated.state_ == State::Attached || simulated.state_ == State::Detonated) { trace.landing = simulated.landing_; }
    return trace;
}
void EggFlight::advance(StompedGrid& grid, int boardWidth, bool preview, const DynamicCollision& dynamic)
{
    if (state_ != State::Flying) { return; }
    // Fail closed on unsupported geometry or runaway shots; these are port guards.
    if (boardWidth < 57 || boardWidth > 490 || !std::isfinite(grid.originY) ||
        std::abs(grid.originY) > 10000 || ++ticks_ > (preview ? 40960u : 4096u)) { state_ = State::Stopped; return; }
    int flags = 0;
    for (int step = 0; step < (preview ? 1 : 10); ++step) {
        x_ += vx_;
        y_ += vy_;
        flags |= probe(x_,y_,grid,boardWidth,false,preview,dynamic);
        reflect(vx_,flags);
        if (flags & 0x14) { attach(grid,boardWidth,preview,dynamic); return; }
    }
    if (!preview && (flags&8) && type_ != 0) { state_ = State::Intercepted; return; }
    if (y_ > 570 || y_ < -10000) { state_ = State::Stopped; }
}

void EggFlight::attach(StompedGrid& grid, int boardWidth, bool preview, const DynamicCollision& dynamic)
{
    auto p = tileAt(x_,y_,grid,boardWidth);
    unsigned rewound = 0;
    // 0x414D60: occupied target -> groups of 15 backwards substeps, then re-map.
    while (valid(p) && (grid.cell(p.column,p.row) & 255)) {
        int flags = 0;
        for (int i = 0; i < 15; ++i) {
            x_ -= vx_;
            y_ -= vy_;
            flags |= probe(x_,y_,grid,boardWidth,true,preview,dynamic);
            reflect(vx_,flags);
            if (y_ > 570 || ++rewound >= 4096) { state_ = State::Stopped; return; }
        }
        p = tileAt(x_,y_,grid,boardWidth);
    }
    if (!valid(p)) { state_ = State::Stopped; return; }
    landing_ = p;
    // 0x414D60: type zero invokes the blast instead of inserting a cell.
    if (type_ == 0) { state_ = State::Detonated; return; }
    auto& word = grid.cells[std::size_t(p.column * StompedGrid::rows + p.row)];
    word = (word & 0xffffe000u) | type_ | (bonus_ << 9); // 0x416590: type and four-bit bonus.
    grid.lastRow = std::max(grid.lastRow,float(p.row));
    if (type_ > grid.eggTypeLimit()) { grid.setEggTypeLimit(type_); }
    state_ = State::Attached;
}
