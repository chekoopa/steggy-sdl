#include "endless_egg_queue.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

EndlessEggQueue::EndlessEggQueue(unsigned pendingBonus) : pendingBonus_(pendingBonus)
{
    if (pendingBonus > 20) { throw std::invalid_argument("Unsupported Endless reward request"); }
}
QueuedEgg EndlessEggQueue::next(const StompedGrid& grid, EggRandomSource& random, int cachedBottom, int warningLine)
{
    const unsigned limit = grid.eggTypeLimit();
    if (!std::isfinite(grid.lastRow) || grid.lastRow < -1 || grid.lastRow >= 100 || limit < 1 || limit > 20) {
        throw std::invalid_argument("Unsupported Endless charge grid");
    }
    // This first selection is consumed even if the near-bottom branch replaces
    // it with a color from the last two rows. The low-field branch skips MT.
    unsigned type = random.range(limit)+1;
    if (!(std::int64_t(cachedBottom) < std::int64_t(warningLine)+16*(4-int(limit)) || random.fallback()%3 == 1)) {
        std::array<bool,20> present{};
        const int first = std::max(0,int(double(grid.lastRow)-1.0));
        for (int col = 0; col < 15; ++col) { for (int row = first; double(row) <= grid.lastRow; ++row) {
            const auto color = grid.cell(col,row)&255;
            if (color > 0 && color < 18) { present[color] = true; }
        } }
        unsigned attempts = 0;
        type = 0;
        while (true) {
            if (!type) {
                do {
                    type = random.range(20);
                    if (!present[type] || int(type) == excluded_) { type = 0; }
                    ++attempts;
                    if (attempts > 50) { break; }
                } while (!type);
            }
            if (attempts <= 50) { break; }
            if (excluded_ == -1) { type = random.range(limit)+1; break; }
            // The attempt count is deliberately not reset here. A nonzero
            // 51st candidate remains set, so that path consumes no 52nd probe.
            excluded_ = -1;
        }
    }
    unsigned bonus = pendingBonus_;
    if (bonus == 20) {
        if (cachedBottom > 280 && random.range(3) == 0) { bonus = 5; }
        if (bonus == 20 && cachedBottom > 340) { bonus = 5; }
        if (bonus == 20 && random.range(5) == 2) {
            constexpr unsigned special[] = {1,6,7};
            bonus = special[random.range(3)];
        }
        if (bonus == 20) {
            bonus = random.range(3)+2;
            if (random.range(2) == 0) { bonus += 6; }
        }
    }
    pendingBonus_ = 0;
    return {type,bonus};
}
