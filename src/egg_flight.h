#pragma once

struct StompedSnapshotCodec;

#include "stomped_levels.h"
#include <optional>
#include <functional>
#include <vector>

struct AimPoint { float x, y; };
struct EggAimTrace {
    std::vector<AimPoint> points; // Paired line endpoints around each reflection.
    std::optional<EggCellPosition> landing;
    float endY = 432;
};

// Egg/bomb flight and impact mapping, before match/bonus callbacks.
// Coordinates are local to the 490x480 game field. One update is 10 ms.
class EggFlight {
    friend struct StompedSnapshotCodec;
    friend class EndlessShots;
public:
    enum class State { Flying, Attached, Detonated, Stopped, Intercepted };
    using DynamicCollision = std::function<int(int x, int y, bool preview)>;
    static int aimAngle(int centerX, int pointerX, int pointerY);
    static EggFlight launch(int centerX, int angle, unsigned type, unsigned bonus = 0);
    void placeLoaded(float x, float y); // Character handoff retains its catch position until the next sling update.
    void update(StompedGrid& grid, int boardWidth, const DynamicCollision& dynamic = {});
    State state() const { return state_; }
    float x() const { return x_; }
    float y() const { return y_; }
    float velocityX() const { return vx_; }
    float velocityY() const { return vy_; }
    unsigned type() const { return type_; }
    unsigned bonus() const { return bonus_; }
    EggCellPosition landing() const { return landing_; }
    std::optional<EggCellPosition> predictLanding(const StompedGrid& grid, int boardWidth, const DynamicCollision& dynamic = {}) const;
    EggAimTrace traceAim(const StompedGrid& grid, int boardWidth, int centerX, int cutoffY, const DynamicCollision& dynamic = {}) const;
private:
    void advance(StompedGrid& grid, int boardWidth, bool preview, const DynamicCollision& dynamic);
    void attach(StompedGrid& grid, int boardWidth, bool preview, const DynamicCollision& dynamic);
    float x_ = 0, y_ = 0, vx_ = 0, vy_ = 0;
    unsigned type_ = 0, bonus_ = 0, ticks_ = 0;
    State state_ = State::Flying;
    EggCellPosition landing_{-1,-1};
};
