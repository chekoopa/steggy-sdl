#pragma once
#include "fossil_runtime.h"
#include "fossil_museum.h"
#include <SDL.h>
#include <functional>
#include <memory>

class FossilMuseum;
struct FossilMuseumCollection;
struct FossilCampaignState;

// Owns the real Museum and finite campaign around the headless game. Native
// 0x40B420 updates Museum before deciding whether gameplay can run.
class FossilSession {
public:
    using MuseumFactory = std::function<std::unique_ptr<FossilMuseum>(const FossilMuseumCollection&)>;
    using RoundMaskFactory = std::function<FossilFragmentMask(const FossilRoundConfig&)>;
    explicit FossilSession(std::unique_ptr<FossilRuntime> game, MuseumFactory museumFactory = {},RoundMaskFactory roundFactory = {});
    ~FossilSession();
    // Ordinary manual pause keeps Museum arrows live; Tutorial suspends all.
    void update(bool museumWhilePaused = false);
    bool handleMuseumEvent(const SDL_Event& event, bool focused,bool allowPaused = false);
    bool openMuseum(bool allowCompleted = false); // Manual Sidebar action ignores game+580.
    void updateMuseum(bool freeze336 = false); // Results keep Museum and panel clocks separate.
    void setPaused(bool value);
    bool paused() const { return game_->paused(); }
    bool supportsMuseum() const { return bool(museumFactory_); }
    FossilRuntime& runtime() { return *game_; }
    const FossilRuntime& runtime() const { return *game_; }
    FossilMuseum* museum() { return museum_.get(); }
    const FossilMuseum* museum() const { return museum_.get(); }
    bool nextFragmentUnsupported() const { return nextFragmentUnsupported_; }
    bool missingMuseumBackend() const { return missingMuseumBackend_; }
    FossilMuseumCollection collectionState() const;
    FossilCampaignState campaignState() const;
    void restoreCampaignState(const FossilCampaignState&);
    std::uint64_t roundGeneration() const { return game_->roundGeneration(); }
    bool campaignComplete() const { return game_->campaignComplete(); }
    bool museumButtonHovered() const { return museumHover_; }
    bool museumButtonPressed() const { return museumCaptured_ && museumHover_; }
    static constexpr SDL_Rect museumButtonBounds() { return {98,390,25,24}; } // 0x4351ED.
private:
    bool createMuseum(bool automatic);
    void closeMuseum();
    std::unique_ptr<FossilRuntime> game_;
    MuseumFactory museumFactory_;
    RoundMaskFactory roundFactory_;
    FossilMuseumCollection collection_;
    std::optional<std::pair<int,unsigned>> pendingMaskCommit_;
    std::unique_ptr<FossilMuseum> museum_;
    int savedPage_ = 0;
    bool closePending_ = false, museumCaptured_ = false, museumHover_ = false;
    bool nextFragmentUnsupported_ = false, missingMuseumBackend_ = false;
};
