#include "fossil_egg_queue.h"
#include <stdexcept>

FossilEggQueue::FossilEggQueue(unsigned pendingBonus) : pendingBonus_(pendingBonus)
{
    if (pendingBonus > 20) { throw std::invalid_argument("Unsupported Fossil pending bonus"); }
}
void FossilEggQueue::fired(unsigned type)
{
    if (type > 19) { throw std::invalid_argument("Unsupported Fossil fired egg"); }
    excluded_ = previous_ = int(type);
}
void FossilEggQueue::setPendingBonus(unsigned value)
{
    if(value > 20) { throw std::invalid_argument("Unsupported Fossil pending bonus"); }
    pendingBonus_ = value;
}
QueuedEgg FossilEggQueue::next(const StompedGrid& grid, EggRandomSource& random, int cachedBottom)
{
    const unsigned type = selectGridEggColor(grid,random,excluded_,previous_);
    QueuedEgg egg{type,0};
    if (pendingBonus_ && type < 15) {
        if (pendingBonus_ == 20) {
            if (cachedBottom > 280 && random.range(3) == 0) { pendingBonus_ = 5; }
            if (pendingBonus_ == 20 && cachedBottom > 340) { pendingBonus_ = 5; }
            if (pendingBonus_ == 20 && random.range(6) == 2) { pendingBonus_ = 1; }
            if (pendingBonus_ == 20) { pendingBonus_ = random.range(3)+8; }
        }
        egg.bonus = pendingBonus_; pendingBonus_ = 0;
    }
    return egg;
}
QueuedEgg FossilEggQueue::initialCharge(const StompedGrid& grid, EggRandomSource& random, int cachedBottom)
{
    const auto pending = pendingBonus_;
    const auto egg = next(grid,random,cachedBottom);
    pendingBonus_ = pending;
    return {egg.type,0};
}
