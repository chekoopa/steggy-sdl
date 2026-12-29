#include "save_game_dialog.h"

SaveGameDialog::SaveGameDialog(SDL_Renderer* r, Uint32 id, const ImageLoader& resources,
    const Properties& properties, std::array<SaveGameEntry,8> slots)
    : renderer_(r), windowId_(id), properties_(properties), slots_(std::move(slots)),
      background_(r,resources.load("images/dialog")), button_(r,resources.load("images/dbutton")),
      header_(r,BitmapFont::load(resources,"data/whitefont.txt")), body_(r,BitmapFont::load(resources,"data/whitefontsmall.txt")),
      tiny_(r,BitmapFont::load(resources,"data/tinyfont.txt")),
      save_(500,*this,button_,body_,properties.string("SAVE")), cancel_(501,*this,button_,body_,properties.string("DIALOG_BUTTON_CANCEL")),host_(id)
{
    for (unsigned i = 0; i < slots_.size(); ++i) {
        if (slots_[i].thumbnail) {
            auto opaque = *slots_[i].thumbnail;
            for (auto& pixel : opaque.pixels) { pixel |= 0xff000000u; }
            thumbs_[i] = std::make_unique<UiImage>(r,opaque);
        }
    }
    save_.Resize(306,383,96,32); cancel_.Resize(406,383,96,32); host_.add(save_); host_.add(cancel_);
}
void SaveGameDialog::ButtonDepress(int id)
{
    if (id == 501) { result_ = Result::Cancel; }
    else if (selected_ >= 0) { result_ = Result::Save; }
    else { noSelection_ = true; }
}
void SaveGameDialog::handleEvent(const SDL_Event& event, bool focused)
{
    host_.setFocused(focused);
    if (!focused || result_ != Result::Pending) { return; }
    if (event.type == SDL_KEYDOWN && event.key.windowID == windowId_ && !event.key.repeat) {
        if (event.key.keysym.sym == SDLK_ESCAPE) { result_ = Result::Cancel; return; }
        if (event.key.keysym.sym == SDLK_RETURN || event.key.keysym.sym == SDLK_KP_ENTER) { ButtonDepress(500); return; }
    }
    if (event.type == SDL_MOUSEBUTTONDOWN && event.button.windowID == windowId_ && event.button.button == SDL_BUTTON_LEFT) {
        const SDL_Point point{event.button.x,event.button.y};
        for (unsigned i = 0; i < 8; ++i) { const auto rect = slotBounds(i); if (SDL_PointInRect(&point,&rect)) { selected_ = int(i); noSelection_ = false; } }
    }
    host_.handleEvent(event);
}
void SaveGameDialog::draw()
{
    SdlUiGraphics g(renderer_,190,15); g.drawImageBox(background_.texture(),background_.bounds(),{0,0,428,450});
    const auto text = [&](const std::string& value, int x, int y, const SdlUiFont& font, SDL_Color color) {
        g.SetFont(&font); g.SetColor({0,0,0,255}); g.DrawString(value,x+2,y+2); g.SetColor(color); g.DrawString(value,x,y);
    };
    const auto title = properties_.string("SAVE_GAME");
    g.SetFont(&header_); g.SetColor({255,255,255,255});
    g.DrawString(title,(428-header_.StringWidth(title))/2,38+header_.GetAscent());
    text(noSelection_ ? "Select a save game slot first." : properties_.string("SAVE_INSTRUCTIONS1"),48,83,body_,{255,255,200,255});
    text(properties_.string("SAVE_INSTRUCTIONS2"),48,103,body_,{255,255,200,255});
    text(properties_.string("SAVE_INSTRUCTIONS3"),92,118,body_,{255,255,200,255});
    g.SetColor({0,0,0,160}); g.FillRect(52,142,323,268);
    for (unsigned i = 0; i < 8; ++i) {
        const int x = 64+int(i%4)*80, y = 162+int(i/4)*100;
        g.SetColor(selected_ == int(i) ? SDL_Color{255,255,255,255} : SDL_Color{128,128,100,128}); g.FillRect(x-2,y-2,64,64);
        g.SetColor({0,0,0,255}); g.FillRect(x,y,60,60); if (thumbs_[i]) { thumbs_[i]->draw(g,x,y); }
        const auto label = !slots_[i].occupied ? properties_.string("EMPTY") : slots_[i].error.empty() ? slots_[i].description : "Unreadable save";
        const auto mode = slots_[i].occupied ? slots_[i].mode : properties_.string("EMPTY");
        // 0x433FE0 uses legacy TinyFont top coordinates, with no text shadow.
        g.SetFont(&tiny_); g.SetColor({255,255,255,255});
        g.DrawString(mode,x+30-tiny_.StringWidth(mode)/2,y-12+tiny_.GetAscent());
        g.DrawString(label,x+30-tiny_.StringWidth(label)/2,y+65+tiny_.GetAscent());
    }
    host_.draw(renderer_);
}
