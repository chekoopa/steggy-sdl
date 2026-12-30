#pragma once
#include "stomped_levels.h"

// 0x412421..0x412487; uses the common update's previously sampled bottom.
class TimeTrialMotion {
public:
    explicit TimeTrialMotion(int targetY);
    void updateEntrance(StompedGrid& grid);
    void updatePlaying(StompedGrid& grid,int cachedBottom,int limit=250);
    bool ready() const { return ready_; }
    void setReady(bool value) { ready_=value; }
    int entryTarget() const { return target_; }
private:
    friend struct StompedSnapshotCodec;
    int target_;
    bool ready_=false;
};
