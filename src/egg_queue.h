#pragma once

struct StompedSnapshotCodec;

#include "stomped_levels.h"
#include "LegacyMTRand.h"

class EggRandomSource {
public:
    virtual ~EggRandomSource() = default;
    virtual unsigned range(unsigned bound) = 0;
    virtual std::uint32_t fallback() = 0;
};

// EXE 0x431D50/0x431DA0/0x431E00, plus the separate app MTRand fallback.
class EggRandom : public EggRandomSource {
    friend struct StompedSnapshotCodec;
public:
    EggRandom(std::uint32_t selectionSeed, std::uint32_t fallbackSeed);
    unsigned range(unsigned bound) override;
    std::uint32_t fallback() override { return fallback_.Next(); }
    std::uint32_t nextVisual() { return fallback_.Next(); } // Same app MT stream as the post-bomb fallback.
private:
    std::array<std::uint32_t,55> state_{};
    unsigned first_ = 0, second_ = 31;
    Sexy::LegacyMTRand fallback_;
};

struct QueuedEgg { unsigned type, bonus; };

class EggQueue {
    friend struct StompedSnapshotCodec;
public:
    explicit EggQueue(const StompedRound& round);
    void reset(const StompedRound& round); // Round loading retains previous/excluded fired types.
    QueuedEgg next(const StompedGrid& grid, EggRandomSource& random);
    void fired(unsigned type) { excluded_ = previous_ = int(type); }
    std::size_t position() const { return position_; }
private:
    unsigned randomColor(const StompedGrid& grid, EggRandomSource& random);
    std::array<std::uint8_t,256> types_, bonuses_;
    std::size_t position_ = 0, lastScripted_ = 0;
    int excluded_ = -1, previous_ = -1;
};
