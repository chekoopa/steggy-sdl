#include "text_renderer.h"

#include <limits>
#include <stdexcept>
#include <utility>

namespace {

void requireSdl(bool success, const char* operation)
{
    if (!success) {
        throw std::runtime_error(std::string(operation) + ": " + SDL_GetError());
    }
}

} // namespace

TextRenderer::TextRenderer(SDL_Renderer* renderer, const BitmapFont& font) : renderer_(renderer)
{
    for (const auto& layer : font.layers()) {
        const auto& image = layer.atlas;
        if (image.width > std::numeric_limits<int>::max() / 4) {
            throw std::runtime_error("Font atlas pitch exceeds the SDL limit");
        }
        std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)> texture(
            SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC,
                image.width, image.height), SDL_DestroyTexture);
        requireSdl(bool(texture), "Create font atlas texture");
        requireSdl(SDL_UpdateTexture(texture.get(), nullptr, image.pixels.data(), image.width * 4) == 0,
            "Upload font atlas");
        requireSdl(SDL_SetTextureBlendMode(texture.get(), SDL_BLENDMODE_BLEND) == 0,
            "Set font transparency");
        textures_.push_back(std::move(texture));
    }
}

void TextRenderer::draw(const TextLayout& layout, int x, int y, SDL_Color color) const
{
    for (const auto& texture : textures_) {
        requireSdl(SDL_SetTextureColorMod(texture.get(), color.r, color.g, color.b) == 0,
            "Set text color");
        requireSdl(SDL_SetTextureAlphaMod(texture.get(), color.a) == 0, "Set text opacity");
    }
    for (const auto& glyph : layout.glyphs) {
        SDL_Rect destination = glyph.destination;
        const auto destinationX = std::int64_t(destination.x) + x;
        const auto destinationY = std::int64_t(destination.y) + y;
        if (destinationX < std::numeric_limits<int>::min() || destinationX > std::numeric_limits<int>::max() ||
            destinationY < std::numeric_limits<int>::min() || destinationY > std::numeric_limits<int>::max()) {
            throw std::runtime_error("Text draw position exceeds integer range");
        }
        destination.x = static_cast<int>(destinationX);
        destination.y = static_cast<int>(destinationY);
        requireSdl(SDL_RenderCopy(renderer_, textures_.at(glyph.layer).get(), &glyph.source, &destination) == 0,
            "Draw font glyph");
    }
}
