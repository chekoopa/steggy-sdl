#pragma once

struct StompedSnapshotCodec;

// Stomped game+1444, distinct from the meter fill and unsafe-grid flash.
class MamaWarning {
    friend struct StompedSnapshotCodec;
public:
    void update(int remaining);
    void reset() { ticks_ = 0; }
    unsigned alpha(int remaining) const;
    int ticks() const { return ticks_; }
private:
    int ticks_ = 0;
};
