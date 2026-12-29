#include "menu_preview.h"

#include <stdexcept>
#include <algorithm>
#include <iostream>

namespace {
class ChoiceWidget : public Sexy::ButtonWidget {
public:
    using ButtonWidget::ButtonWidget;
    void Draw(Sexy::Graphics*) override {} // Text/icon are drawn by IntroScreen.
};

struct ChoiceSpec {
    int id;
    SDL_Rect bounds, icon;
    const char* label;
    std::array<const char*, 4> descriptions;
};

struct PageSpec {
    const char* instructions;
    std::vector<int> baselines;
    std::vector<ChoiceSpec> choices;
};

// Rectangles are in the common 640x480 area; IntroScreen itself starts at x=150.
const PageSpec& pageSpec(IntroPage page)
{
    static const PageSpec main{"INTRO_SCREEN_", {200,215,230,245,275,290,305,320}, {
        {10,{368,180,236,67},{390,66,64,65},"INTROSCREEN_NEW_GAME",{"NEW_GAME_BUTTON1"}},
        {11,{369,253,236,67},{0,65,65,65},"CONTINUE_GAME",{"NEW_GAME_BUTTON1","NEW_GAME_BUTTON2"}},
        {12,{369,326,236,67},{455,0,65,65},"TUTORIAL",{"CLICK_HERE_TO_LEARN_TO_PLAY_DYNOMITE",
            "THE_TUTORIAL_WILL_WALK_YOU_THROUGH","DYNOMITE_BASICS_AND_GIVE_YOU_A_BRIEF",
            "EXPLANATION_OF_ALL_THE_PUZZLE_VARIETIES"}}
    }};
    static const PageSpec modes{"SELECT_GAME", {200,215,245,260,275,290,305,320,335,350,365}, {
        {3,{325,196,287,68},{0,0,65,65},"INTROSCREEN_STOMPED_PUZZLE",
            {"STOMPED_DESC1","STOMPED_DESC2","STOMPED_DESC3"}},
        {4,{325,128,280,68},{65,0,65,65},"INTROSCREEN_ENDLESS_PUZZLE",
            {"ENDLESS_DESC1","ENDLESS_DESC2","ENDLESS_DESC3"}},
        {5,{325,264,287,68},{130,0,65,65},"INTROSCREEN_FOSSIL_CHALLENGE",
            {"FOSSIL_DESC1","FOSSIL_DESC2","FOSSIL_DESC3"}},
        {6,{325,332,287,68},{195,0,65,65},"INTROSCREEN_TIME_TRIAL",
            {"TIME_TRIAL_DESC1","TIME_TRIAL_DESC2","TIME_TRIAL_DESC3"}}
    }};
    static const PageSpec difficulty{"SKILL_SELECT", {200,215,230,260,275,290,305}, {
        {0,{310,176,275,67},{260,0,65,65},"NORMAL",
            {"EASY_SKILL_DESC1","EASY_SKILL_DESC2","EASY_SKILL_DESC3"}},
        {1,{310,243,275,67},{325,0,65,65},"HARD",
            {"NORMAL_SKILL_DESC1","NORMAL_SKILL_DESC2","NORMAL_SKILL_DESC3"}},
        {2,{310,312,275,67},{390,0,65,65},"EXPERT",
            {"EXPERT_SKILL_DESC1","EXPERT_SKILL_DESC2","EXPERT_SKILL_DESC3"}}
    }};
    static const PageSpec fossil{"GAME_TYPE_DIALOG", {200,215,230,260,275,290,305}, {
        {0,{310,186,275,67},{195,0,65,65},"STRATEGIC",
            {"STRATEGIC_MODE_DESC1","STRATEGIC_MODE_DESC2","STRATEGIC_MODE_DESC3"}},
        {1,{310,253,275,67},{455,66,64,65},"PANIC",
            {"PANIC_MODE_DESC1","PANIC_MODE_DESC2","PANIC_MODE_DESC3"}}
    }};
    static const PageSpec stomped{"MULT_STOMPED_PUZZLE_DIALOG", {200,215,230,260,275,290,305}, {}};
    static const PageSpec saved{"SAVED_GAME_SELECT", {200,215,245,260,275,290,305}, {}};
    switch (page) {
    case IntroPage::Main: return main;
    case IntroPage::Modes: return modes;
    case IntroPage::Difficulty: return difficulty;
    case IntroPage::FossilRules: return fossil;
    case IntroPage::StompedSets: return stomped;
    case IntroPage::SavedGames: return saved;
    }
    throw std::runtime_error("Unsupported IntroScreen page");
}
}

