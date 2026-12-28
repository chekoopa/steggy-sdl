#pragma once
#include "audio_sink.h"

#include "UiWidgets.h"
#include "text_renderer.h"
#include <vector>

class SdlUiFont : public Sexy::Font {
public:
    SdlUiFont(SDL_Renderer* renderer, BitmapFont font, int legacyAdvanceAdjustment = 0);
    int StringWidth(const std::string& text) const override;
    int GetAscent() const override { return font_.ascent(); }
    int height() const { return font_.height(); }
    void draw(const std::string& text, int x, int baseline, SDL_Color color) const;
private:
    TextLayout layout(const std::string& text) const;
    BitmapFont font_;
    TextRenderer renderer_;
    int legacyAdvanceAdjustment_ = 0;
};

class SdlUiGraphics : public Sexy::Graphics {
public:
    SdlUiGraphics(SDL_Renderer* renderer, int x = 0, int y = 0);
    ~SdlUiGraphics() override;
    SdlUiGraphics(const SdlUiGraphics&) = delete;
    SdlUiGraphics& operator=(const SdlUiGraphics&) = delete;
    void SetColor(SDL_Color color) override { color_ = color; }
    void SetFont(const Sexy::Font* font) override;
    void DrawString(const std::string& text, int x, int baseline) override;
    void FillRect(int x, int y, int width, int height) override;
    void DrawImage(SDL_Texture* texture, const SDL_Rect& source, int x, int y) override;
    void drawImageStretched(SDL_Texture* texture, const SDL_Rect& source, int x, int y, int width, int height);
    void drawImageBox(SDL_Texture* texture, const SDL_Rect& source, const SDL_Rect& destination);
    void fillPolygon(const std::vector<SDL_Point>& points, SDL_Color color);
    void ClipRect(int x, int y, int width, int height) override;
private:
    SDL_Renderer* renderer_;
    int x_, y_;
    SDL_Color color_{255, 255, 255, 255};
    const SdlUiFont* font_ = nullptr;
    SDL_Rect originalClip_{};
    bool hadClip_ = false, clipChanged_ = false;
};

class UiImage {
public:
    UiImage(SDL_Renderer* renderer, const Image& image);
    SDL_Texture* texture() const { return texture_.get(); }
    SDL_Rect bounds() const { return {0, 0, width_, height_}; }
    void draw(Sexy::Graphics& graphics, int x, int y) const;
    void drawRegion(Sexy::Graphics& graphics, const SDL_Rect& source, int x, int y,
        SDL_Color color = {255,255,255,255}) const;
private:
    std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)> texture_{nullptr, SDL_DestroyTexture};
    int width_, height_;
};

// Dynomite's image-button path (0x437670), using the existing button callbacks.
class AtlasButton : public Sexy::ButtonWidget {
public:
    AtlasButton(int id, Sexy::ButtonListener& listener, const UiImage& image,
        SDL_Rect normal, SDL_Rect over);
    void Draw(Sexy::Graphics* graphics) override;
    void setCrops(SDL_Rect normal, SDL_Rect over);
private:
    const UiImage& image_;
    SDL_Rect normal_, over_;
};

// Image-box button shared by the port's original-resource dialogs.
class DialogButton : public Sexy::ButtonWidget {
public:
    DialogButton(int id, Sexy::ButtonListener& listener, const UiImage& image, const SdlUiFont& font, std::string label);
    void Draw(Sexy::Graphics* graphics) override;
private:
    const UiImage& image_;
    const SdlUiFont& font_;
};

// Borrows a fixed widget list; widgets and listeners outlive the host.
// Callbacks must not mutate the list. Only left-pointer input is supported yet.
class WidgetHost {
public:
    void setAudio(AudioSink* audio) { audio_ = audio; }
    explicit WidgetHost(Uint32 windowId) : windowId_(windowId) {}
    void add(Sexy::Widget& widget) { widget.mHasFocus = focused_; widgets_.push_back(&widget); }
    void setFocused(bool focused);
    void handleEvent(const SDL_Event& event);
    void update();
    void draw(SDL_Renderer* renderer);
    int cursorKind() const { const auto* w = capture_ ? capture_ : over_; return w ? w->CursorKind() : 0; }
private:
    void position(int x, int y);
    void hover(Sexy::Widget* widget);
    Uint32 windowId_;
    bool focused_ = false;
    std::vector<Sexy::Widget*> widgets_;
    Sexy::Widget* over_ = nullptr;
    Sexy::Widget* capture_ = nullptr;
    AudioSink* audio_ = nullptr;
};
