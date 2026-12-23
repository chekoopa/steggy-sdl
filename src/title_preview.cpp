#include "title_preview.h"

#include <stdexcept>

TitlePreview::TitlePreview(SDL_Renderer* renderer, Uint32 windowId, const ImageLoader& resources,
    const std::string& propertiesFile)
    : renderer_(renderer), properties_(Properties::parse(resources.readText(propertiesFile))),
      title_(renderer, resources.load("images/title")), greenbar_(renderer, resources.load("images/greenbar")),
      font_(renderer, BitmapFont::load(resources, "data/whitefont.txt")), play_(1, *this), host_(windowId),
      menu_(std::make_unique<MenuPreview>(renderer, windowId, resources, properties_))
{
    if (title_.bounds().w != 640 || title_.bounds().h != 480) {
        throw std::runtime_error("Title preview requires the original 640x480 title image");
    }
    play_.mLabel = properties_.string("CLICK_HERE_TO_PLAY");
    play_.mFont = &font_;
    play_.mColor = {255, 255, 0, 255};
    const int width = font_.StringWidth(play_.mLabel);
    // Title Resize, 0x4389F0. Play id and font from 0x438B20.
    play_.Resize((640 - width) / 2, 438, width, 24);
    play_.mVisible = false;
    host_.add(play_);
}

void TitlePreview::handleEvent(const SDL_Event& event, bool focused)
{
    if (showingMenu_) {
        menu_->handleEvent(event, focused);
    } else {
        host_.setFocused(focused);
        host_.handleEvent(event);
    }
}

void TitlePreview::ButtonDepress(int id)
{
    if (id == 1 && ready()) { playRequested_ = true; }
}

void TitlePreview::update()
{
    if (!ready()) {
        menu_->loadNext();
        play_.mVisible = ready();
    }
    if (playRequested_) {
        // After the complete event batch, not from a widget callback.
        host_.setFocused(false);
        showingMenu_ = true;
        playRequested_ = false;
    }
    if (showingMenu_) { menu_->update(); }
    else { host_.update(); }
}

void TitlePreview::draw()
{
    if (showingMenu_) { menu_->draw(); return; }
    SdlUiGraphics graphics(renderer_);
    title_.draw(graphics, 0, 0);
    auto bar = greenbar_.bounds();
    bar.w = int(bar.w * progress());
    if (bar.w > 0) { graphics.DrawImage(greenbar_.texture(), bar, 152, 406); }
    if (play_.mVisible) {
        graphics.SetColor({0,0,0,150});
        graphics.FillRect(190, 432, 260, 40);
    }
    host_.draw(renderer_);
}
