#include "credits_dialog.h"
#include <algorithm>
#include <stdexcept>

CreditsDialog::CreditsDialog(SDL_Renderer* renderer, Uint32 windowId, const ImageLoader& resources)
    : renderer_(renderer), windowId_(windowId), background_(renderer,resources.load("images/dialog")),
      button_(renderer,resources.load("images/dbutton")), headerFont_(renderer,BitmapFont::load(resources,"data/whitefont.txt")),
      bodyFont_(renderer,BitmapFont::load(resources,"data/whitefontsmall.txt")),
      done_(2022,*this,button_,bodyFont_,"DONE"), raptisoft_(0,*this), skaven_(1,*this), host_(windowId)
{
    if (background_.bounds().w != 144 || background_.bounds().h != 144 || button_.bounds().w != 96 || button_.bounds().h != 32) {
        throw std::runtime_error("Unsupported Credits dialog atlas");
    }
    raptisoft_.mLabel = "Raptisoft"; skaven_.mLabel = "Skaven";
    for (auto* link : {&raptisoft_,&skaven_}) {
        link->mFont = &bodyFont_; link->mColor = {200,255,200,255}; link->mOverColor = {0,255,0,255};
        host_.add(*link);
    }
    host_.add(done_); layout();
}
void CreditsDialog::layout()
{
    // Credits::Resize 0x42EAE0; footer follows the common Dialog layout.
    raptisoft_.Resize(bounds_.x+165,bounds_.y+85,100,20);
    skaven_.Resize(bounds_.x+158,bounds_.y+165,100,20);
    done_.Resize(bounds_.x+38,bounds_.y+bounds_.h-38-32,bounds_.w-76,32);
}
void CreditsDialog::ButtonDepress(int id)
{
    if (id == 2022) { close_ = true; }
    else { url_ = id == 0 ? "http://www.raptisoft.com" : "http://www.futurecrew.com/skaven"; }
}
void CreditsDialog::handleEvent(const SDL_Event& event, bool focused)
{
    host_.setFocused(focused);
    if (!focused) { dragging_ = false; return; }
    if (close_ || !url_.empty()) { return; }
    if (event.type == SDL_KEYDOWN && event.key.windowID == windowId_ && !event.key.repeat &&
        (event.key.keysym.sym == SDLK_ESCAPE || event.key.keysym.sym == SDLK_RETURN || event.key.keysym.sym == SDLK_KP_ENTER)) {
        close_ = true; return;
    }
    if (event.type == SDL_MOUSEBUTTONDOWN && event.button.windowID == windowId_ && event.button.button == SDL_BUTTON_LEFT) {
        const int x = event.button.x, y = event.button.y;
        if (!done_.Contains(x,y) && !raptisoft_.Contains(x,y) && !skaven_.Contains(x,y) &&
            x >= bounds_.x && x < bounds_.x+bounds_.w && y >= bounds_.y && y < bounds_.y+bounds_.h) {
            dragging_ = true; dragX_ = x; dragY_ = y; return;
        }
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
void CreditsDialog::draw()
{
    SdlUiGraphics g(renderer_,bounds_.x,bounds_.y);
    g.drawImageBox(background_.texture(),background_.bounds(),{0,0,bounds_.w,bounds_.h});
    g.SetColor({255,255,255,255}); g.SetFont(&headerFont_);
    g.DrawString("CREDITS",(bounds_.w-headerFont_.StringWidth("CREDITS"))/2,38+headerFont_.GetAscent());
    g.SetFont(&bodyFont_);
    // Credits::Draw 0x4302B0 uses fixed columns and baselines, not wrapped text.
    for (const auto& row : {std::pair{"Game Design:",100}, {"Programming:",120}, {"Art:",140},
        {"Music:",180}, {"Code Framework:",200}, {"Biz:",220}}) {
        g.SetColor({255,255,200,255}); g.DrawString(row.first,175-bodyFont_.StringWidth(row.first),row.second);
    }
    g.SetColor({255,255,255,255});
    g.DrawString("John Raptis",185,120); g.DrawString("John Raptis",185,140);
    g.DrawString("Jason Kapalka",185,160); g.DrawString("Brian Fiete",185,200); g.DrawString("John Vechy",185,220);
    host_.draw(renderer_);
}
