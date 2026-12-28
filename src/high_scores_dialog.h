#pragma once
#include "high_scores.h"
#include "ui_bridge.h"
#include "properties.h"

class HighScoresDialog : private Sexy::ButtonListener {
public:
    void setAudio(AudioSink* audio) { host_.setAudio(audio); }
    HighScoresDialog(SDL_Renderer* renderer, Uint32 windowId, const ImageLoader& resources, const Properties& properties);
    HighScoresDialog(SDL_Renderer* renderer, Uint32 windowId, const ImageLoader& resources, const Properties& properties, HighScores scores);
    void handleEvent(const SDL_Event& event, bool focused);
    void update() { host_.update(); }
    void draw();
    bool closeRequested() const { return close_; }
    SDL_Rect bounds() const { return bounds_; }
    const HighScores& scores() const { return scores_; }
    int cursorKind() const { return dragging_ ? 2 : host_.cursorKind(); }
private:
    void ButtonDepress(int id) override;
    void layout();
    void drawTable(SdlUiGraphics& g, const HighScoreTable& table, int x, int y);
    SDL_Renderer* renderer_;
    Uint32 windowId_;
    const Properties& properties_;
    HighScores scores_;
    UiImage background_, button_;
    SdlUiFont headerFont_, bodyFont_;
    DialogButton done_;
    WidgetHost host_;
    SDL_Rect bounds_{181,50,428,400};
    bool close_ = false, dragging_ = false;
    int dragX_ = 0, dragY_ = 0;
};
