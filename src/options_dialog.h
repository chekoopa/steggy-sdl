#pragma once
#include "game_settings.h"
#include "ui_bridge.h"
#include "properties.h"

class OptionsDialog : private Sexy::ButtonListener, private Sexy::SliderListener, private Sexy::CheckboxListener {
public:
    void setAudio(AudioSink* audio) { host_.setAudio(audio); }
    OptionsDialog(SDL_Renderer* renderer, Uint32 windowId, const ImageLoader& resources,
        const Properties& properties, GameSettings settings);
    void handleEvent(const SDL_Event& event, bool focused);
    void update();
    bool showingExtendedOptions() const { return extended_; }
    bool takeCreditsRequest() { const bool result = credits_; credits_ = false; return result; }
    bool takeHighScoresRequest() { const bool result = highScores_; highScores_ = false; return result; }
    void suspendInput() { host_.setFocused(false); dragging_ = false; }
    void draw();
    const GameSettings& settings() const { return settings_; }
    bool closeRequested() const { return close_; }
    bool cancelled() const { return cancelled_; }
    void applyFailed() { close_ = false; error_ = true; }
    int cursorKind() const { return dragging_ ? 2 : host_.cursorKind(); }
    SDL_Rect bounds() const { return bounds_; }
private:
    void ButtonDepress(int id) override;
    void SliderVal(int id, double value) override;
    void CheckboxChecked(int id, bool checked) override;
    void layout();
    SDL_Renderer* renderer_;
    Uint32 windowId_;
    const Properties& properties_;
    GameSettings settings_;
    UiImage background_, button_, track_, thumb_, unchecked_, checked_;
    SdlUiFont headerFont_, bodyFont_;
    Sexy::Slider music_, sound_;
    Sexy::Checkbox fullscreen_, custom_, dangerShake_;
    std::vector<std::unique_ptr<Sexy::ButtonWidget>> buttons_;
    WidgetHost host_;
    SDL_Rect bounds_{205,50,380,339};
    bool highScores_ = false, credits_ = false, close_ = false, error_ = false, dragging_ = false, cancelled_ = false;
    bool extended_ = false, pagePending_ = false;
    int dragX_ = 0, dragY_ = 0;
};
