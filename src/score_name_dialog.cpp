#include "score_name_dialog.h"
#include <algorithm>
#include <cstring>
#include <stdexcept>

ScoreNameDialog::ScoreNameDialog(SDL_Renderer* renderer, Uint32 windowId, const ImageLoader& resources,
    const Properties& properties, std::string name, Purpose purpose, std::optional<Image> preview)
    : renderer_(renderer), windowId_(windowId), properties_(properties),
      background_(renderer,resources.load("images/dialog")), button_(renderer,resources.load("images/dbutton")),
      headerFont_(renderer,BitmapFont::load(resources,"data/whitefont.txt")),
      bodyFont_(renderer,BitmapFont::load(resources,"data/whitefontsmall.txt")),
      okay_(100,*this,button_,bodyFont_,properties.string(purpose == Purpose::SaveDescription ? "SAVE" : "OKAY")),
      cancel_(101,*this,button_,bodyFont_,properties.string("DIALOG_BUTTON_CANCEL")), host_(windowId),
      name_(std::move(name)), textWasActive_(SDL_IsTextInputActive() == SDL_TRUE)
{
    if (background_.bounds().w != 144 || background_.bounds().h != 144 || button_.bounds().w != 96 || button_.bounds().h != 32) {
        throw std::runtime_error("Unsupported score name dialog atlas");
    }
    description_ = purpose == Purpose::SaveDescription;
    if (description_) { bounds_ = {216,125,375,285}; editShift_ = 85; textLimit_ = 270; charLimit_ = 19; }
    if (preview) { preview_ = std::make_unique<UiImage>(renderer,*preview); }
    name_.resize(std::min(charLimit_,name_.size()));
    while (bodyFont_.StringWidth(name_) > textLimit_) { name_.pop_back(); }
    caret_ = name_.size(); // Original SetText selects the previous name.
    host_.add(okay_); host_.add(cancel_); layout(); SDL_StartTextInput();
}
ScoreNameDialog::~ScoreNameDialog() { if (!textWasActive_) { SDL_StopTextInput(); } }
void ScoreNameDialog::layout()
{
    okay_.Resize(bounds_.x+93,bounds_.y+128+editShift_,96,32); cancel_.Resize(bounds_.x+192,bounds_.y+128+editShift_,96,32);
    auto edit = editBounds(); SDL_SetTextInputRect(&edit);
}
void ScoreNameDialog::ButtonDepress(int id) { result_ = id == 100 ? Result::Okay : Result::Cancel; }
void ScoreNameDialog::eraseSelection()
{
    const auto first = std::min(caret_,anchor_), last = std::max(caret_,anchor_);
    name_.erase(first,last-first); caret_ = anchor_ = first;
}
void ScoreNameDialog::update() { host_.update(); if (focused_ && editing_) { blink_ = (blink_+1)%82; } }
void ScoreNameDialog::handleEvent(const SDL_Event& event, bool focused)
{
    focused_ = focused; host_.setFocused(focused);
    if (!focused) { dragging_ = false; return; }
    if (result_ != Result::Pending) { return; }
    if (event.type == SDL_KEYDOWN && event.key.windowID == windowId_) {
        const auto key = event.key.keysym.sym;
        if (!event.key.repeat && (key == SDLK_RETURN || key == SDLK_KP_ENTER || key == SDLK_ESCAPE)) {
            result_ = key == SDLK_ESCAPE ? Result::Cancel : Result::Okay; return;
        }
        if (!editing_) { return; }
        const auto mod = event.key.keysym.mod;
        if ((mod&KMOD_CTRL) && key == SDLK_a) { anchor_ = 0; caret_ = name_.size(); }
        else if (key == SDLK_BACKSPACE || key == SDLK_DELETE) {
            if (caret_ != anchor_) { eraseSelection(); }
            else if (key == SDLK_BACKSPACE && caret_) { name_.erase(--caret_,1); anchor_ = caret_; }
            else if (key == SDLK_DELETE && caret_ < name_.size()) { name_.erase(caret_,1); }
        } else if (key == SDLK_LEFT || key == SDLK_RIGHT || key == SDLK_HOME || key == SDLK_END) {
            if (key == SDLK_HOME) { caret_ = 0; }
            else if (key == SDLK_END) { caret_ = name_.size(); }
            else if (!(mod&KMOD_SHIFT) && caret_ != anchor_) { caret_ = key == SDLK_LEFT ? std::min(caret_,anchor_) : std::max(caret_,anchor_); }
            else if (key == SDLK_LEFT && caret_) { --caret_; }
            else if (key == SDLK_RIGHT && caret_ < name_.size()) { ++caret_; }
            if (!(mod&KMOD_SHIFT)) { anchor_ = caret_; }
        }
        resetCaret(); return;
    }
    if (event.type == SDL_TEXTINPUT && event.text.windowID == windowId_ && editing_) {
        for (const unsigned char ch : std::string(event.text.text)) {
            // The supplied bitmap font and the original default editor accept printable ASCII.
            if (ch < 32 || ch >= 127 || bodyFont_.StringWidth(std::string(1,char(ch))) <= 0) { continue; }
            eraseSelection(); name_.insert(caret_,1,char(ch)); ++caret_;
            if (name_.size() > charLimit_) { name_.resize(charLimit_); }
            while (bodyFont_.StringWidth(name_) > textLimit_) { name_.pop_back(); }
            caret_ = anchor_ = std::min(caret_,name_.size());
        }
        resetCaret(); return;
    }
    if (event.type == SDL_MOUSEBUTTONDOWN && event.button.windowID == windowId_ && event.button.button == SDL_BUTTON_LEFT) {
        const int x = event.button.x, y = event.button.y;
        auto edit = editBounds();
        const SDL_Point point{x,y};
        if (SDL_PointInRect(&point,&edit)) {
            editing_ = true;
            if (event.button.clicks >= 2) { anchor_ = 0; caret_ = name_.size(); }
            else {
                caret_ = 0;
                while (caret_ < name_.size() && bodyFont_.StringWidth(name_.substr(0,caret_+1)) < x-edit.x-4) { ++caret_; }
                anchor_ = caret_;
            }
            resetCaret(); return;
        }
        editing_ = false;
        if (!okay_.Contains(x,y) && !cancel_.Contains(x,y) && x >= bounds_.x && x < bounds_.x+bounds_.w &&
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
void ScoreNameDialog::draw()
{
    SdlUiGraphics g(renderer_,bounds_.x,bounds_.y);
    g.drawImageBox(background_.texture(),background_.bounds(),{0,0,bounds_.w,bounds_.h});
    g.SetColor({255,255,255,255}); g.SetFont(&headerFont_);
    const auto& title = properties_.string(description_ ? "GAME_DESCRIPTION" : "YOU_GOT_A_HIGH_SCORE");
    g.DrawString(title,(bounds_.w-headerFont_.StringWidth(title))/2,38+headerFont_.GetAscent());
    if (preview_) {
        g.SetFont(&bodyFont_); const auto mode = properties_.string("GETSAVENAMEDLG_STOMPED_PUZZLE");
        g.DrawString(mode,(375-bodyFont_.StringWidth(mode))/2,80); preview_->draw(g,157,90);
    }
    g.SetFont(&bodyFont_); const std::string label = error_ ? "Could not save. Try again." : properties_.string(description_ ? "ENTER_A_DESCRIPTION_FOR_YOUR_GAME" : "ENTER_YOUR_NAME");
    g.SetColor({0,0,0,255}); g.DrawString(label,50,92+editShift_);
    g.SetColor(error_ ? SDL_Color{255,120,120,255} : SDL_Color{255,255,255,255}); g.DrawString(label,48,90+editShift_);
    g.SetColor({0,0,0,128}); g.FillRect(46,97+editShift_,286,26);
    g.SetColor({240,240,255,255}); g.DrawString(name_,51,98+editShift_+(24-bodyFont_.height())/2+bodyFont_.GetAscent());
    if (focused_ && editing_) {
        const int first = bodyFont_.StringWidth(name_.substr(0,std::min(caret_,anchor_)));
        const int last = bodyFont_.StringWidth(name_.substr(0,std::max(caret_,anchor_)));
        if (first != last) {
            SdlUiGraphics selection(renderer_,bounds_.x,bounds_.y);
            selection.ClipRect(51+first,100+editShift_,last-first,bodyFont_.height());
            selection.SetColor({255,255,255,255}); selection.FillRect(51+first,100+editShift_,last-first,bodyFont_.height());
            selection.SetColor({0,0,0,255}); selection.SetFont(&bodyFont_); selection.DrawString(name_,51,100+editShift_+bodyFont_.GetAscent());
        } else if (blink_ < 41) { g.SetColor({255,255,255,255}); g.FillRect(51+first,100+editShift_,2,bodyFont_.height()); }
    }
    host_.draw(renderer_);
}
