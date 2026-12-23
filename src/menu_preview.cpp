#include "menu_preview.h"

#include <stdexcept>

namespace {
class ChoiceWidget : public Sexy::ButtonWidget {
public:
    using ButtonWidget::ButtonWidget;
    void Draw(Sexy::Graphics*) override {} // Text/icon are drawn by IntroScreen.
};
}

MenuPreview::MenuPreview(SDL_Renderer* renderer, Uint32 windowId, const ImageLoader& resources,
    const Properties& properties)
    : renderer_(renderer), resources_(resources), properties_(properties), host_(windowId) {}

void MenuPreview::loadNext()
{
    if (ready()) { return; }
    const auto image = [&](const char* name) {
        return std::make_unique<UiImage>(renderer_, resources_.load(name));
    };
    const auto font = [&](const char* name) {
        return std::make_unique<SdlUiFont>(renderer_, BitmapFont::load(resources_, name));
    };
    switch (loadStep_) {
    case 0: sidebar_ = image("images/sidebar"); break;
    case 1: intro_ = image("images/introscreen"); break;
    case 2: sidebarButtons_ = image("images/sidebarbuttons"); break;
    case 3: welcome_ = image("images/welcomescreen"); break;
    case 4: wizard_ = image("images/wizardgraphics"); break;
    case 5: white_ = font("data/whitefontsmall.txt"); break;
    case 6: heading_ = font("data/WizardFont.txt"); break;
    case 7: tiny_ = font("data/TinyFont.txt"); break;
    case 8: score_ = image("images/scorefont"); break;
    }
    ++loadStep_;
    if (ready()) {
        if (sidebar_->bounds().w != 150 || sidebar_->bounds().h != 480 ||
            intro_->bounds().w != 490 || intro_->bounds().h != 480) {
            throw std::runtime_error("Menu preview requires original sidebar/intro dimensions");
        }
        // Crop right/bottom are exclusive in Draw; logical sprite sizes include +1.
        const auto add = [&](int id, SDL_Rect normal, SDL_Rect over, SDL_Rect bounds) {
            auto button = std::make_unique<AtlasButton>(id, static_cast<Sexy::ButtonListener&>(*this),
                *sidebarButtons_, normal, over);
            button->Resize(bounds.x, bounds.y, bounds.w, bounds.h);
            host_.add(*button);
            buttons_.push_back(std::move(button));
        };
        add(0, {0,0,102,52}, {103,0,102,52}, {24,148,104,54});
        add(1, {207,0,89,32}, {207,34,89,33}, {31,243,91,34});
        add(2, {0,53,97,29}, {98,53,97,29}, {26,414,97,31});
        for (std::size_t i = 0; i < choices_.size(); ++i) {
            auto button = std::make_unique<ChoiceWidget>(10 + int(i),
                static_cast<Sexy::ButtonListener&>(*this));
            const auto& rect = choices_[i];
            button->Resize(rect.x, rect.y, rect.w, rect.h);
            host_.add(*button);
            buttons_.push_back(std::move(button));
        }
    }
}

void MenuPreview::ButtonPress(int id)
{
    // Main-choice selection is handled separately by the invisible choice widgets.
    if (id >= 10 && id <= 12) { selection_ = id - 10; }
}

void MenuPreview::ButtonDepress(int id)
{
    if (id == 0) { selection_ = 0; } // Sidebar New Game rebuilds initial IntroScreen.
}

void MenuPreview::handleEvent(const SDL_Event& event, bool focused)
{
    if (!ready()) { return; }
    host_.setFocused(focused);
    host_.handleEvent(event);
}

void MenuPreview::draw()
{
    if (!ready()) { throw std::runtime_error("Menu drawn before resource loading completed"); }
    SdlUiGraphics screen(renderer_);
    sidebar_->draw(screen, 0, 0);
    intro_->draw(screen, 150, 0);
    screen.DrawImage(score_->texture(), {0,0,17,39}, 109, 62); // Sidebar's initial score 0.
    SdlUiGraphics main(renderer_, 150, 0);
    // IntroScreen text uses Whitefontsmall (+6616), including its baseline.
    main.SetFont(white_.get());
    const std::array<int, 8> lines{{200,215,230,245,275,290,305,320}};
    for (const auto color : {SDL_Color{0,0,0,255}, SDL_Color{255,255,255,255}}) {
        main.SetColor(color);
        for (std::size_t i = 0; i < lines.size(); ++i) {
            const int shadow = color.r == 0 ? 2 : 0;
            main.DrawString(properties_.string("INTRO_SCREEN_" + std::to_string(i + 1)),
                45 + shadow, lines[i] + shadow);
        }
    }
    const auto& choice = choices_[selection_];
    screen.SetColor({173,115,0,128});
    screen.FillRect(choice.x - 5, choice.y - 5, choice.w + 10, choice.h + 10);
    screen.FillRect(choice.x, choice.y, choice.w, 27);
    const std::array<std::string, 3> labels{{"INTROSCREEN_NEW_GAME", "CONTINUE_GAME", "TUTORIAL"}};
    const std::array<SDL_Rect, 3> icons{{{390,66,64,65}, {0,65,65,65}, {455,0,65,65}}};
    for (std::size_t i = 0; i < choices_.size(); ++i) {
        const auto& rect = choices_[i];
        screen.DrawImage(wizard_->texture(), icons[i], rect.x + 2, rect.y + 2);
        const auto& text = properties_.string(labels[i]);
        heading_->draw(text, rect.x + 74, rect.y + 4 + heading_->GetAscent(), {0,0,0,255});
        heading_->draw(text, rect.x + 72, rect.y + 2 + heading_->GetAscent(), {255,255,255,255});
        const auto tinyLine = [&](const char* id, int y) {
            tiny_->draw(properties_.string(id), rect.x + 72, rect.y + y + tiny_->GetAscent(),
                {255,255,255,255});
        };
        if (i < 2) {
            tinyLine("NEW_GAME_BUTTON1", 28);
            if (i == 1) { tinyLine("NEW_GAME_BUTTON2", 37); }
        } else {
            tinyLine("CLICK_HERE_TO_LEARN_TO_PLAY_DYNOMITE", 28);
            tinyLine("THE_TUTORIAL_WILL_WALK_YOU_THROUGH", 37);
            tinyLine("DYNOMITE_BASICS_AND_GIVE_YOU_A_BRIEF", 46);
            tinyLine("EXPLANATION_OF_ALL_THE_PUZZLE_VARIETIES", 55);
        }
    }
    main.DrawImage(welcome_->texture(), {1,1,266,42}, 180, 35);
    screen.DrawImage(wizard_->texture(), {76,66,101,31}, 439, 417);
    host_.draw(renderer_);
}
