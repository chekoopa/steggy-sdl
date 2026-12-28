#pragma once
#include "ui_bridge.h"
#include <string>
#include <utility>

class CreditsDialog : private Sexy::ButtonListener {
public:
    void setAudio(AudioSink* audio) { host_.setAudio(audio); }
    CreditsDialog(SDL_Renderer* renderer, Uint32 windowId, const ImageLoader& resources);
    void handleEvent(const SDL_Event& event, bool focused);
    void update() { host_.update(); }
    void draw();
    bool closeRequested() const { return close_; }
    std::string takeUrlRequest() { return std::exchange(url_,{}); }
    SDL_Rect bounds() const { return bounds_; }
    int cursorKind() const { return dragging_ ? 2 : host_.cursorKind(); }
private:
    void ButtonDepress(int id) override;
    void layout();
    SDL_Renderer* renderer_;
    Uint32 windowId_;
    UiImage background_, button_;
    SdlUiFont headerFont_, bodyFont_;
    DialogButton done_;
    Sexy::HyperlinkWidget raptisoft_, skaven_;
    WidgetHost host_;
    SDL_Rect bounds_{220,60,350,350};
    bool close_ = false, dragging_ = false;
    int dragX_ = 0, dragY_ = 0;
    std::string url_;
};
