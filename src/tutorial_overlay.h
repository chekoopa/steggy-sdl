#pragma once
#include "tutorial_session.h"
#include "properties.h"
#include "ui_bridge.h"

// Tutor::Draw/Resize, 0x43A720/0x43A2E0. The host applies requests after
// draining its event queue. The original game input may pass through the text.
class TutorialOverlay : private Sexy::ButtonListener {
public:
    TutorialOverlay(SDL_Renderer* renderer, Uint32 windowId, const ImageLoader& resources);
    void sync(const TutorialSession& session);
    bool handleEvent(const SDL_Event& event, bool focused);
    int takeRequest() { const int result = pending_; pending_ = -1; return result; }
    bool transitionPending() const { return pending_ >= 0; }
    void draw();
    bool visible() const { return visible_; }
    SDL_Rect continueBounds() const { return {continue_.mX,continue_.mY,continue_.mWidth,continue_.mHeight}; }
    int textHeight() const { return layout_.height; }
private:
    void ButtonDepress(int id) override { pending_ = id; host_.setFocused(false); }
    TextLayout wrap(const std::string& value, int width) const;
    void arrow(SdlUiGraphics& graphics, const TutorialStep& step);
    SDL_Renderer* renderer_;
    Properties properties_;
    BitmapFont font_;
    TextRenderer text_;
    SdlUiFont linkFont_;
    UiImage inchy_, button_;
    AtlasButton continue_;
    WidgetHost host_;
    std::vector<std::unique_ptr<Sexy::HyperlinkWidget>> links_;
    std::optional<TutorialStep> step_;
    TextLayout layout_;
    bool visible_ = false, capturing_ = false;
    int state_ = -1, pending_ = -1;
};
