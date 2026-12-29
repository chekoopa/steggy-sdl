#include "confirmation_dialog.h"
#include <algorithm>
#include <stdexcept>

ConfirmationDialog::ConfirmationDialog(SDL_Renderer* renderer, Uint32 windowId, const ImageLoader& resources,
    const Properties& properties, std::string heading, std::string message, Buttons buttons)
    : renderer_(renderer), windowId_(windowId), background_(renderer,resources.load("images/dialog")),
      button_(renderer,resources.load("images/dbutton")), headerFont_(renderer,BitmapFont::load(resources,"data/whitefont.txt")),
      buttonFont_(renderer,BitmapFont::load(resources,"data/whitefontsmall.txt")),
      bodyFont_(BitmapFont::load(resources,"data/whitefontsmall.txt")), bodyText_(renderer,bodyFont_), heading_(std::move(heading)),
      yes_(2000,*this,button_,buttonFont_,properties.string("DIALOG_BUTTON_YES")),
      no_(3000,*this,button_,buttonFont_,properties.string("DIALOG_BUTTON_NO")), host_(windowId), buttons_(buttons)
{
    if (background_.bounds().w != 144 || background_.bounds().h != 144 || button_.bounds().w != 96 || button_.bounds().h != 32) {
        throw std::runtime_error("Unsupported confirmation dialog atlas");
    }
    // 0x418A00 measures at width 348, then places a 368-wide dialog.
    const auto measured = bodyFont_.layout(message,348-76-4);
    bounds_.h = 76+headerFont_.height()+10+measured.height+32+16;
    if (bounds_.h > 472) { throw std::runtime_error("Unsupported confirmation dialog height"); }
    bodyLayout_ = bodyFont_.layoutCentered(message,368-76-4);
    if (buttons_ == Buttons::Okay) { yes_.mLabel = properties.string("OK"); no_.mVisible = false; no_.mDisabled = true; }
    host_.add(yes_);
    if (buttons_ == Buttons::YesNo) { host_.add(no_); }
    layout();
}
void ConfirmationDialog::layout()
{
    const int y = bounds_.y+bounds_.h-38-32;
    yes_.Resize(bounds_.x+38,y,buttons_ == Buttons::Okay ? bounds_.w-76 : 142,32);
    no_.Resize(bounds_.x+38+142+8,y,142,32);
}
void ConfirmationDialog::ButtonDepress(int id) { result_ = id == 2000 ? Result::Yes : Result::No; }
void ConfirmationDialog::handleEvent(const SDL_Event& event, bool focused)
{
    host_.setFocused(focused);
    if (!focused) { dragging_ = false; return; }
    if (result_ != Result::Pending) { return; }
    if (buttons_ == Buttons::Okay && event.type == SDL_KEYDOWN && event.key.windowID == windowId_ && !event.key.repeat &&
        (event.key.keysym.sym == SDLK_RETURN || event.key.keysym.sym == SDLK_KP_ENTER)) { result_ = Result::Yes; return; }
    // Port navigation shortcut: Escape cancels. Enter never implicitly confirms the destructive action.
    if (event.type == SDL_KEYDOWN && event.key.windowID == windowId_ && !event.key.repeat && event.key.keysym.sym == SDLK_ESCAPE) {
        result_ = Result::No; return;
    }
    if (event.type == SDL_MOUSEBUTTONDOWN && event.button.windowID == windowId_ && event.button.button == SDL_BUTTON_LEFT) {
        const int x = event.button.x, y = event.button.y;
        if (!yes_.Contains(x,y) && !no_.Contains(x,y) && x >= bounds_.x && x < bounds_.x+bounds_.w &&
            y >= bounds_.y && y < bounds_.y+bounds_.h) { dragging_ = true; dragX_ = x; dragY_ = y; return; }
    }
    if (dragging_ && event.type == SDL_MOUSEMOTION && event.motion.windowID == windowId_) {
        bounds_.x = std::clamp(bounds_.x+event.motion.x-dragX_,-8,640-bounds_.w+8);
        bounds_.y = std::clamp(bounds_.y+event.motion.y-dragY_,-8,480-bounds_.h+8);
        dragX_ = event.motion.x; dragY_ = event.motion.y; layout(); return;
    }
    if (dragging_ && event.type == SDL_MOUSEBUTTONUP && event.button.windowID == windowId_ && event.button.button == SDL_BUTTON_LEFT) {
        dragging_ = false; return;
    }
    host_.handleEvent(event);
}
void ConfirmationDialog::draw()
{
    SdlUiGraphics g(renderer_,bounds_.x,bounds_.y);
    g.drawImageBox(background_.texture(),background_.bounds(),{0,0,bounds_.w,bounds_.h});
    g.SetColor({255,255,255,255}); g.SetFont(&headerFont_);
    g.DrawString(heading_,(bounds_.w-headerFont_.StringWidth(heading_))/2,38+headerFont_.GetAscent());
    bodyText_.draw(bodyLayout_,bounds_.x+40,bounds_.y+38+headerFont_.height()+10);
    host_.draw(renderer_);
}
