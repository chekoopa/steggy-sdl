#pragma once

#include "bitmap_font.h"
#include <memory>

class TextRenderer {
public:
    TextRenderer(SDL_Renderer* renderer, const BitmapFont& font);
    void draw(const TextLayout& layout, int x, int y, SDL_Color color = {255, 255, 255, 255}) const;

private:
    SDL_Renderer* renderer_;
    std::vector<std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)>> textures_;
};