MenuPreview::MenuPreview(SDL_Renderer* renderer, Uint32 windowId, const ImageLoader& resources,
    const Properties& properties, std::filesystem::path portSave)
    : renderer_(renderer), resources_(resources), properties_(properties), portSave_(std::move(portSave)), host_(windowId) {}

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
    case 3:
        welcome_ = image("images/welcomescreen");
        inchy_ = std::make_unique<InchyIntroView>(renderer_,resources_);
        smallInchy_ = std::make_unique<InchySidebarView>(renderer_,resources_);
        break;
    case 4: wizard_ = image("images/wizardgraphics"); break;
    case 5: white_ = font("data/whitefontsmall.txt"); break;
    case 6: heading_ = font("data/WizardFont.txt"); break;
    case 7: tiny_ = font("data/TinyFont.txt"); break;
    case 8: score_ = image("images/scorefont"); break;
    case 9:
        catalog_ = StompedCatalog::load(resources_);
        {
            std::vector<std::uint8_t> masks;
            for (const auto& set : catalog_.sets) { masks.push_back(set.difficultyMask); }
            state_.setStompedSets(std::move(masks));
            for (const auto& error : catalog_.errors) { std::cerr << "Skipped Stomped set: " << error << '\n'; }
        }
        break;
    case 10:
        emptyFont_ = std::make_unique<SdlUiFont>(renderer_, BitmapFont::load(resources_, "data/AnnounceFont.txt"), -4);
        break;
    }
    ++loadStep_;
    if (ready()) {
        if (sidebar_->bounds().w != 150 || sidebar_->bounds().h != 480 ||
            intro_->bounds().w != 490 || intro_->bounds().h != 480) {
            throw std::runtime_error("Menu preview requires original sidebar/intro dimensions");
        }
        // Crop right/bottom are exclusive in Draw; logical sprite sizes include +1.
        const auto add = [&](int id, Sexy::ButtonListener& listener, const UiImage& atlas,
            SDL_Rect normal, SDL_Rect over, SDL_Rect bounds) {
            auto button = std::make_unique<AtlasButton>(id, listener, atlas, normal, over);
            button->Resize(bounds.x, bounds.y, bounds.w, bounds.h);
            host_.add(*button);
            auto* result = button.get();
            buttons_.push_back(std::move(button));
            return result;
        };
        add(0, sidebarListener_, *sidebarButtons_, {0,0,102,52}, {103,0,102,52}, {24,148,104,54});
        add(1, sidebarListener_, *sidebarButtons_, {207,0,89,32}, {207,34,89,33}, {31,243,91,34});
        add(2, sidebarListener_, *sidebarButtons_, {0,53,97,29}, {98,53,97,29}, {26,414,97,31});
        next_ = add(7, *this, *wizard_, {76,66,101,31}, {76,98,101,31}, {439,417,105,35});
        back_ = add(9, *this, *wizard_, {178,66,101,31}, {178,98,101,31}, {329,417,105,35});
        for (const int id : {0,1,2,3,4,5,6,10,11,12}) {
            auto button = std::make_unique<ChoiceWidget>(id, static_cast<Sexy::ButtonListener&>(*this));
            choices_.push_back(button.get());
            host_.add(*button);
            buttons_.push_back(std::move(button));
        }
        picker_ = std::make_unique<StompedPicker>(renderer_, catalog_, state_, *tiny_, *emptyFont_,
            properties_.string("NO_PUZZLES"));
        host_.add(*picker_);
        savePicker_ = std::make_unique<SaveGamePicker>(renderer_,saves_,state_,*tiny_,*emptyFont_,properties_.string("NO_GAMES"));
        host_.add(*savePicker_);
        layout();
    }
}

void MenuPreview::ButtonPress(int id)
{
    state_.press(id);
}

void MenuPreview::ButtonDepress(int id)
{
    state_.release(id);
}

void MenuPreview::SidebarListener::ButtonDepress(int id)
{
    if (id == 0) { owner_.state_.newGame(); }
    else if (id == 1) { owner_.optionsRequested_ = true; }
    else if (id == 2) { owner_.exitRequested_ = true; }
}

