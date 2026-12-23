#include "UiWidgets.h"

#include <stdexcept>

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
