#include "mama_warning.h"

void MamaWarning::update(int remaining)
{
    // 0x411D5D: this clock runs in active play, after shot completion.
    if (remaining > 0 && remaining < 4) {
        if (--ticks_ <= 0) { ticks_ = 125; }
    } else { ticks_ = 2; }
}
unsigned MamaWarning::alpha(int remaining) const
{
    if (remaining <= 0 || remaining >= 4) { return 0; }
    // 0x41015D stores the x87 product as float before truncating to int.
    return unsigned(int(float(double(ticks_)*double(0.0080000004f)*255.0)));
}