void MenuPreview::layout()
{
    for (auto* button : choices_) { button->mVisible = false; button->mDisabled = false; }
    for (const auto& spec : pageSpec(state_.page()).choices) {
        auto* button = *std::find_if(choices_.begin(), choices_.end(),
            [&](const auto* widget) { return widget->mId == spec.id; });
        button->mVisible = true;
        button->mDisabled = state_.page() == IntroPage::Difficulty && !state_.difficultyEnabled(spec.id + 1);
        button->Resize(spec.bounds.x, spec.bounds.y, spec.bounds.w, spec.bounds.h);
    }
    back_->mVisible = state_.page() != IntroPage::Main;
    picker_->mVisible = state_.page() == IntroPage::StompedSets;
    savePicker_->mVisible = state_.page() == IntroPage::SavedGames;
    next_->mVisible = state_.page() != IntroPage::StompedSets || !catalog_.sets.empty();
    if (state_.page() == IntroPage::SavedGames) { next_->mVisible = state_.saveGame() >= 0; }
    const bool play = state_.page() == IntroPage::Difficulty || state_.page() == IntroPage::FossilRules || state_.page() == IntroPage::SavedGames;
    next_->setCrops(play ? SDL_Rect{280,66,101,31} : SDL_Rect{76,66,101,31},
        play ? SDL_Rect{280,99,101,30} : SDL_Rect{76,98,101,31});
}

void MenuPreview::update()
{
    if (!ready()) { return; }
    if (state_.commitTransition()) {
        // A release from the old page cannot activate a newly placed widget.
        host_.setFocused(false);
        if (state_.page() == IntroPage::SavedGames) {
            saves_ = SaveGameCatalog::load(resources_,portSave_);
            state_.setSaveGames(saves_.entries.size(),saves_.preferredSelection());
            savePicker_->refresh();
        }
        layout();
        host_.setFocused(focused_);
    }
    host_.update();
    if (state_.page() == IntroPage::SavedGames) { next_->mVisible = state_.saveGame() >= 0; }
}

void MenuPreview::handleEvent(const SDL_Event& event, bool focused)
{
    if (!ready()) { return; }
    focused_ = focused;
    host_.setFocused(focused);
    if (!state_.transitionPending()) { host_.handleEvent(event); }
}

void MenuPreview::draw(unsigned introTicks, bool greeting)
{
    if (!ready()) { throw std::runtime_error("Menu drawn before resource loading completed"); }
    SdlUiGraphics screen(renderer_);
    sidebar_->draw(screen, 0, 0);
    intro_->draw(screen, 150, 0);
    screen.DrawImage(score_->texture(), {0,0,17,39}, 109, 62); // Sidebar's initial score 0.
    SdlUiGraphics main(renderer_, 150, 0);
    // IntroScreen text uses Whitefontsmall (+6616), including its baseline.
    main.SetFont(white_.get());
    const auto& spec = pageSpec(state_.page());
    for (const auto color : {SDL_Color{0,0,0,255}, SDL_Color{255,255,255,255}}) {
        main.SetColor(color);
        for (std::size_t i = 0; i < spec.baselines.size(); ++i) {
            const int shadow = color.r == 0 ? 2 : 0;
            main.DrawString(properties_.string(spec.instructions + std::to_string(i + 1)),
                45 + shadow, spec.baselines[i] + shadow);
        }
    }
    const auto selected = std::find_if(spec.choices.begin(), spec.choices.end(),
        [&](const auto& item) { return item.id == state_.selectedButton(); });
    if (selected != spec.choices.end()) {
        const auto& choice = selected->bounds;
        screen.SetColor({173,115,0,128});
        screen.FillRect(choice.x - 5, choice.y - 5, choice.w + 10, choice.h + 10);
        screen.FillRect(choice.x, choice.y, choice.w, 27);
    }
    for (const auto& item : spec.choices) {
        heading_->draw(properties_.string(item.label), item.bounds.x + 74,
            item.bounds.y + 4 + heading_->GetAscent(), {0,0,0,255});
    }
    for (const auto& item : spec.choices) {
        const auto& rect = item.bounds;
        const SDL_Color color = state_.page() == IntroPage::Difficulty && !state_.difficultyEnabled(item.id + 1)
            ? SDL_Color{100,100,100,255} : SDL_Color{255,255,255,255};
        wizard_->drawRegion(screen, item.icon, rect.x + 2, rect.y + 2, color);
        heading_->draw(properties_.string(item.label), rect.x + 72,
            rect.y + 2 + heading_->GetAscent(), color);
        for (std::size_t i = 0; i < item.descriptions.size(); ++i) {
            if (item.descriptions[i]) {
                tiny_->draw(properties_.string(item.descriptions[i]), rect.x + 72,
                    rect.y + 28 + int(i) * 9 + tiny_->GetAscent(), color);
            }
        }
    }
    main.DrawImage(welcome_->texture(), {1,1,266,42}, 180, 35);
    drawInchy(main,20,20,greeting ? InchyIntroKind::Welcome : InchyIntroKind::Silent,introTicks);
    host_.draw(renderer_);
}

std::string MenuPreview::stompedResource() const
{
    return state_.stompedSet() < catalog_.sets.size() ? catalog_.sets[state_.stompedSet()].resource : "";
}
