#pragma once
#include "save_game_catalog.h"
#include "ui_bridge.h"
#include "properties.h"

class SaveGameDialog : private Sexy::ButtonListener {
public:
    void setAudio(AudioSink* audio) { host_.setAudio(audio); }
    enum class Result { Pending, Save, Cancel };
    SaveGameDialog(SDL_Renderer*, Uint32, const ImageLoader&, const Properties&, std::array<SaveGameEntry,8>);
    void handleEvent(const SDL_Event&, bool focused);
    void update() { host_.update(); }
    void draw();
    Result result() const { return result_; }
    int selected() const { return selected_; }
    const SaveGameEntry& entry() const { return slots_.at(std::size_t(selected_)); }
    void resume() { result_ = Result::Pending; host_.setFocused(false); }
    int cursorKind() const { return host_.cursorKind(); }
    SDL_Rect bounds() const { return {190,15,428,450}; }
    SDL_Rect saveBounds() const { return {save_.mX,save_.mY,save_.mWidth,save_.mHeight}; }
    SDL_Rect cancelBounds() const { return {cancel_.mX,cancel_.mY,cancel_.mWidth,cancel_.mHeight}; }
    SDL_Rect slotBounds(unsigned i) const { return {254+int(i%4)*80,177+int(i/4)*100,60,60}; }
private:
    void ButtonDepress(int id) override;
    SDL_Renderer* renderer_;
    Uint32 windowId_;
    const Properties& properties_;
    std::array<SaveGameEntry,8> slots_;
    std::array<std::unique_ptr<UiImage>,8> thumbs_;
    UiImage background_, button_;
    SdlUiFont header_, body_, tiny_;
    DialogButton save_, cancel_;
    WidgetHost host_;
    int selected_ = -1;
    bool noSelection_ = false;
    Result result_ = Result::Pending;
};
