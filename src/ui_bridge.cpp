#include "ui_bridge.h"

#include <stdexcept>
#include <utility>

SdlUiFont::SdlUiFont(SDL_Renderer* renderer, BitmapFont font)
    : font_(std::move(font)), renderer_(renderer, font_) {}

int SdlUiFont::StringWidth(const std::string& text) const
{
    return font_.layout(text).width;
}

void SdlUiFont::draw(const std::string& text, int x, int baseline, SDL_Color color) const
{
    renderer_.draw(font_.layout(text), x, baseline - GetAscent(), color);
}

void SdlUiGraphics::SetFont(const Sexy::Font* font)
{
    font_ = dynamic_cast<const SdlUiFont*>(font);
    if (!font_) {
        throw std::runtime_error("SDL UI graphics requires an SDL bitmap font");
    }
}

void SdlUiGraphics::DrawString(const std::string& text, int x, int baseline)
{
    if (!font_) {
        throw std::runtime_error("UI DrawString called before SetFont");
    }
    font_->draw(text, x_ + x, y_ + baseline, color_);
}

void SdlUiGraphics::FillRect(int x, int y, int width, int height)
{
    const SDL_Rect rectangle{x_ + x, y_ + y, width, height};
    if (SDL_SetRenderDrawColor(renderer_, color_.r, color_.g, color_.b, color_.a) != 0 ||
        SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND) != 0 ||
        SDL_RenderFillRect(renderer_, &rectangle) != 0) {
        throw std::runtime_error(std::string("UI FillRect: ") + SDL_GetError());
    }
}

void WidgetHost::hover(Sexy::Widget* widget)
{
    if (over_ == widget) {
        return;
    }
    if (over_) {
        over_->mIsOver = false;
        over_->MouseLeave();
    }
    over_ = widget;
    if (over_) {
        over_->mIsOver = true;
        over_->MouseEnter();
    }
}

void WidgetHost::setFocused(bool focused)
{
    focused_ = focused;
    for (auto* widget : widgets_) {
        widget->mHasFocus = focused;
    }
    if (!focused) {
        hover(nullptr);
        if (capture_) {
            capture_->mIsDown = false;
            capture_ = nullptr;
        }
    }
}

void WidgetHost::position(int x, int y)
{
    Sexy::Widget* hit = nullptr;
    for (auto it = widgets_.rbegin(); it != widgets_.rend(); ++it) {
        if ((*it)->mVisible && !(*it)->mDisabled && (*it)->Contains(x, y)) {
            hit = *it;
            break;
        }
    }
    hover(hit);
}

void WidgetHost::handleEvent(const SDL_Event& event)
{
    if (event.type == SDL_WINDOWEVENT && event.window.windowID == windowId_ &&
        event.window.event == SDL_WINDOWEVENT_LEAVE) {
        hover(nullptr);
    }
    if (!focused_) {
        return;
    }
    if (event.type == SDL_MOUSEMOTION && event.motion.windowID == windowId_) {
        position(event.motion.x, event.motion.y);
        auto* recipient = capture_ ? capture_ : over_;
        if (recipient) {
            recipient->MouseMove(event.motion.x - recipient->mX, event.motion.y - recipient->mY);
        }
    } else if ((event.type == SDL_MOUSEBUTTONDOWN || event.type == SDL_MOUSEBUTTONUP) &&
        event.button.windowID == windowId_ && event.button.button == SDL_BUTTON_LEFT) {
        position(event.button.x, event.button.y);
        if (event.type == SDL_MOUSEBUTTONDOWN && !capture_ && over_) {
            capture_ = over_;
            capture_->mIsDown = true;
            capture_->MouseDown(event.button.x - capture_->mX, event.button.y - capture_->mY,
                0, event.button.clicks);
        } else if (event.type == SDL_MOUSEBUTTONUP && capture_) {
            auto* recipient = capture_;
            capture_ = nullptr;
            recipient->mIsDown = false;
            if (recipient->mVisible && !recipient->mDisabled) {
                recipient->MouseUp(event.button.x - recipient->mX, event.button.y - recipient->mY,
                    0, event.button.clicks);
            }
        }
    }
}

void WidgetHost::update()
{
    if (over_ && (!over_->mVisible || over_->mDisabled)) {
        hover(nullptr);
    }
    if (capture_ && (!capture_->mVisible || capture_->mDisabled)) {
        capture_->mIsDown = false;
        capture_ = nullptr;
    }
    for (auto* widget : widgets_) {
        if (widget->mVisible && !widget->mDisabled) {
            widget->Update();
        }
    }
}

void WidgetHost::draw(SDL_Renderer* renderer)
{
    for (auto* widget : widgets_) {
        if (widget->mVisible) {
            SdlUiGraphics graphics(renderer, widget->mX, widget->mY);
            widget->Draw(&graphics);
        }
    }
}
