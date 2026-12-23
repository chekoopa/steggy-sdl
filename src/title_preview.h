#pragma once

#include "ui_bridge.h"

// Diagnostic port of the title's shared drawing layer, not a game-start flow.
class TitlePreview : private Sexy::ButtonListener {
public:
    TitlePreview(SDL_Renderer* renderer, Uint32 windowId, const ImageLoader& resources,
        const std::string& propertiesFile);
    void handleEvent(const SDL_Event& event, bool focused);
    void update() { host_.update(); }
    void draw();
    bool quitRequested() const { return quitRequested_; }
private:
    void ButtonDepress(int id) override;
    SDL_Renderer* renderer_;
    std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)> title_{nullptr, SDL_DestroyTexture};
    std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)> greenbar_{nullptr, SDL_DestroyTexture};
    int barWidth_ = 0, barHeight_ = 0;
    SdlUiFont font_;
    Sexy::HyperlinkWidget quit_;
    WidgetHost host_;
    bool quitRequested_ = false;
};
