#pragma once

#include "stomped_catalog.h"
#include "intro_menu_state.h"
#include "ui_bridge.h"

// Grid geometry and selection from 0x431A10 / 0x431710 / 0x431830.
class StompedPicker : public Sexy::Widget {
public:
    StompedPicker(SDL_Renderer* renderer, const StompedCatalog& catalog, IntroMenuState& state,
        const SdlUiFont& tiny, const SdlUiFont& emptyFont, std::string emptyLabel);
    void Draw(Sexy::Graphics* graphics) override;
    void MouseDown(int x, int y, int button, int clicks) override;
    void MouseWheel(int steps) override;
    int scrollOffset() const { return scroll_; }
private:
    const StompedCatalog& catalog_;
    IntroMenuState& state_;
    const SdlUiFont& tiny_;
    const SdlUiFont& emptyFont_;
    std::string emptyLabel_;
    std::vector<std::unique_ptr<UiImage>> thumbnails_;
    int scroll_ = 0;
};
