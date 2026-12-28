#include "ui_bridge.h"

#include <stdexcept>
#include <utility>
#include <limits>
#include <algorithm>
#include <cmath>

SdlUiGraphics::SdlUiGraphics(SDL_Renderer* renderer, int x, int y)
    : renderer_(renderer), x_(x), y_(y), hadClip_(SDL_RenderIsClipEnabled(renderer) == SDL_TRUE)
{
    SDL_RenderGetClipRect(renderer, &originalClip_);
}

SdlUiGraphics::~SdlUiGraphics()
{
    if (clipChanged_) { SDL_RenderSetClipRect(renderer_, hadClip_ ? &originalClip_ : nullptr); }
}

void SdlUiGraphics::ClipRect(int x, int y, int width, int height)
{
    SDL_Rect clip{x_ + x, y_ + y, width, height};
    if (SDL_RenderIsClipEnabled(renderer_)) {
        SDL_Rect current{};
        SDL_RenderGetClipRect(renderer_, &current);
        SDL_IntersectRect(&current, &clip, &clip);
    }
    if (SDL_RenderSetClipRect(renderer_, &clip) != 0) {
        throw std::runtime_error(std::string("UI ClipRect: ") + SDL_GetError());
    }
    clipChanged_ = true;
}

SdlUiFont::SdlUiFont(SDL_Renderer* renderer, BitmapFont font, int legacyAdvanceAdjustment)
    : font_(std::move(font)), renderer_(renderer, font_), legacyAdvanceAdjustment_(legacyAdvanceAdjustment) {}

TextLayout SdlUiFont::layout(const std::string& text) const
{
    if (legacyAdvanceAdjustment_ == 0) { return font_.layout(text); }
    // Older strip fonts adjust glyph advances (0x436650), but not the separate space width.
    TextLayout result;
    std::int64_t pen = 0;
    const auto checked = [](std::int64_t value) {
        if (value < std::numeric_limits<int>::min() || value > std::numeric_limits<int>::max()) {
            throw std::runtime_error("Legacy font position exceeds integer range");
        }
        return int(value);
    };
    for (const unsigned char character : text) {
        if (character == ' ') { pen += font_.charAdvance(' '); continue; }
        if (character == 0) { break; }
        if (character > 127) { continue; }
        auto glyphs = font_.layout(std::string(1, char(character)));
        if (glyphs.glyphs.empty()) { continue; }
        for (auto glyph : glyphs.glyphs) {
            glyph.destination.x = checked(pen + glyph.destination.x);
            result.glyphs.push_back(glyph);
        }
        pen += glyphs.width + std::int64_t(legacyAdvanceAdjustment_);
    }
    result.width = checked(pen);
    result.height = text.empty() ? 0 : font_.height();
    result.lines = text.empty() ? 0 : 1;
    return result;
}

int SdlUiFont::StringWidth(const std::string& text) const
{
    return layout(text).width;
}

void SdlUiFont::draw(const std::string& text, int x, int baseline, SDL_Color color) const
{
    renderer_.draw(layout(text), x, baseline - GetAscent(), color);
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
void SdlUiGraphics::fillPolygon(const std::vector<SDL_Point>& points, SDL_Color color)
{
    if (points.size() < 3) { return; }
    int width = 0, height = 0;
    if (SDL_GetRendererOutputSize(renderer_,&width,&height) != 0) { throw std::runtime_error(SDL_GetError()); }
    int logicalWidth = 0, logicalHeight = 0;
    SDL_RenderGetLogicalSize(renderer_,&logicalWidth,&logicalHeight);
    if (logicalWidth && logicalHeight) { width = logicalWidth; height = logicalHeight; }
    SDL_Rect clip{0,0,width,height};
    if (SDL_RenderIsClipEnabled(renderer_)) {
        SDL_Rect current{}; SDL_RenderGetClipRect(renderer_,&current);
        SDL_IntersectRect(&clip,&current,&clip);
    }
    if (SDL_SetRenderDrawColor(renderer_,color.r,color.g,color.b,color.a) != 0 ||
        SDL_SetRenderDrawBlendMode(renderer_,SDL_BLENDMODE_BLEND) != 0) { throw std::runtime_error(SDL_GetError()); }
    // Even/odd scan conversion handles concave and reflected outlines without
    // overlapping alpha at the internal edges of a triangulated strip.
    std::vector<double> crossings;
    crossings.reserve(points.size());
    for (int y = clip.y; y < clip.y+clip.h; ++y) {
        crossings.clear();
        const double scan = y+0.5-y_;
        for (std::size_t i = 0, j = points.size()-1; i < points.size(); j = i++) {
            const auto a = points[j], b = points[i];
            if ((a.y <= scan && b.y > scan) || (b.y <= scan && a.y > scan)) {
                crossings.push_back(a.x+(scan-a.y)*(double(b.x)-a.x)/(double(b.y)-a.y)+x_);
            }
        }
        std::sort(crossings.begin(),crossings.end());
        for (std::size_t i = 0; i+1 < crossings.size(); i += 2) {
            const int left = int(std::ceil(std::max(double(clip.x),crossings[i])-0.5));
            const int right = int(std::ceil(std::min(double(clip.x+clip.w),crossings[i+1])-0.5))-1;
            if (right >= left && SDL_RenderDrawLine(renderer_,left,y,right,y) != 0) { throw std::runtime_error(SDL_GetError()); }
        }
    }
}

void SdlUiGraphics::DrawImage(SDL_Texture* texture, const SDL_Rect& source, int x, int y)
{
    drawImageStretched(texture,source,x,y,source.w,source.h);
}
void SdlUiGraphics::drawImageStretched(SDL_Texture* texture, const SDL_Rect& source, int x, int y, int width, int height)
{
    const SDL_Rect destination{x_ + x, y_ + y, width, height};
    if (SDL_RenderCopy(renderer_, texture, &source, &destination) != 0) {
        throw std::runtime_error(std::string("UI DrawImage: ") + SDL_GetError());
    }
}

UiImage::UiImage(SDL_Renderer* renderer, const Image& image)
    : width_(image.width), height_(image.height)
{
    if (width_ <= 0 || height_ <= 0 || width_ > std::numeric_limits<int>::max() / 4 ||
        image.pixels.size() != std::size_t(width_) * std::size_t(height_)) {
        throw std::runtime_error("Invalid UI image dimensions");
    }
    texture_.reset(SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888,
        SDL_TEXTUREACCESS_STATIC, width_, height_));
    if (!texture_ || SDL_UpdateTexture(texture_.get(), nullptr, image.pixels.data(), width_ * 4) != 0 ||
        SDL_SetTextureBlendMode(texture_.get(), SDL_BLENDMODE_BLEND) != 0) {
        throw std::runtime_error(std::string("UI image upload: ") + SDL_GetError());
    }
}

