#include "tank.h"

#include <algorithm>

int Tank::centerY(float gridY) { return std::max(433,int(double(gridY)+61.0)); }
unsigned Tank::wordFrame() const
{
    constexpr unsigned words[] = {4,2,3,1};
    return words[phrase_];
}
void Tank::update(const NextRandom& next)
{
    if (idleTicks_ <= 0) {
        idleTicks_ = int(next()%100)+100;
        eyes_ = next()&3;
    } else { --idleTicks_; }
    if (pose_ == Pose::Blink && --blinkTicks_ <= 0) { pose_ = Pose::Idle; }
    if (pose_ == Pose::Speaking && --durations_[syllable_] <= 0) {
        if (++syllable_ >= count_) { pose_ = Pose::Idle; syllable_ = 0; }
    }
}
void Tank::react(unsigned matched, bool danger, const NextRandom& next)
{
    pose_ = Pose::Blink; blinkTicks_ = 40; idleTicks_ = 0;
    if (danger || matched < 5) { return; }
    phrase_ = next()&3; // A bomb still consumes this draw before forcing phrase 2.
    if (matched == 100) { phrase_ = 2; }
    switch (phrase_) {
    case 0: frames_ = {0,1,0,3,0,0,0}; durations_ = {10,35,10,40,15,0,0}; count_ = 5; break;
    case 1: frames_ = {1,0,0,0,0,0,0}; durations_ = {35,15,0,0,0,0,0}; count_ = 2; break;
    case 2: frames_ = {1,2,0,0,0,0,0}; durations_ = {15,35,35,0,0,0,0}; count_ = 3; break;
    case 3: frames_ = {1,3,0,3,1,2,0}; durations_ = {18,6,5,10,20,30,15}; count_ = 7; break;
    }
    pose_ = Pose::Speaking; syllable_ = 0;
}
