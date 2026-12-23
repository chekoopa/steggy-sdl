#pragma once

#include "stomped_levels.h"

// The ordinary egg's flight and grid insertion, before match/bonus callbacks.
// Coordinates are local to the 490x480 game field. One update is 10 ms.
class EggFlight {
public:
    enum class State { Flying, Attached, Stopped };
    static int aimAngle(int centerX, int pointerX, int pointerY);
    static EggFlight launch(int centerX, int angle, unsigned type);
    void update(StompedGrid& grid, int boardWidth);
    State state() const { return state_; }
    float x() const { return x_; }
    float y() const { return y_; }
    float velocityX() const { return vx_; }
    float velocityY() const { return vy_; }
    unsigned type() const { return type_; }
    EggCellPosition landing() const { return landing_; }
private:
    void attach(StompedGrid& grid, int boardWidth);
    float x_ = 0, y_ = 0, vx_ = 0, vy_ = 0;
    unsigned type_ = 0, ticks_ = 0;
    State state_ = State::Flying;
    EggCellPosition landing_{-1,-1};
};
