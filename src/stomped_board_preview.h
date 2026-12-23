#pragma once

#include "stomped_levels.h"
#include "egg_flight.h"
#include "egg_resolution.h"
#include "egg_queue.h"
#include "ui_bridge.h"
#include <optional>

// Settled board diagnostic: egg queue, matching and detached eggs.
class StompedBoardPreview : private Sexy::ButtonListener {
public:
    StompedBoardPreview(SDL_Renderer* renderer, Uint32 windowId, const ImageLoader& resources,
        StompedLevels levels, int difficulty, std::uint32_t randomSeed = SDL_GetTicks());
    StompedBoardPreview(StompedBoardPreview&&) = delete;
    StompedBoardPreview& operator=(StompedBoardPreview&&) = delete;
    void handleEvent(const SDL_Event& event, bool focused);
    void update();
    void draw();
    bool returnRequested() const { return returnRequested_; }
    std::size_t roundIndex() const { return roundIndex_; }
    const StompedRound& round() const { return levels_.rounds.at(roundIndex_); }
    std::size_t visibleEggs() const;
    const StompedGrid& grid() const { return grid_; }
    bool shotInFlight() const { return flight_.has_value(); }
    unsigned loadedType() const { return loaded_ ? loaded_->type() : 0; }
    const EggResolution& lastResolution() const { return resolution_; }
    std::size_t fallingEggs() const { return falling_.size(); }
private:
    void loadNextEgg();
    void ButtonDepress(int id) override { if (id == 0) { returnRequested_ = true; } }
    SDL_Renderer* renderer_;
    Uint32 windowId_;
    StompedLevels levels_;
    std::size_t roundIndex_;
    StompedGrid grid_;
    EggQueue queue_;
    EggRandom random_;
    UiImage sidebar_, background_, eggs_, buttons_, score_, leftWall_, rightWall_, overlap_, sling_;
    AtlasButton newGame_;
    WidgetHost host_;
    std::optional<EggFlight> loaded_, flight_;
    EggResolution resolution_;
    std::vector<FallingEgg> falling_;
    int angle_ = 0;
    bool returnRequested_ = false;
};