void UiImage::draw(Sexy::Graphics& graphics, int x, int y) const
{
    graphics.DrawImage(texture(), bounds(), x, y);
}

void UiImage::drawRegion(Sexy::Graphics& graphics, const SDL_Rect& source, int x, int y,
    SDL_Color color) const
{
    if (SDL_SetTextureColorMod(texture(), color.r, color.g, color.b) != 0 ||
        SDL_SetTextureAlphaMod(texture(), color.a) != 0) {
        throw std::runtime_error(std::string("UI image color: ") + SDL_GetError());
    }
    graphics.DrawImage(texture(), source, x, y);
    SDL_SetTextureColorMod(texture(), 255, 255, 255);
    SDL_SetTextureAlphaMod(texture(), 255);
}

AtlasButton::AtlasButton(int id, Sexy::ButtonListener& listener, const UiImage& image,
    SDL_Rect normal, SDL_Rect over)
    : ButtonWidget(id, listener), image_(image), normal_(normal), over_(over)
{
    setCrops(normal, over);
}

void AtlasButton::setCrops(SDL_Rect normal, SDL_Rect over)
{
    const auto bounds = image_.bounds();
    for (const auto& rectangle : {normal, over}) {
        if (rectangle.x < 0 || rectangle.y < 0 || rectangle.w <= 0 || rectangle.h <= 0 ||
            rectangle.w > bounds.w || rectangle.h > bounds.h ||
            rectangle.x > bounds.w - rectangle.w || rectangle.y > bounds.h - rectangle.h) {
            throw std::runtime_error("Button crop is outside its atlas");
        }
    }
    normal_ = normal;
    over_ = over;
}

void AtlasButton::Draw(Sexy::Graphics* graphics)
{
    const bool down = IsButtonDown();
    const auto& source = (mIsOver || mIsDown) && !mDisabled ? over_ : normal_;
    // The EXE shifts the pressed image by one pixel on both axes.
    graphics->DrawImage(image_.texture(), source, down ? 1 : 0, down ? 1 : 0);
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
    if (event.type == SDL_MOUSEWHEEL && event.wheel.windowID == windowId_ && over_) {
        const int steps = std::clamp(event.wheel.y, -100, 100);
        over_->MouseWheel(event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -steps : steps);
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
                if (audio_ && recipient == over_ && dynamic_cast<Sexy::ButtonWidget*>(recipient)) { audio_->sound("click"); }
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

void SdlUiGraphics::drawImageBox(SDL_Texture* texture, const SDL_Rect& src, const SDL_Rect& dst)
{
    const int cw = src.w/3, ch = src.h/3;
    if (cw < 1 || ch < 1 || dst.w < 2*cw || dst.h < 2*ch) { throw std::invalid_argument("Unsupported image box geometry"); }
    const int widths[] = {cw,dst.w-2*cw,cw}, heights[] = {ch,dst.h-2*ch,ch};
    const int middleW = src.w-2*cw, middleH = src.h-2*ch;
    int top = dst.y;
    for (int row = 0; row < 3; ++row) {
        int left = dst.x;
        const int sy = src.y+(row == 0 ? 0 : row == 1 ? ch : src.h-ch);
        const int tileH = row == 1 ? middleH : ch;
        for (int col = 0; col < 3; ++col) {
            const int sx = src.x+(col == 0 ? 0 : col == 1 ? cw : src.w-cw);
            const int tileW = col == 1 ? middleW : cw;
            for (int y = 0; y < heights[row]; y += tileH) {
                for (int x = 0; x < widths[col]; x += tileW) {
                    DrawImage(texture,{sx,sy,std::min(tileW,widths[col]-x),std::min(tileH,heights[row]-y)},left+x,top+y);
                }
            }
            left += widths[col];
        }
        top += heights[row];
    }
}

DialogButton::DialogButton(int id, Sexy::ButtonListener& listener, const UiImage& image, const SdlUiFont& font,
    std::string label) : Sexy::ButtonWidget(id,listener), image_(image), font_(font) { mLabel = std::move(label); }
void DialogButton::Draw(Sexy::Graphics* graphics)
{
    auto& g = dynamic_cast<SdlUiGraphics&>(*graphics);
    const int offset = IsButtonDown() ? 1 : 0;
    g.drawImageBox(image_.texture(),image_.bounds(),{offset,offset,mWidth,mHeight});
    g.SetFont(&font_);
    g.SetColor(mDisabled ? SDL_Color{132,132,132,255} : SDL_Color{255,255,255,255});
    g.DrawString(mLabel,(mWidth-font_.StringWidth(mLabel))/2+offset,
        (mHeight+font_.GetAscent()-font_.GetAscent()/6-1)/2+offset);
}
