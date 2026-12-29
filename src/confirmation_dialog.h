#pragma once
#include "ui_bridge.h"
#include "properties.h"

// Native app NewDialog geometry and Yes/No labels; consumers decide the action.
class ConfirmationDialog : private Sexy::ButtonListener {
public:
    void setAudio(AudioSink* audio) { host_.setAudio(audio); }
    enum class Result { Pending, Yes, No };
    enum class Buttons { YesNo, Okay };
    ConfirmationDialog(SDL_Renderer* renderer, Uint32 windowId, const ImageLoader& resources,
        const Properties& properties, std::string heading, std::string message, Buttons buttons = Buttons::YesNo);
    void handleEvent(const SDL_Event& event, bool focused);
    void update() { host_.update(); }
    void draw();
    Result result() const { return result_; }
    SDL_Rect bounds() const { return bounds_; }
    SDL_Rect yesBounds() const { return {yes_.mX,yes_.mY,yes_.mWidth,yes_.mHeight}; }
    SDL_Rect noBounds() const { return {no_.mX,no_.mY,no_.mWidth,no_.mHeight}; }
    int cursorKind() const { return dragging_ ? 2 : host_.cursorKind(); }
private:
    void ButtonDepress(int id) override;
    void layout();
    SDL_Renderer* renderer_;
    Uint32 windowId_;
    UiImage background_, button_;
    SdlUiFont headerFont_, buttonFont_;
    BitmapFont bodyFont_;
    TextRenderer bodyText_;
    TextLayout bodyLayout_;
    std::string heading_;
    DialogButton yes_, no_;
    WidgetHost host_;
    SDL_Rect bounds_{220,150,368,0};
    Result result_ = Result::Pending;
    Buttons buttons_;
    bool dragging_ = false;
    int dragX_ = 0, dragY_ = 0;
};
