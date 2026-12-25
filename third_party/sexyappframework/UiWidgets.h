#pragma once

// Selected ButtonWidget/HyperlinkWidget behavior from PopCap Framework.
// See README.md for provenance, supported subset and SDL adaptation changes.
#include <SDL.h>
#include <string>

namespace Sexy {

class Font {
public:
    virtual ~Font() = default;
    virtual int StringWidth(const std::string& text) const = 0;
    virtual int GetAscent() const = 0;
};

class Graphics {
public:
    virtual ~Graphics() = default;
    virtual void SetColor(SDL_Color color) = 0;
    virtual void SetFont(const Font* font) = 0;
    virtual void DrawString(const std::string& text, int x, int baseline) = 0;
    virtual void FillRect(int x, int y, int width, int height) = 0;
    virtual void DrawImage(SDL_Texture* texture, const SDL_Rect& source, int x, int y) = 0;
    virtual void ClipRect(int x, int y, int width, int height) = 0;
};

class ButtonListener {
public:
    virtual ~ButtonListener() = default;
    virtual void ButtonPress(int) {}
    virtual void ButtonPress(int id, int) { ButtonPress(id); }
    virtual void ButtonDepress(int) {}
    virtual void ButtonDownTick(int) {}
    virtual void ButtonMouseEnter(int) {}
    virtual void ButtonMouseLeave(int) {}
    virtual void ButtonMouseMove(int, int, int) {}
};

// Flat widget support. Parent/child containers, modal state and keyboard focus
// traversal are not included. The SDL host supplies hover, capture and focus.
class Widget {
public:
    virtual ~Widget() = default;
    int mX = 0, mY = 0, mWidth = 0, mHeight = 0;
    bool mVisible = true, mDisabled = false, mIsDown = false, mIsOver = false;
    bool mHasFocus = false;
    void Resize(int x, int y, int width, int height);
    bool Contains(int x, int y) const;
    virtual void Draw(Graphics* graphics) = 0;
    virtual void Update() {}
    virtual void MouseEnter() {}
    virtual void MouseLeave() {}
    virtual void MouseMove(int, int) {}
    virtual void MouseDown(int, int, int, int) {}
    virtual void MouseUp(int, int, int, int) {}
    virtual void MouseWheel(int) {}
    virtual int CursorKind() const { return 0; }
};

class ButtonWidget : public Widget {
public:
    ButtonWidget(int id, ButtonListener& listener) : mId(id), mButtonListener(listener) {}
    int mId;
    std::string mLabel;
    const Font* mFont = nullptr; // Borrowed; no implicit system font fallback.
    ButtonListener& mButtonListener;
    bool IsButtonDown() const;
    int CursorKind() const override { return 1; }
    void MouseEnter() override;
    void MouseLeave() override;
    void MouseMove(int x, int y) override;
    void MouseDown(int x, int y, int button, int clicks) override;
    void MouseUp(int x, int y, int button, int clicks) override;
    void Update() override;
};

// Adapted horizontal Slider/Checkbox from the same upstream framework revision.
class SliderListener {
public:
    virtual ~SliderListener() = default;
    virtual void SliderVal(int id, double value) = 0;
};
class Slider : public Widget {
public:
    Slider(SDL_Texture* track, SDL_Texture* thumb, SDL_Rect trackBounds, SDL_Rect thumbBounds,
        int id, SliderListener& listener);
    void SetValue(double value);
    double value() const { return value_; }
    void Draw(Graphics* graphics) override;
    void MouseDown(int x, int y, int button, int clicks) override;
    void MouseMove(int x, int y) override;
    void MouseUp(int x, int y, int button, int clicks) override;
    int CursorKind() const override;
private:
    SDL_Texture *track_, *thumb_;
    SDL_Rect trackBounds_, thumbBounds_;
    int id_, relX_ = 0, mouseX_ = -1;
    SliderListener& listener_;
    double value_ = 0;
};
class CheckboxListener {
public:
    virtual ~CheckboxListener() = default;
    virtual void CheckboxChecked(int id, bool checked) = 0;
};
class Checkbox : public Widget {
public:
    Checkbox(SDL_Texture* uncheckedImage, SDL_Texture* checkedImage, SDL_Rect bounds,
        int id, CheckboxListener& listener);
    void SetChecked(bool checked) { checked_ = checked; }
    bool checked() const { return checked_; }
    void Draw(Graphics* graphics) override;
    void MouseDown(int x, int y, int button, int clicks) override;
    int CursorKind() const override { return 1; }
private:
    SDL_Texture *unchecked_, *checkedImage_;
    SDL_Rect bounds_;
    int id_;
    CheckboxListener& listener_;
    bool checked_ = false;
};

class HyperlinkWidget : public ButtonWidget {
public:
    HyperlinkWidget(int id, ButtonListener& listener);
    SDL_Color mColor, mOverColor;
    int mUnderlineSize, mUnderlineOffset;
    void Draw(Graphics* graphics) override;
};

} // namespace Sexy
