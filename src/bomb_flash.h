#pragma once
#include <cstdint>
#include <optional>

// Native Thunderbolt controller 0x407E00/0x407E80, independent of SDL/RNG.
// The owner starts by changing the existing loaded egg to type0, bonus0,
// and applies loadedType events in-place without changing position or spark.
class BombFlash {
    friend struct StompedSnapshotCodec;
public:
    struct State {
        std::int32_t remaining=175;
        bool bomb=true;
        std::int32_t toggleTicks=15;
        std::uint32_t originalType=0;
    };
    struct Update {
        bool active=true,toggled=false,expired=false;
        std::optional<std::uint32_t> loadedType={};
    };
    explicit BombFlash(std::uint32_t originalType);
    // Explicit native saved state: no begin event or constructor audio.
    explicit BombFlash(State state) : state_(state) {}
    Update update();
    const State& state() const { return state_; }
    bool active() const { return active_; }
    bool bomb() const { return active_&&state_.bomb; } // Native solid-white background phase.
    bool visible() const { return active_&&!state_.bomb; }
    std::uint32_t type() const { return active_&&!state_.bomb?state_.originalType:0; }
private:
    State state_;
    bool active_=true;
};
