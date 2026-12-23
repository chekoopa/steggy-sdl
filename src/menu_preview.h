#pragma once

#include "ui_bridge.h"
#include "properties.h"

#include <array>

// Initial IntroScreen state, recovered from 0x425790 case 0.
class MenuPreview : private Sexy::ButtonListener {
public:
    MenuPreview(SDL_Renderer* renderer, Uint32 windowId, const ImageLoader& resources,
        const Properties& properties);
    MenuPreview(MenuPreview&&) = delete;
    MenuPreview& operator=(MenuPreview&&) = delete;
    bool ready() const { return loadStep_ == loadSteps; }
    double progress() const { return double(loadStep_) / loadSteps; }
    void loadNext();
    void handleEvent(const SDL_Event& event, bool focused);
    void update() { host_.update(); }
    void draw();
    int selection() const { return selection_; }
private:
    void ButtonPress(int id) override;
    void ButtonDepress(int id) override;
    static constexpr unsigned loadSteps = 9;
    SDL_Renderer* renderer_;
    const ImageLoader& resources_;
    const Properties& properties_;
    unsigned loadStep_ = 0;
    std::unique_ptr<UiImage> sidebar_, intro_, sidebarButtons_, welcome_, wizard_, score_;
    std::unique_ptr<SdlUiFont> white_, heading_, tiny_;
    std::vector<std::unique_ptr<Sexy::ButtonWidget>> buttons_;
    WidgetHost host_;
    std::array<SDL_Rect, 3> choices_{{{368,180,236,67}, {369,253,236,67}, {369,326,236,67}}};
    int selection_ = 0;
};
