#include "options_dialog.h"
#include <algorithm>
#include <stdexcept>

namespace {
class DialogButton : public Sexy::ButtonWidget {
public:
    DialogButton(int id, Sexy::ButtonListener& listener, const UiImage& image, const SdlUiFont& font,
        std::string label) : Sexy::ButtonWidget(id,listener), image_(image), font_(font) { mLabel = std::move(label); }
    void Draw(Sexy::Graphics* graphics) override {
        auto& g = dynamic_cast<SdlUiGraphics&>(*graphics);
        const int offset = IsButtonDown() ? 1 : 0;
        g.drawImageBox(image_.texture(),image_.bounds(),{offset,offset,mWidth,mHeight});
        g.SetFont(&font_);
        g.SetColor(mDisabled ? SDL_Color{132,132,132,255} : SDL_Color{255,255,255,255});
        g.DrawString(mLabel,(mWidth-font_.StringWidth(mLabel))/2+offset,
            (mHeight+font_.GetAscent()-font_.GetAscent()/6-1)/2+offset);
    }
private:
    const UiImage& image_;
    const SdlUiFont& font_;
};
}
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
      custom_(unchecked_.texture(),checked_.texture(),checked_.bounds(),1,*this), host_(windowId)
{
    validateGameSettings(settings_);
    if (background_.bounds().w != 144 || background_.bounds().h != 144 || button_.bounds().w != 96 ||
        button_.bounds().h != 32 || track_.bounds().w != 96 || track_.bounds().h != 5 || thumb_.bounds().w != 14 ||
        thumb_.bounds().h != 15 || checked_.bounds().w != 20 || checked_.bounds().h != 20 ||
        unchecked_.bounds().w != 20 || unchecked_.bounds().h != 20) { throw std::runtime_error("Unsupported Options atlas"); }
    music_.SetValue(settings.musicVolume); sound_.SetValue(settings.soundVolume);
    fullscreen_.SetChecked(settings.fullscreen); custom_.SetChecked(settings.customCursors);
    host_.add(music_); host_.add(sound_); host_.add(fullscreen_); host_.add(custom_);
    for (const auto& spec : std::vector<std::pair<int,std::string>>{{2,properties.string("HIGH_SCORES")},
        {100,"Credits"},{101,"Check for Updates"},{2002,properties.string("DONE")}}) {
        auto button = std::make_unique<DialogButton>(spec.first,static_cast<Sexy::ButtonListener&>(*this),button_,bodyFont_,spec.second);
        button->mDisabled = spec.first != 2002;
        host_.add(*button); buttons_.push_back(std::move(button));
    }
    layout();
}
void OptionsDialog::layout()
{
    const int x = bounds_.x, y = bounds_.y;
    music_.Resize(x+152,y+68,188,32); sound_.Resize(x+152,y+100,188,32);
    fullscreen_.Resize(x+48,y+138,20,20); custom_.Resize(x+176,y+138,20,20);
    for (unsigned i = 0; i < buttons_.size(); ++i) { buttons_[i]->Resize(x+38,y+170+33*int(i),304,32); }
}
void OptionsDialog::handleEvent(const SDL_Event& event, bool focused)
{
    host_.setFocused(focused);
    if (!focused) { dragging_ = false; return; }
    if (close_) { return; }
    if (event.type == SDL_KEYDOWN && event.key.windowID == windowId_ && !event.key.repeat &&
        (event.key.keysym.sym == SDLK_ESCAPE || event.key.keysym.sym == SDLK_RETURN || event.key.keysym.sym == SDLK_KP_ENTER)) {
        cancelled_ = error_ && event.key.keysym.sym == SDLK_ESCAPE;
        close_ = true; return;
    }
    if (event.type == SDL_MOUSEBUTTONDOWN && event.button.windowID == windowId_ && event.button.button == SDL_BUTTON_LEFT) {
        const int x = event.button.x, y = event.button.y;
        bool control = music_.Contains(x,y) || sound_.Contains(x,y) || fullscreen_.Contains(x,y) || custom_.Contains(x,y);
        for (const auto& b : buttons_) { control |= b->Contains(x,y); }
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
void OptionsDialog::ButtonDepress(int id) { if (id == 2002) { close_ = true; } }
void OptionsDialog::SliderVal(int id, double value) { (id == 0 ? settings_.musicVolume : settings_.soundVolume) = value; }
void OptionsDialog::CheckboxChecked(int id, bool value) { (id == 0 ? settings_.fullscreen : settings_.customCursors) = value; }
void OptionsDialog::draw()
{
    SdlUiGraphics g(renderer_,bounds_.x,bounds_.y);
    g.drawImageBox(background_.texture(),background_.bounds(),{0,0,bounds_.w,bounds_.h});
    g.SetColor({255,255,255,255}); g.SetFont(&headerFont_);
    g.DrawString(properties_.string("OPTIONS"),(bounds_.w-headerFont_.StringWidth(properties_.string("OPTIONS")))/2,38+headerFont_.GetAscent());
    g.SetFont(&bodyFont_);
    g.DrawString(properties_.string("MUSIC"),48,88); g.DrawString(properties_.string("SOUND_FX"),48,120);
    g.DrawString(properties_.string("FULLSCREEN"),76,152); g.DrawString(properties_.string("CUSTOM_CURSORS"),204,152);
    host_.draw(renderer_);
    if (error_) { g.SetColor({255,120,120,255}); g.DrawString("Could not apply settings.",38,bounds_.h-12); }
}
