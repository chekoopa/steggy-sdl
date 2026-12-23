#pragma once

#include "ui_bridge.h"
#include "properties.h"
#include "intro_menu_state.h"

#include <array>

// Supported IntroScreen pages, recovered from 0x425790 cases 0, 1, 2 and 6.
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
    void update();
    void draw();
    int selection() const { return state_.mainSelection(); }
    IntroPage page() const { return state_.page(); }
    GameMode mode() const { return state_.mode(); }
    int difficulty() const { return state_.difficulty(); }
    int fossilRule() const { return state_.fossilRule(); }
private:
    struct SidebarListener : Sexy::ButtonListener {
        explicit SidebarListener(MenuPreview& owner) : owner_(owner) {}
        void ButtonDepress(int id) override;
        MenuPreview& owner_;
    } sidebarListener_{*this};
    void ButtonPress(int id) override;
    void ButtonDepress(int id) override;
    void layout();
    static constexpr unsigned loadSteps = 9;
    SDL_Renderer* renderer_;
    const ImageLoader& resources_;
    const Properties& properties_;
    unsigned loadStep_ = 0;
    std::unique_ptr<UiImage> sidebar_, intro_, sidebarButtons_, welcome_, wizard_, score_;
    std::unique_ptr<SdlUiFont> white_, heading_, tiny_;
    std::vector<std::unique_ptr<Sexy::ButtonWidget>> buttons_;
    std::vector<Sexy::ButtonWidget*> choices_;
    AtlasButton* next_ = nullptr;
    AtlasButton* back_ = nullptr;
    WidgetHost host_;
    IntroMenuState state_;
    bool focused_ = false;
};
