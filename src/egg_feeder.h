#pragma once

struct StompedSnapshotCodec;

#include "egg_queue.h"
#include <functional>
#include <optional>

struct CarriedEgg {
    QueuedEgg egg;
    float x = 0, y = 0, spark = 0;
};

// 0x437AA0/0x437B20/0x438010: held egg, throw, hide/select/rise cycle.
class EggFeeder {
    friend struct StompedSnapshotCodec;
public:
    using NextEgg = std::function<std::optional<QueuedEgg>()>;
    void reset(int centerX, std::optional<QueuedEgg> held);
    // Native constructor leaves the feeder empty and selects on its first update.
    void selectOnNextUpdate() { selectPending_ = true; blocked_ = false; }
    void shoot();
    void invalidateHeld() { invalid_ = true; blocked_ = false; }
    std::optional<CarriedEgg> update(int centerX, bool gameOver, const NextEgg& next, bool active = true);
    const std::optional<CarriedEgg>& held() const { return held_; }
    const std::optional<CarriedEgg>& thrown() const { return thrown_; }
    std::optional<CarriedEgg>& held() { return held_; }
    std::optional<CarriedEgg>& thrown() { return thrown_; }
    double bodyOffset() const { return double(bob_)+hidden_; }
    float hidden() const { return hidden_; }
    bool alertVisible() const { return alertVisible_; }
    bool alertSound() const { return alertSound_; }
private:
    void positionHeld(int centerX);
    std::optional<CarriedEgg> held_, thrown_;
    float hidden_ = 0, bob_ = -5, throwVy_ = -8;
    unsigned phase_ = 0;
    bool blocked_ = false, invalid_ = false;
    bool selectPending_ = false; // Native character+57, consumed before the hide/rise update.
    bool specialAlert_ = false; // Native character+48: extra alert-clock pass while visible and active.
    int alertTicks_ = 0;
    bool alertVisible_ = false;
    bool alertSound_ = false; // Output event from the last update, never saved.
};
