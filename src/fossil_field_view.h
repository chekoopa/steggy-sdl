#pragma once
#include "fossil_fragment.h"
#include "ui_bridge.h"

// Verified first-round field layer only: 0x417760 common grid, followed by
// 0x409DF0 selected fragment. No actors, clocks, input, Museum or full game UI.
// All coordinates are field-local; a game host supplies its +150 translation.
class FossilFieldView {
public:
    FossilFieldView(SDL_Renderer* renderer, const ImageLoader& resources, const FossilRoundConfig& config);
    void draw(const FossilField& field, int translationX = 0, int translationY = 0) const;
private:
    SDL_Renderer* renderer_;
    FossilRoundConfig config_;
    FossilFragmentImages fragment_;
    UiImage background_, eggs_, dynamites_, sparks_, bonuses_, selected_;
};
