#include "title_preview.h"
#include "properties.h"

#include <limits>
#include <stdexcept>

namespace {
using Texture = std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)>;
Texture upload(SDL_Renderer* renderer, const Image& image)
{
    if (image.width > std::numeric_limits<int>::max() / 4) {
        throw std::runtime_error("Title texture pitch exceeds SDL limit");
    }
    Texture result(SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888,
        SDL_TEXTUREACCESS_STATIC, image.width, image.height), SDL_DestroyTexture);
    if (!result || SDL_UpdateTexture(result.get(), nullptr, image.pixels.data(), image.width * 4) != 0 ||
        SDL_SetTextureBlendMode(result.get(), SDL_BLENDMODE_BLEND) != 0) {
        throw std::runtime_error(std::string("Title texture upload: ") + SDL_GetError());
    }
    return result;
}
} // namespace

TitlePreview::TitlePreview(SDL_Renderer* renderer, Uint32 windowId, const ImageLoader& resources,
    const std::string& propertiesFile)
    : renderer_(renderer), font_(renderer, BitmapFont::load(resources, "data/whitefont.txt")),
      quit_(2, *this), host_(windowId)
{
    const auto title = resources.load("images/title");
    if (title.width != 640 || title.height != 480) {
        throw std::runtime_error("Title preview requires the original 640x480 title image");
    }
    title_ = upload(renderer, title);
    const auto bar = resources.load("images/greenbar");
    greenbar_ = upload(renderer, bar);
    barWidth_ = bar.width;
    barHeight_ = bar.height;
    const auto properties = Properties::parse(resources.readText(propertiesFile));
    quit_.mLabel = properties.string("CLICK_HERE_TO_QUIT");
    quit_.mFont = &font_;
    quit_.mColor = {255, 255, 0, 255};
    const int width = font_.StringWidth(quit_.mLabel);
    // Title Resize, 0x4389F0. Button id and font from 0x438B20.
    quit_.Resize((640 - width) / 2, 438, width, 24);
    host_.add(quit_);
}

void TitlePreview::handleEvent(const SDL_Event& event, bool focused)
{
    host_.setFocused(focused);
    host_.handleEvent(event);
}

void TitlePreview::ButtonDepress(int id)
{
    if (id == 2) {
        quitRequested_ = true;
    }
}

void TitlePreview::draw()
{
    // Shared layer of 0x4391A0. The diagnostic uses a full progress bar.
    const SDL_Rect titleDestination{0, 0, 640, 480};
    const SDL_Rect barDestination{152, 406, barWidth_, barHeight_};
    if (SDL_RenderCopy(renderer_, title_.get(), nullptr, &titleDestination) != 0 ||
        SDL_RenderCopy(renderer_, greenbar_.get(), nullptr, &barDestination) != 0) {
        throw std::runtime_error(std::string("Title drawing: ") + SDL_GetError());
    }
    SdlUiGraphics graphics(renderer_);
    const int paddedWidth = quit_.mWidth + 10;
    graphics.SetColor({0, 0, 0, 150});
    graphics.FillRect(315 - paddedWidth / 2, 432, paddedWidth + 10, 40);
    host_.draw(renderer_);
}
