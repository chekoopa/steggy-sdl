#pragma once

#include "image_loader.h"
#include <SDL.h>

#include <array>
#include <string_view>

struct FontGlyph {
    SDL_Rect source{};
    SDL_Point offset{};
    int advance = 0;
};

struct FontLayer {
    std::string name;
    Image atlas;
    std::array<FontGlyph, 256> glyphs{};
    std::map<std::uint16_t, int> kerning;
    SDL_Point offset{};
    int ascent = 0;
    int spacing = 0;
    int height = 0;
    int lineSpacingOffset = 0;
};

struct GlyphPlacement {
    std::size_t layer = 0;
    SDL_Rect source{};
    SDL_Rect destination{};
    std::size_t line = 0;
};

struct TextLayout {
    std::vector<GlyphPlacement> glyphs;
    int width = 0;
    int height = 0;
    int lines = 0;
    std::vector<int> lineWidths;
};

class BitmapFont {
public:
    static BitmapFont load(const ImageLoader& resources, const std::string& descriptor);

    int ascent() const { return ascent_; }
    int height() const { return height_; }
    int lineSpacing() const { return lineSpacing_; }
    int charAdvance(unsigned char character, unsigned char previous = 0) const;
    // Positions are relative to the text box top. Its first baseline is ascent().
    TextLayout layout(std::string_view text, int wrapWidth = 0) const;
    TextLayout layoutCentered(std::string_view text, int wrapWidth) const;
    const std::vector<FontLayer>& layers() const { return layers_; }

private:
    std::vector<FontLayer> layers_;
    std::array<unsigned char, 256> charMap_{};
    int ascent_ = 0;
    int height_ = 0;
    int lineSpacing_ = 0;
};
