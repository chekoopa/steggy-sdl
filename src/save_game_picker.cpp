#include "save_game_picker.h"
#include <algorithm>

SaveGamePicker::SaveGamePicker(SDL_Renderer* renderer, const SaveGameCatalog& catalog,
    IntroMenuState& state, const SdlUiFont& tiny, const SdlUiFont& emptyFont, std::string emptyLabel)
    : renderer_(renderer), catalog_(catalog), state_(state), tiny_(tiny), emptyFont_(emptyFont), emptyLabel_(std::move(emptyLabel))
{
    Resize(335,130,270,280); // Keep the port's pagination footer below the native 270px panel.
}
void SaveGamePicker::refresh()
{
    page_ = state_.saveGame() < 0 ? 0 : state_.saveGame()/9;
    thumbnails_.clear();
    for (const auto& entry : catalog_.entries) {
        if (entry.thumbnail) {
            auto opaque = *entry.thumbnail;
            // 0x435EE0 marks the native image as non-alpha; the high byte is ignored.
            for (auto& pixel : opaque.pixels) { pixel |= 0xff000000u; }
            thumbnails_.push_back(std::make_unique<UiImage>(renderer_,opaque));
        } else { thumbnails_.push_back(nullptr); }
    }
}
void SaveGamePicker::Draw(Sexy::Graphics* g)
{
    g->ClipRect(0,0,mWidth,mHeight);
    g->SetColor({0,0,0,128}); g->FillRect(0,0,mWidth,270);
    if (catalog_.entries.empty()) {
        g->SetFont(&emptyFont_); g->SetColor({255,255,255,255});
        g->DrawString(emptyLabel_,mWidth/2-emptyFont_.StringWidth(emptyLabel_)/2,135-emptyFont_.height()/2+emptyFont_.GetAscent());
    }
    g->SetFont(&tiny_);
    for (std::size_t i = 0; i < catalog_.entries.size(); ++i) {
        if (int(i)/9 != page_) { continue; }
        const auto& entry = catalog_.entries[i];
        const int x = 15+int(i%3)*90, y = 15+int(i%9/3)*90;
        const bool selected = state_.saveGame() == int(i);
        g->SetColor(selected ? SDL_Color{255,255,255,255} : SDL_Color{128,128,100,128});
        g->FillRect(x-2,y-2,64,64);
        if (thumbnails_[i]) { thumbnails_[i]->draw(*g,x,y); }
        else {
            g->SetColor({40,54,23,255}); g->FillRect(x,y,60,60);
            g->SetColor({255,255,255,255});
            const auto label = entry.source == SaveGameEntry::Source::Port ? "F5" : "?";
            g->DrawString(label,x+30-tiny_.StringWidth(label)/2,y+26+tiny_.GetAscent());
        }
        // Legacy font images keep their own white pixels; the frame color
        // above does not tint their glyphs.
        g->SetColor({255,255,255,255});
        const auto centered = [&](const std::string& text, int top) {
            g->DrawString(text,x+30-tiny_.StringWidth(text)/2,top+tiny_.GetAscent());
        };
        centered(entry.mode,y-10); centered(entry.description,y+63);
    }
    if (catalog_.entries.size() > 9) {
        g->SetColor({255,255,255,255});
        g->DrawString("< Prev     "+std::to_string(page_+1)+"/"+std::to_string((catalog_.entries.size()+8)/9)+"     Next >",24,278);
    }
}
void SaveGamePicker::MouseWheel(int delta)
{
    page_ = std::clamp(page_+(delta < 0 ? 1 : delta > 0 ? -1 : 0),0,std::max(0,int(catalog_.entries.size()+8)/9-1));
}
void SaveGamePicker::MouseDown(int x, int y, int button, int)
{
    if (button != 0) { return; }
    if (y >= 270) { MouseWheel(x < 135 ? 1 : -1); return; }
    if (x < 15 || y < 15) { return; }
    const int column = (x-15)/90, row = (y-15)/90;
    if (column > 2 || row > 2 || (x-15)%90 >= 60 || (y-15)%90 >= 60) { return; }
    state_.chooseSaveGame(std::size_t(page_*9+row*3+column));
}
