#pragma once

#include "UiWidgets.h"
#include "text_renderer.h"

class SdlUiFont : public Sexy::Font {
public:
    SdlUiFont(SDL_Renderer* renderer, BitmapFont font);
    int StringWidth(const std::string& text) const override;
    int GetAscent() const override { return font_.ascent(); }
    void draw(const std::string& text, int x, int baseline, SDL_Color color) const;
private:
    BitmapFont font_;
    TextRenderer renderer_;
};

class SdlUiGraphics : public Sexy::Graphics {
public:
    SdlUiGraphics(SDL_Renderer* renderer, int x = 0, int y = 0)
        : renderer_(renderer), x_(x), y_(y) {}
    void SetColor(SDL_Color color) override { color_ = color; }
    void SetFont(const Sexy::Font* font) override;
    void DrawString(const std::string& text, int x, int baseline) override;
    void FillRect(int x, int y, int width, int height) override;
private:
    SDL_Renderer* renderer_;
    int x_, y_;
    SDL_Color color_{255, 255, 255, 255};
    const SdlUiFont* font_ = nullptr;
};

// Borrows a fixed widget list; widgets and listeners outlive the host.
// Callbacks must not mutate the list. Only left-pointer input is supported yet.
class WidgetHost {
public:
    explicit WidgetHost(Uint32 windowId) : windowId_(windowId) {}
    void add(Sexy::Widget& widget) { widget.mHasFocus = focused_; widgets_.push_back(&widget); }
    void setFocused(bool focused);
    void handleEvent(const SDL_Event& event);
    void update();
    void draw(SDL_Renderer* renderer);
private:
    void position(int x, int y);
    void hover(Sexy::Widget* widget);
    Uint32 windowId_;
    bool focused_ = false;
    std::vector<Sexy::Widget*> widgets_;
    Sexy::Widget* over_ = nullptr;
    Sexy::Widget* capture_ = nullptr;
};
