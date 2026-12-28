#pragma once
#include "ui_bridge.h"
#include "properties.h"
#include <optional>

class ScoreNameDialog : private Sexy::ButtonListener {
public:
    void setAudio(AudioSink* audio) { host_.setAudio(audio); }
    enum class Purpose { HighScore, SaveDescription };
    enum class Result { Pending, Okay, Cancel };
    ScoreNameDialog(SDL_Renderer* renderer, Uint32 windowId, const ImageLoader& resources,
        const Properties& properties, std::string name, Purpose purpose = Purpose::HighScore, std::optional<Image> preview = {});
    ~ScoreNameDialog();
    void handleEvent(const SDL_Event& event, bool focused);
    void update();
    void draw();
    Result result() const { return result_; }
    const std::string& name() const { return name_; }
    SDL_Rect bounds() const { return bounds_; }
    SDL_Rect editBounds() const { return {bounds_.x+47,bounds_.y+98+editShift_,286,24}; }
    int cursorKind() const { return dragging_ ? 2 : host_.cursorKind(); }
    void saveFailed() { result_ = Result::Pending; error_ = true; editing_ = true; }
private:
    void ButtonDepress(int id) override;
    void layout();
    void eraseSelection();
    void resetCaret() { blink_ = 0; }
    SDL_Renderer* renderer_;
    Uint32 windowId_;
    const Properties& properties_;
    UiImage background_, button_;
    SdlUiFont headerFont_, bodyFont_;
    DialogButton okay_, cancel_;
    WidgetHost host_;
    SDL_Rect bounds_{211,225,375,200};
    std::string name_;
    bool description_ = false;
    int editShift_ = 0, textLimit_ = 115;
    std::size_t charLimit_ = 20;
    std::unique_ptr<UiImage> preview_;
    std::size_t caret_ = 0, anchor_ = 0;
    unsigned blink_ = 0;
    bool focused_ = false, editing_ = true, dragging_ = false, error_ = false, textWasActive_;
    int dragX_ = 0, dragY_ = 0;
    Result result_ = Result::Pending;
};
