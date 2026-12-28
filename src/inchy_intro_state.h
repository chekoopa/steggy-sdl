#pragma once
#include <array>

enum class InchyIntroKind { Welcome, GameOver, Silent };
struct InchyIntroPose { unsigned body; int mouth; };

// 0x422D90/0x422E30/0x422FB0: deterministic presentation, no RNG or audio state.
inline InchyIntroPose inchyIntroPose(InchyIntroKind kind, unsigned ticks)
{
    InchyIntroPose pose{ticks < 125 ? 1u : 0u,-1};
    if (ticks < 175) { return pose; }
    struct Frame { int mouth; unsigned duration; };
    constexpr std::array<Frame,9> welcome{{{0,5},{1,8},{-1,5},{3,10},{0,10},{2,10},{0,10},{3,10},{1,10}}};
    constexpr std::array<Frame,5> gameOver{{{2,5},{1,15},{3,10},{0,15},{2,10}}};
    const auto sample = [&](const auto& sequence) {
        unsigned offset = ticks-175;
        for (const auto& frame : sequence) {
            if (offset < frame.duration) { return frame.mouth; }
            offset -= frame.duration;
        }
        return -1;
    };
    if (kind == InchyIntroKind::Welcome) { pose.mouth = sample(welcome); }
    else if (kind == InchyIntroKind::GameOver) { pose.mouth = sample(gameOver); }
    return pose;
}
