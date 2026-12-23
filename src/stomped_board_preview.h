#pragma once

#include "stomped_levels.h"
#include "ui_bridge.h"

// Serialized layout at its saved Y, using settled board width. No simulation.
class StompedBoardPreview : private Sexy::ButtonListener {
public:
    StompedBoardPreview(SDL_Renderer* renderer, Uint32 windowId, const ImageLoader& resources,
        StompedLevels levels, int difficulty);
    StompedBoardPreview(StompedBoardPreview&&) = delete;
    StompedBoardPreview& operator=(StompedBoardPreview&&) = delete;
    void handleEvent(const SDL_Event& event, bool focused);
    void update() { host_.update(); }
    void draw();
    bool returnRequested() const { return returnRequested_; }
    std::size_t roundIndex() const { return roundIndex_; }
    const StompedRound& round() const { return levels_.rounds.at(roundIndex_); }
    std::size_t visibleEggs() const;
private:
    void ButtonDepress(int id) override { if (id == 0) { returnRequested_ = true; } }
    SDL_Renderer* renderer_;
    StompedLevels levels_;
    std::size_t roundIndex_;
    UiImage sidebar_, background_, eggs_, buttons_, score_, leftWall_, rightWall_, overlap_;
    AtlasButton newGame_;
    WidgetHost host_;
    bool returnRequested_ = false;
};
