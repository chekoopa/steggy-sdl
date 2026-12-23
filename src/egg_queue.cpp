#include "egg_queue.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

EggRandom::EggRandom(std::uint32_t selectionSeed, std::uint32_t fallbackSeed) : fallback_(fallbackSeed)
{
    state_[0] = selectionSeed & 0x3fffffffu;
    state_[1] = 1;
    for (std::size_t i = 2; i < state_.size(); ++i) { state_[i] = (state_[i-2]+state_[i-1]) & 0x3fffffffu; }
}
unsigned EggRandom::range(unsigned bound)
{
    if (bound < 1 || bound > 20) { throw std::invalid_argument("Unsupported egg random range"); }
    unsigned mask = 2;
    while (mask < bound) { mask *= 2; }
    const auto value = (state_[first_]+state_[second_]) & 0x3fffffffu;
    state_[first_] = value;
    first_ = (first_+1) % state_.size();
    second_ = (second_+1) % state_.size();
    return ((value >> 6) & (mask-1)) % bound;
}

EggQueue::EggQueue(const StompedRound& round) { reset(round); }
void EggQueue::reset(const StompedRound& round)
{
    types_ = round.eggSequence;
    bonuses_ = round.extraSequence;
    position_ = 0;
    lastScripted_ = 255;
    while (lastScripted_ > 0 && types_[lastScripted_] == 20) { --lastScripted_; }
    // 0x40FEFB loads bonuses[i] ONCE, not bonuses[j] inside the apparent backward loop.
    // Preserve the EXE's behavior: a bonus there retains all 256 scripted entries.
    if (bonuses_[lastScripted_]) { lastScripted_ = 255; }
}

unsigned EggQueue::randomColor(const StompedGrid& grid, EggRandomSource& random)
{
    if (!std::isfinite(grid.lastRow) || grid.lastRow < -1 || grid.lastRow >= StompedGrid::rows) {
        throw std::invalid_argument("Unsupported egg queue row range");
    }
    const unsigned limit = grid.eggTypeLimit();
    if (limit < 1 || limit > 20) { throw std::invalid_argument("Unsupported egg type limit"); }
    std::array<bool,20> present{};
    const int first = std::max(0,int(double(grid.lastRow)-10.0));
    for (int col = 0; col < StompedGrid::columns; ++col) {
        for (int row = first; double(row) <= grid.lastRow; ++row) {
            const auto type = grid.cell(col,row) & 255;
            if (type > 0 && type < 18) { present[type] = true; }
        }
    }
    unsigned tries = 0, candidate = 0;
    while (true) {
        if (!candidate) {
            do {
                candidate = random.range(20);
                if (!present[candidate] || int(candidate) == excluded_) { candidate = 0; }
                ++tries;
                if (tries > 50) { break; }
            } while (!candidate);
        }
        if (tries <= 50) { return candidate; }
        if (excluded_ != -1) { excluded_ = -1; continue; }
        int chosen = previous_;
        if (chosen == -1) { chosen = int(random.range(limit)) + 1; }
        // The separate MT path is only reached when the previous fired type is zero (bomb).
        return chosen ? unsigned(chosen) : random.fallback() % limit + 1;
    }
}

QueuedEgg EggQueue::next(const StompedGrid& grid, EggRandomSource& random)
{
    if (position_ > lastScripted_) { return {randomColor(grid,random),0}; }
    const unsigned type = types_[position_], bonus = bonuses_[position_];
    const unsigned resolved = type == 20 ? randomColor(grid,random) : type;
    ++position_;
    return {resolved,bonus};
}
