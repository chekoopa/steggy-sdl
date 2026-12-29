#include "stomped_end_screen.h"
#include <algorithm>
#include <stdexcept>

std::size_t StompedEndStats::rank(std::int32_t score)
{
    // 0x40EA50 / 0x40F0C0: strict comparisons, including at the threshold.
    constexpr std::array<int,20> limits{0,1500,2500,5000,8000,12000,16000,20000,25000,30000,
        37000,50000,60000,70000,80000,90000,100000,115000,130000,150000};
    std::size_t rank = 0;
    for (std::size_t i = 1; i < limits.size(); ++i) { if (score > limits[i]) { rank = i; } }
    return rank;
}
StompedEndScreen::ReplayButton::ReplayButton(Sexy::ButtonListener& listener, const UiImage& image,
    const SdlUiFont& font, std::string label) : Sexy::ButtonWidget(5,listener), image_(image), font_(font) { mLabel = std::move(label); }
void StompedEndScreen::ReplayButton::Draw(Sexy::Graphics* g)
{
    const int shift = IsButtonDown() ? 1 : 0;
    image_.draw(*g,shift,shift); g->SetFont(&font_); g->SetColor({255,255,255,255});
    g->DrawString(mLabel,(mWidth-font_.StringWidth(mLabel))/2+shift,
        (mHeight+font_.GetAscent()-font_.GetAscent()/6-1)/2+shift);
}
StompedEndScreen::StompedEndScreen(SDL_Renderer* renderer, Uint32 windowId, const ImageLoader& resources,
    const Properties& properties, StompedEndStats stats, HighScoreTable scores, int initialOffset)
    : renderer_(renderer), properties_(properties), stats_(stats), scores_(std::move(scores)),
      background_(renderer,resources.load("images/dialog")), buttonImage_(renderer,resources.load("images/largedbutton")),
      large_(renderer,BitmapFont::load(resources,"data/whitefont.txt")), small_(renderer,BitmapFont::load(resources,"data/whitefontsmall.txt")),
      button_(static_cast<Sexy::ButtonListener&>(*this),buttonImage_,large_,properties.string("PLAY_THIS_PUZZLE_AGAIN")), host_(windowId)
{
    if (background_.bounds().w != 144 || background_.bounds().h != 144 || buttonImage_.bounds().w != 382 || buttonImage_.bounds().h != 65 ||
        properties.stringArray("gScoreNames").size() != 20) { throw std::runtime_error("Unsupported Stomped results resources"); }
    if (initialOffset < -480 || initialOffset > 0) { throw std::runtime_error("Invalid Stomped results position"); }
    offset_ = initialOffset; host_.add(button_); layout();
}
void StompedEndScreen::layout() { button_.Resize(209,offset_+370,382,65); }
void StompedEndScreen::handleEvent(const SDL_Event& event, bool focused)
{
    host_.setFocused(focused);
    if (!replay_) { host_.handleEvent(event); }
}
void StompedEndScreen::update()
{
    // 0x405070 uses truncation toward zero, not rounding.
    offset_ = int(double(offset_)*0.89999998); layout(); host_.update();
}
void StompedEndScreen::draw(SDL_Point recoil)
{
    drawPanel(recoil);
    drawReplay();
}
void StompedEndScreen::drawReplay()
{
    // Native Replay is a separate root widget, drawn after Game::Draw returns
    // and resets its legacy translation (0x40FC16 / WidgetManager 0x47A8E8).
    host_.draw(renderer_);
}
void StompedEndScreen::drawPanel(SDL_Point recoil)
{
    SdlUiGraphics g(renderer_,150+recoil.x,offset_+recoil.y);
    g.ClipRect(-recoil.x,-offset_-recoil.y,490,480);
    g.drawImageBox(background_.texture(),background_.bounds(),{10,0,480,480});
    const auto text = [&](const std::string& value, int x, int baseline, SDL_Color color, const SdlUiFont& font) {
        g.SetFont(&font); g.SetColor({0,0,0,255}); g.DrawString(value,x+2,baseline+2);
        g.SetColor(color); g.DrawString(value,x,baseline);
    };
    const auto raw = std::uint32_t(stats_.score);
    const auto value = std::int32_t(raw <= 0x7fffffffu ? std::int64_t(raw) : std::int64_t(raw)-0x100000000ll);
    const auto seconds = stats_.time/100;
    const std::string time = std::to_string(seconds/60)+":"+(seconds%60 < 10 ? "0" : "")+std::to_string(seconds%60);
    constexpr std::array<const char*,9> combos{"None","None","Combo","Super","Cambrian","Triassic","Jurassic","Cretaceous","Dynomite"};
    const std::array<std::pair<std::string,std::string>,5> rows{{{"Game Time:",time},
        {"Best Combo:",combos[std::clamp(stats_.combo,0,8)]},{"Babies Hatched:",std::to_string(stats_.babies)},
        {"Rounds Cleared:",std::to_string(stats_.rounds)},{"Final Score:",std::to_string(value)}}};
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const int baseline = 65+20*int(i);
        const SDL_Color color = i == 0 || i == 4 ? SDL_Color{255,255,255,255} : SDL_Color{230,230,255,255};
        text(rows[i].first,225,baseline,color,small_);
        text(rows[i].second,437-small_.StringWidth(rows[i].second),baseline,color,small_);
    }
    text("RANK -",225,185,{255,200,200,255},large_);
    text(properties_.stringArray("gScoreNames")[StompedEndStats::rank(value)],225,208,{200,255,200,255},large_);
    const std::string title = "STOMPED PUZZLE HIGH SCORES";
    text(title,245-large_.StringWidth(title)/2,260,{255,255,255,255},large_);
    g.SetFont(&small_); g.SetColor({0,0,0,100}); g.FillRect(56,268,388,94);
    for (std::size_t i = 0; i < 5; ++i) {
        const auto score = scores_.valueText(i); const int y = 282+int(i)*(small_.height()-2);
        text(scores_.entries[i].name,60,y,{255,255,255,255},small_);
        text(score,438-small_.StringWidth(score),y,{255,255,255,255},small_);
    }
}
