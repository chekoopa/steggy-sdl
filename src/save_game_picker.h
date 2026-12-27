#pragma once
#include "save_game_catalog.h"
#include "intro_menu_state.h"
#include "ui_bridge.h"

// 0x423F50/0x425790, three columns of 60x60 thumbnails on a 90-pixel grid.
class SaveGamePicker : public Sexy::Widget {
public:
    SaveGamePicker(SDL_Renderer* renderer, const SaveGameCatalog& catalog,
        IntroMenuState& state, const SdlUiFont& tiny, const SdlUiFont& emptyFont, std::string emptyLabel);
    void refresh();
    void Draw(Sexy::Graphics* graphics) override;
    void MouseDown(int x, int y, int button, int clicks) override;
    void MouseWheel(int delta) override;
private:
    SDL_Renderer* renderer_;
    const SaveGameCatalog& catalog_;
    IntroMenuState& state_;
    const SdlUiFont& tiny_;
    const SdlUiFont& emptyFont_;
    std::string emptyLabel_;
    std::vector<std::unique_ptr<UiImage>> thumbnails_;
    int page_ = 0;
};
