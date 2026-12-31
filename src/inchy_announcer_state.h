#pragma once
#include <array>
#include <vector>

struct StompedSnapshotCodec;

// 0x423010/0x423040/0x423250/0x423650; blinking consumes the shared app MT.
class ComboAnnouncements {
    friend struct StompedSnapshotCodec;
public:
    bool request(unsigned rank) {
        if (rank < 1 || rank > 7 || (rank_ == 7 && speaking())) { return false; }
        pending_.push_back({50,rank+1}); return true;
    }
    void show(unsigned delay = 100) { if (!phase_) { pending_.push_back({delay,0}); } }
    void hide() { if (phase_ == 5) { pending_.push_back({0,1}); } }
    void enableBlink() { blinkEnabled_ = true; }
    int blinkClock() const { return blinkTicks_; }
    bool blinking() const { return phase_ == 5 && ((blinkTicks_ > 20 && blinkTicks_ < 30) || (blinkTicks_ > 0 && blinkTicks_ < 10)); }
    bool mouthFinished() const { return mouthFinished_; }
    template<class Emit> void update(const Emit& emit) { update(emit,[] { return 0u; },[] { return false; }); }
    template<class Emit, class Next> void update(const Emit& emit, const Next& next) { update(emit,next,[] { return false; }); }
    // Completion is consumed before blink/pending work. A missing loaded egg
    // defers the highest combo reward without retaining its visible caption.
    template<class Emit, class Next, class Reward> void update(const Emit& emit, const Next& next, const Reward& reward) {
        if (phase_ && phase_ != 5 && --phaseTicks_ == 0) {
            if (phase_ == 1) { phase_ = 2; phaseTicks_ = 3; }
            else if (phase_ == 2) { phase_ = 5; }
            else if (phase_ == 3) { phase_ = 4; phaseTicks_ = 3; }
            else { phase_ = 0; }
        }
        if (phase_ == 5 && mouthFinished_) {
            balloon_ = false;
            if (rank_ != 7 || reward()) { mouthFinished_ = false; }
        }
        if (blinkEnabled_ && --blinkTicks_ < -50) { blinkTicks_ = int(next()%100)+250; }
        bool completed=false;
        if (speaking()) { ++mouthTicks_;completed=!speaking(); }
        for (auto i = pending_.begin(); i != pending_.end();) {
            if (i->ticks) { --i->ticks; }
            if (!i->ticks) {
                const auto action = i->action;
                rank_ = 0;
                if (action < 2) { phase_ = action ? 3 : 1; phaseTicks_ = 3; }
                else {
                    rank_ = mouthRank_ = action-1; mouthTicks_ = 0; balloon_ = true;mouthFinished_=false;
                    emit(rank_);
                }
                i = pending_.erase(i);
            } else { ++i; }
        }
        // The native lip controller runs last, so this is seen next update.
        if (completed && mouthRank_ && mouthTicks_ == duration(mouthRank_)) { mouthFinished_=true; }
    }
    int body() const { return phase_ == 5 ? 2 : phase_ == 1 || phase_ == 4 ? 0 : phase_ == 2 || phase_ == 3 ? 1 : -1; }
    int mouth() const {
        if (phase_ != 5 || !speaking()) { return -1; }
        auto ticks = mouthTicks_;
        for (const auto& frame : sequence(mouthRank_)) {
            if (ticks < frame.ticks) { return frame.image; }
            ticks -= frame.ticks;
        }
        return -1;
    }
    unsigned caption() const { return balloon_ ? rank_ : 0; }
    bool speaking() const { return mouthRank_ && mouthTicks_ < duration(mouthRank_); }
    static unsigned duration(unsigned rank) {
        unsigned ticks = 0; for (const auto& frame : sequence(rank)) { ticks += frame.ticks; } return ticks;
    }
    static const char* sound(unsigned rank) {
        constexpr const char* names[] = {"xcombo","xsupercombo","xcambriancombo","xtriassiccombo",
            "xjurassiccombo","xcretaceouscombo","xdynamitecombo"};
        return names[rank-1];
    }
private:
    struct Frame { int image = 0; unsigned ticks = 0; };
    static const std::array<Frame,9>& sequence(unsigned rank) {
        static constexpr std::array<std::array<Frame,9>,8> frames{{
            {},
            {{{2,15},{0,20}}},
            {{{0,15},{3,5},{1,15},{3,10},{2,5},{1,15},{0,35}}},
            {{{2,5},{1,15},{3,10},{0,5},{2,10},{1,25},{0,35}}},
            {{{0,10},{2,10},{1,10},{2,10},{1,10},{3,10},{1,25},{0,35}}},
            {{{0,15},{1,15},{3,5},{2,15},{3,5},{1,25},{0,35}}},
            {{{2,15},{3,10},{1,15},{3,10},{2,15},{3,10},{2,20},{0,35}}},
            {{{2,5},{1,10},{2,10},{0,15},{3,10},{1,15},{3,10},{2,20},{0,35}}}
        }};
        return frames[rank < frames.size() ? rank : 0];
    }
    struct Pending { unsigned ticks, action; };
    std::vector<Pending> pending_;
    unsigned phase_ = 0, phaseTicks_ = 0;
    unsigned rank_ = 0, mouthRank_ = 0, mouthTicks_ = 0;
    bool balloon_ = false;
    bool mouthFinished_ = false; // Native actor+89, independent of caption visibility.
    int blinkTicks_ = 0;
    bool blinkEnabled_ = false; // Standalone diagnostics omit the app sidebar consumer.
};
