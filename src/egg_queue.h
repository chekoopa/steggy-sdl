#pragma once

struct StompedSnapshotCodec;

#include "stomped_levels.h"
#include "LegacyMTRand.h"
#include <memory>

class EggRandomSource {
public:
    virtual ~EggRandomSource() = default;
    virtual unsigned range(unsigned bound) = 0;
    virtual std::uint32_t fallback() = 0;
};

// Common game 0x404A70, shared by Stomped and Fossil. Selection may clear
// the excluded color after exhausting its native attempts.
unsigned selectGridEggColor(const StompedGrid& grid, EggRandomSource& random, int& excluded, int previous);

// EXE 0x431D50/0x431DA0/0x431E00, plus the separate app MTRand fallback.
class EggRandom : public EggRandomSource {
    friend struct StompedSnapshotCodec;
public:
    EggRandom(std::uint32_t selectionSeed, std::uint32_t fallbackSeed,
        std::shared_ptr<Sexy::LegacyMTRand> visual = {});
    EggRandom(const EggRandom& other);
    EggRandom& operator=(const EggRandom& other);
    std::shared_ptr<Sexy::LegacyMTRand> visualRandom() const { return fallback_; }
    void bindVisualRandom(std::shared_ptr<Sexy::LegacyMTRand> visual) { fallback_ = std::move(visual); }
    unsigned range(unsigned bound) override;
    std::uint32_t fallback() override { return fallback_->Next(); }
    std::uint32_t nextVisual() { return fallback_->Next(); } // Same app MT stream as the post-bomb fallback.
private:
    std::array<std::uint32_t,55> state_{};
    unsigned first_ = 0, second_ = 31;
    std::shared_ptr<Sexy::LegacyMTRand> fallback_;
};

struct QueuedEgg { unsigned type, bonus; };

class EggQueue {
    friend struct StompedSnapshotCodec;
public:
    explicit EggQueue(const StompedRound& round);
    void reset(const StompedRound& round); // Round loading retains previous/excluded fired types.
    QueuedEgg next(const StompedGrid& grid, EggRandomSource& random);
    QueuedEgg next(const StompedGrid& grid, EggRandomSource& random, int cachedBottom);
    void reward() { pendingBonus_ = 20; } // 0x403560: coalesced request, not a counter.
    void clearReward() { pendingBonus_ = 0; }
    unsigned pendingBonus() const { return pendingBonus_; }
    void fired(unsigned type) { excluded_ = previous_ = int(type); }
    std::size_t position() const { return position_; }
private:
    unsigned randomColor(const StompedGrid& grid, EggRandomSource& random);
    std::array<std::uint8_t,256> types_, bonuses_;
    std::size_t position_ = 0, lastScripted_ = 0;
    int excluded_ = -1, previous_ = -1;
    unsigned pendingBonus_ = 0; // Native game+264; 20 selects a bonus on the next eligible charge.
};
