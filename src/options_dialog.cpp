#include "options_dialog.h"
#include <algorithm>
#include <stdexcept>

OptionsDialog::OptionsDialog(SDL_Renderer* renderer, Uint32 windowId, const ImageLoader& resources,
    const Properties& properties, GameSettings settings)
    : renderer_(renderer), windowId_(windowId), properties_(properties), settings_(settings),
      background_(renderer,resources.load("images/dialog")), button_(renderer,resources.load("images/dbutton")),
      track_(renderer,resources.load("images/slider")), thumb_(renderer,resources.load("images/thumb")),
      unchecked_(renderer,resources.load("images/checkbox(unchecked)")), checked_(renderer,resources.load("images/checkbox(checked)")),
      headerFont_(renderer,BitmapFont::load(resources,"data/whitefont.txt")),
      bodyFont_(renderer,BitmapFont::load(resources,"data/whitefontsmall.txt")),
      music_(track_.texture(),thumb_.texture(),track_.bounds(),thumb_.bounds(),0,*this),
      sound_(track_.texture(),thumb_.texture(),track_.bounds(),thumb_.bounds(),1,*this),
      fullscreen_(unchecked_.texture(),checked_.texture(),checked_.bounds(),0,*this),
      custom_(unchecked_.texture(),checked_.texture(),checked_.bounds(),1,*this),
      dangerShake_(unchecked_.texture(),checked_.texture(),checked_.bounds(),2,*this), host_(windowId)
{
    validateGameSettings(settings_);
    if (background_.bounds().w != 144 || background_.bounds().h != 144 || button_.bounds().w != 96 ||
        button_.bounds().h != 32 || track_.bounds().w != 96 || track_.bounds().h != 5 || thumb_.bounds().w != 14 ||
        thumb_.bounds().h != 15 || checked_.bounds().w != 20 || checked_.bounds().h != 20 ||
        unchecked_.bounds().w != 20 || unchecked_.bounds().h != 20) { throw std::runtime_error("Unsupported Options atlas"); }
    music_.SetValue(settings.musicVolume); sound_.SetValue(settings.soundVolume);
    fullscreen_.SetChecked(settings.fullscreen); custom_.SetChecked(settings.customCursors);
    dangerShake_.SetChecked(settings.dangerLineShake);
    host_.add(music_); host_.add(sound_); host_.add(fullscreen_); host_.add(custom_); host_.add(dangerShake_);
    for (const auto& spec : std::vector<std::pair<int,std::string>>{{2,properties.string("HIGH_SCORES")},
        {100,"Credits"},{101,"Extended Options"},{2002,properties.string("DONE")},{2003,"Back"}}) {
        auto button = std::make_unique<DialogButton>(spec.first,static_cast<Sexy::ButtonListener&>(*this),button_,bodyFont_,spec.second);
        host_.add(*button); buttons_.push_back(std::move(button));
    }
    layout();
}
void OptionsDialog::layout()
{
    const int x = bounds_.x, y = bounds_.y;
    music_.Resize(x+152,y+68,188,32); sound_.Resize(x+152,y+100,188,32);
    fullscreen_.Resize(x+48,y+138,20,20); custom_.Resize(x+176,y+138,20,20);
    music_.mVisible = sound_.mVisible = fullscreen_.mVisible = custom_.mVisible = !extended_;
    dangerShake_.mVisible = extended_; dangerShake_.Resize(x+48,y+100,20,20);
    for (unsigned i = 0; i < buttons_.size(); ++i) {
        const bool back = buttons_[i]->mId == 2003;
        buttons_[i]->mVisible = extended_ ? back : !back;
        buttons_[i]->Resize(x+38,y+170+33*int(back ? 3 : i),304,32);
    }
}
void OptionsDialog::update()
{
    if (pagePending_) {
        pagePending_ = false; extended_ = !extended_; suspendInput(); layout();
    }
    host_.update();
}
void OptionsDialog::handleEvent(const SDL_Event& event, bool focused)
{
    host_.setFocused(focused);
    if (!focused) { dragging_ = false; return; }
    if (close_ || credits_ || highScores_ || pagePending_) { return; }
    if (event.type == SDL_KEYDOWN && event.key.windowID == windowId_ && !event.key.repeat &&
        (event.key.keysym.sym == SDLK_ESCAPE || event.key.keysym.sym == SDLK_RETURN || event.key.keysym.sym == SDLK_KP_ENTER)) {
        if (extended_) { pagePending_ = true; suspendInput(); }
        else { cancelled_ = error_ && event.key.keysym.sym == SDLK_ESCAPE; close_ = true; }
        return;
    }
    if (event.type == SDL_MOUSEBUTTONDOWN && event.button.windowID == windowId_ && event.button.button == SDL_BUTTON_LEFT) {
        const int x = event.button.x, y = event.button.y;
        const auto contains = [&](const Sexy::Widget& widget) { return widget.mVisible && widget.Contains(x,y); };
        bool control = contains(music_) || contains(sound_) || contains(fullscreen_) || contains(custom_) || contains(dangerShake_);
        for (const auto& b : buttons_) { control |= contains(*b); }
        if (!control && x >= bounds_.x && x < bounds_.x+bounds_.w && y >= bounds_.y && y < bounds_.y+bounds_.h) {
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
void OptionsDialog::ButtonDepress(int id) {
    if (id == 101 || id == 2003) { pagePending_ = true; suspendInput(); }
    else if (id == 2002) { close_ = true; }
    else if (id == 100) { credits_ = true; }
    else if (id == 2) { highScores_ = true; }
}
void OptionsDialog::SliderVal(int id, double value) { (id == 0 ? settings_.musicVolume : settings_.soundVolume) = value; }
void OptionsDialog::CheckboxChecked(int id, bool value) {
    if (id == 0) { settings_.fullscreen = value; }
    else if (id == 1) { settings_.customCursors = value; }
    else { settings_.dangerLineShake = value; }
}
void OptionsDialog::draw()
{
    SdlUiGraphics g(renderer_,bounds_.x,bounds_.y);
    g.drawImageBox(background_.texture(),background_.bounds(),{0,0,bounds_.w,bounds_.h});
    g.SetColor({255,255,255,255}); g.SetFont(&headerFont_);
    const auto title = extended_ ? "Extended Options" : properties_.string("OPTIONS");
    g.DrawString(title,(bounds_.w-headerFont_.StringWidth(title))/2,38+headerFont_.GetAscent());
    g.SetFont(&bodyFont_);
    if (extended_) { g.DrawString("Danger line shake",76,114); }
    else {
        g.DrawString(properties_.string("MUSIC"),48,88); g.DrawString(properties_.string("SOUND_FX"),48,120);
        g.DrawString(properties_.string("FULLSCREEN"),76,152); g.DrawString(properties_.string("CUSTOM_CURSORS"),204,152);
    }
    host_.draw(renderer_);
    if (error_ && !extended_) { g.SetColor({255,120,120,255}); g.DrawString("Could not apply settings.",38,bounds_.h-12); }
}
