#pragma once

struct StompedSnapshotCodec;

#include <array>
#include <cstdint>
#include <functional>

// 0x438400/0x438440/0x4384D0: Tank's idle eyes and reaction sequence.
class Tank {
    friend struct StompedSnapshotCodec;
public:
    enum class Pose { Idle, Blink, Speaking };
    using NextRandom = std::function<std::uint32_t()>;
    void update(const NextRandom& next);
    void react(unsigned matched, bool danger, const NextRandom& next);
    Pose pose() const { return pose_; }
    unsigned eyes() const { return eyes_; }
    unsigned mouth() const { return frames_[syllable_]; }
    unsigned wordFrame() const;
    int idleTicks() const { return idleTicks_; }
    static int centerY(float gridY);
private:
    Pose pose_ = Pose::Idle;
    unsigned eyes_ = 0, phrase_ = 0, syllable_ = 0, count_ = 0;
    int idleTicks_ = 0, blinkTicks_ = 0;
    std::array<unsigned,7> frames_{};
    std::array<int,7> durations_{};
};
