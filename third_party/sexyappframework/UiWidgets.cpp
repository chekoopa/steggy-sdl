#include "UiWidgets.h"

#include <stdexcept>
#include <algorithm>
#include <cmath>

using namespace Sexy;

void Widget::Resize(int x, int y, int width, int height)
{
    mX = x;
    mY = y;
    mWidth = width;
    mHeight = height;
}

bool Widget::Contains(int x, int y) const
{
    return x >= mX && y >= mY && x - mX < mWidth && y - mY < mHeight;
}

bool ButtonWidget::IsButtonDown() const
{
    return mIsDown && mIsOver && !mDisabled;
}

void ButtonWidget::MouseEnter()
{
    Widget::MouseEnter();
    mButtonListener.ButtonMouseEnter(mId);
}

void ButtonWidget::MouseLeave()
{
    Widget::MouseLeave();
    mButtonListener.ButtonMouseLeave(mId);
}

void ButtonWidget::MouseMove(int x, int y)
{
    Widget::MouseMove(x, y);
    mButtonListener.ButtonMouseMove(mId, x, y);
}

void ButtonWidget::MouseDown(int x, int y, int button, int clicks)
{
    Widget::MouseDown(x, y, button, clicks);
    mButtonListener.ButtonPress(mId, clicks);
}

void ButtonWidget::MouseUp(int x, int y, int button, int clicks)
{
    Widget::MouseUp(x, y, button, clicks);
    if (mIsOver && mHasFocus) {
        mButtonListener.ButtonDepress(mId);
    }
}

void ButtonWidget::Update()
{
    Widget::Update();
    if (mIsDown && mIsOver) {
        mButtonListener.ButtonDownTick(mId);
    }
}

HyperlinkWidget::HyperlinkWidget(int id, ButtonListener& listener)
    : ButtonWidget(id, listener), mColor{255, 255, 255, 255},
      mOverColor{255, 255, 255, 255}, mUnderlineSize(1), mUnderlineOffset(3)
{
}

void HyperlinkWidget::Draw(Graphics* g)
{
    if (!mFont) {
        throw std::runtime_error("HyperlinkWidget requires an explicit font");
    }
    const int fontX = (mWidth - mFont->StringWidth(mLabel)) / 2;
    const int fontY = (mHeight + mFont->GetAscent()) / 2 - 1;
    g->SetColor(mIsOver ? mOverColor : mColor);
    g->SetFont(mFont);
    g->DrawString(mLabel, fontX, fontY);
    for (int i = 0; i < mUnderlineSize; ++i) {
        g->FillRect(fontX, fontY + mUnderlineOffset + i, mFont->StringWidth(mLabel), 1);
    }
}

Slider::Slider(SDL_Texture* track, SDL_Texture* thumb, SDL_Rect trackBounds, SDL_Rect thumbBounds,
    int id, SliderListener& listener)
    : track_(track), thumb_(thumb), trackBounds_(trackBounds), thumbBounds_(thumbBounds), id_(id), listener_(listener) {}
void Slider::SetValue(double value)
{
    if (!std::isfinite(value)) { throw std::invalid_argument("Non-finite slider value"); }
    value_ = std::clamp(value,0.0,1.0);
}
void Slider::Draw(Graphics* g)
{
    const int cap = trackBounds_.w/3, y = (mHeight-trackBounds_.h)/2;
    if (cap <= 0 || mWidth < 2*cap || mWidth <= thumbBounds_.w) { throw std::runtime_error("Unsupported slider geometry"); }
    g->DrawImage(track_,{0,0,cap,trackBounds_.h},0,y);
    for (int x = cap; x < mWidth-cap; x += cap) {
        g->DrawImage(track_,{cap,0,std::min(cap,mWidth-cap-x),trackBounds_.h},x,y);
    }
    g->DrawImage(track_,{2*cap,0,cap,trackBounds_.h},mWidth-cap,y);
    g->DrawImage(thumb_,thumbBounds_,int(value_*(mWidth-thumbBounds_.w)),(mHeight-thumbBounds_.h)/2);
}
void Slider::MouseDown(int x, int, int, int)
{
    mouseX_ = x;
    const int thumbX = int(value_*(mWidth-thumbBounds_.w));
    if (x >= thumbX && x < thumbX+thumbBounds_.w) { relX_ = x-thumbX; }
    else { relX_ = -1; SetValue(double(x)/mWidth); }
}
void Slider::MouseMove(int x, int)
{
    mouseX_ = x;
    if (mIsDown && relX_ >= 0) {
        const auto previous = value_;
        SetValue(double(x-relX_)/(mWidth-thumbBounds_.w));
        if (value_ != previous) { listener_.SliderVal(id_,value_); }
    }
}
void Slider::MouseUp(int, int, int, int)
{
    relX_ = -1;
    listener_.SliderVal(id_,value_);
}
int Slider::CursorKind() const
{
    const int thumbX = int(value_*(mWidth-thumbBounds_.w));
    return (mIsDown && relX_ >= 0) || (mIsOver && mouseX_ >= thumbX && mouseX_ < thumbX+thumbBounds_.w) ? 2 : 0;
}
Checkbox::Checkbox(SDL_Texture* uncheckedImage, SDL_Texture* checkedImage, SDL_Rect bounds,
    int id, CheckboxListener& listener)
    : unchecked_(uncheckedImage), checkedImage_(checkedImage), bounds_(bounds), id_(id), listener_(listener) {}
void Checkbox::Draw(Graphics* g) { g->DrawImage(checked_ ? checkedImage_ : unchecked_,bounds_,0,0); }
void Checkbox::MouseDown(int, int, int, int)
{
    checked_ = !checked_;
    listener_.CheckboxChecked(id_,checked_);
}
