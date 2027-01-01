#pragma once

#include "ui_bridge.h"
#include "properties.h"
#include "intro_menu_state.h"
#include "stomped_picker.h"
#include "save_game_picker.h"
#include "inchy_intro_view.h"
#include "inchy_sidebar_view.h"

#include <array>

// Supported IntroScreen pages, recovered from 0x425790 cases 0, 1, 2 and 6.
class MenuPreview : private Sexy::ButtonListener {
public:
    void setAudio(AudioSink* audio) { host_.setAudio(audio); }
    MenuPreview(SDL_Renderer* renderer, Uint32 windowId, const ImageLoader& resources,
        const Properties& properties, std::filesystem::path portSave = {});
    MenuPreview(MenuPreview&&) = delete;
    MenuPreview& operator=(MenuPreview&&) = delete;
    bool ready() const { return loadStep_ == loadSteps; }
    double progress() const { return double(loadStep_) / loadSteps; }
    void loadNext();
    void handleEvent(const SDL_Event& event, bool focused);
    void update();
    void draw(unsigned introTicks = 350, bool greeting = false);
    void drawInchy(Sexy::Graphics& graphics, int x, int y, InchyIntroKind kind, unsigned ticks) const {
        if (inchy_) { inchy_->draw(graphics,x,y,kind,ticks); }
    }
    void drawSidebar(Sexy::Graphics& graphics, const ComboAnnouncements& actor) const {
        if (smallInchy_) { smallInchy_->draw(graphics,actor); }
    }
    int selection() const { return state_.mainSelection(); }
    IntroPage page() const { return state_.page(); }
    GameMode mode() const { return state_.mode(); }
    int difficulty() const { return state_.difficulty(); }
    int fossilRule() const { return state_.fossilRule(); }
    std::size_t stompedCount() const { return catalog_.sets.size(); }
    std::size_t stompedSet() const { return state_.stompedSet(); }
    std::string stompedResource() const;
    bool takeStompedStart() { return state_.takeStompedStart(); }
    bool takeTimeTrialStart() { return state_.takeTimeTrialStart(); }
    bool takeEndlessStart() { return state_.takeEndlessStart(); }
    bool takeFossilStart() { return state_.takeFossilStart(); }
    bool takeContinueRequest() { return state_.takeContinueRequest(); }
    bool takeTutorialRequest() { return state_.takeTutorialRequest(); }
    const SaveGameCatalog& saves() const { return saves_; }
    int saveGame() const { return state_.saveGame(); }
    void returnToMain() { state_.newGame(); }
    bool takeOptionsRequest() { const bool value = optionsRequested_; optionsRequested_ = false; return value; }
    bool takeExitRequest() { const bool value = exitRequested_; exitRequested_ = false; return value; }
    int cursorKind() const { return host_.cursorKind(); }
    void suspendInput() { focused_ = false; host_.setFocused(false); }
private:
    struct SidebarListener : Sexy::ButtonListener {
        explicit SidebarListener(MenuPreview& owner) : owner_(owner) {}
        void ButtonDepress(int id) override;
        MenuPreview& owner_;
    } sidebarListener_{*this};
    void ButtonPress(int id) override;
    void ButtonDepress(int id) override;
    void layout();
    static constexpr unsigned loadSteps = 11;
    SDL_Renderer* renderer_;
    const ImageLoader& resources_;
    const Properties& properties_;
    unsigned loadStep_ = 0;
    IntroMenuState state_;
    std::unique_ptr<UiImage> sidebar_, intro_, sidebarButtons_, welcome_, wizard_, score_;
    std::unique_ptr<InchyIntroView> inchy_;
    std::unique_ptr<InchySidebarView> smallInchy_;
    std::unique_ptr<SdlUiFont> white_, heading_, tiny_, emptyFont_;
    StompedCatalog catalog_;
    std::unique_ptr<StompedPicker> picker_;
    SaveGameCatalog saves_;
    std::filesystem::path portSave_;
    std::unique_ptr<SaveGamePicker> savePicker_;
    std::vector<std::unique_ptr<Sexy::ButtonWidget>> buttons_;
    std::vector<Sexy::ButtonWidget*> choices_;
    AtlasButton* next_ = nullptr;
    AtlasButton* back_ = nullptr;
    WidgetHost host_;
    bool focused_ = false, optionsRequested_ = false, exitRequested_ = false;
};
