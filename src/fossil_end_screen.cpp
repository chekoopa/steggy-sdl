#include "fossil_end_screen.h"
#include <algorithm>
#include <stdexcept>
#include <limits>
#include <cstdio>

namespace {
std::int32_t nativeWord(std::uint64_t value) {
    const auto raw=std::uint32_t(value);
    return std::int32_t(raw<=0x7fffffffu?std::int64_t(raw):std::int64_t(raw)-0x100000000ll);
}
}

std::size_t FossilEndStats::rank(std::int32_t score)
{
    // Fossil ctor thresholds; callback 0x408020 uses strict signed compares.
    constexpr std::array<int,20> limits{0,1500,2500,5000,8000,12000,16000,20000,25000,30000,
        37000,50000,65000,70000,85000,100000,120000,150000,180000,200000};
    std::size_t result=0;
    for(std::size_t i=0;i<limits.size();++i) { if(score>limits[i]) { result=i; } }
    return result;
}
std::string FossilEndStats::timeText() const
{
    const int seconds=nativeWord(time)/100;char value[64];
    std::snprintf(value,sizeof(value),"%d:%.2d",seconds/60,seconds%60);return value;
}

FossilEndScreen::ReplayButton::ReplayButton(Sexy::ButtonListener& listener, const UiImage& image,
    const SdlUiFont& font, std::string label) : Sexy::ButtonWidget(5,listener), image_(image), font_(font) { mLabel = std::move(label); }
void FossilEndScreen::ReplayButton::Draw(Sexy::Graphics* g)
{
    const int shift = IsButtonDown() ? 1 : 0;
    image_.draw(*g,shift,shift); g->SetFont(&font_); g->SetColor({255,255,255,255});
    g->DrawString(mLabel,(mWidth-font_.StringWidth(mLabel))/2+shift,
        (mHeight+font_.GetAscent()-font_.GetAscent()/6-1)/2+shift);
}
FossilEndScreen::FossilEndScreen(SDL_Renderer* renderer, Uint32 windowId, const ImageLoader& resources,
    const Properties& properties, FossilEndStats stats, HighScoreTable scores, int initialOffset)
    : renderer_(renderer), properties_(properties), stats_(stats), scores_(std::move(scores)),
      background_(renderer,resources.load("images/dialog")), buttonImage_(renderer,resources.load("images/largedbutton")),
      large_(renderer,BitmapFont::load(resources,"data/whitefont.txt")), small_(renderer,BitmapFont::load(resources,"data/whitefontsmall.txt")),
      button_(static_cast<Sexy::ButtonListener&>(*this),buttonImage_,large_,properties.string("PLAY_THIS_PUZZLE_AGAIN")), host_(windowId)
{
    if (background_.bounds().w != 144 || background_.bounds().h != 144 || buttonImage_.bounds().w != 382 || buttonImage_.bounds().h != 65 ||
        properties.stringArray("gScoreNames").size() != 20) { throw std::runtime_error("Unsupported Fossil results resources"); }
    if (initialOffset < -480 || initialOffset > 0) { throw std::runtime_error("Invalid Fossil results position"); }
    if(stats_.combo<0 || stats_.combo>8 || stats_.displayRank()>=20 || properties.stringArray("ComboNames").size()!=9 || scores_.mode!=HighScoreMode::Fossil) {
        throw std::invalid_argument("Unsupported Fossil results state");
    }
    offset_ = initialOffset; host_.add(button_); layout();
}
void FossilEndScreen::layout() { button_.Resize(209,offset_+370,382,65); }
void FossilEndScreen::handleEvent(const SDL_Event& event, bool focused)
{
    host_.setFocused(focused);
    if (!replay_) { host_.handleEvent(event); }
}
void FossilEndScreen::update()
{
    // 0x405070 uses truncation toward zero, not rounding.
    offset_ = int(double(offset_)*double(0.9f)); layout(); host_.update();
}
void FossilEndScreen::setScores(HighScoreTable scores)
{
    if(scores.mode!=HighScoreMode::Fossil) { throw std::invalid_argument("Fossil results require an Fossil high-score table"); }
    scores_=std::move(scores);
}
void FossilEndScreen::draw(SDL_Point recoil)
{
    drawPanel(recoil);
    drawReplay();
}
void FossilEndScreen::drawReplay()
{
    // Native Replay is a separate root widget, drawn after Game::Draw returns
    // and resets its legacy translation (WidgetManager 0x47A8E8).
    host_.draw(renderer_);
}
void FossilEndScreen::drawPanel(SDL_Point recoil)
{
    SdlUiGraphics g(renderer_,150+recoil.x,offset_+recoil.y);
    g.ClipRect(-recoil.x,-offset_-recoil.y,490,480);
    g.drawImageBox(background_.texture(),background_.bounds(),{10,0,480,480});
    const auto text = [&](const std::string& value, int x, int baseline, SDL_Color color, const SdlUiFont& font) {
        g.SetFont(&font); g.SetColor({0,0,0,255}); g.DrawString(value,x+2,baseline+2);
        g.SetColor(color); g.DrawString(value,x,baseline);
    };
    const auto time=stats_.timeText();
    const std::array<std::pair<std::string,std::string>,5> rows{{
        {properties_.string("GAME_TIME"),time},
        {properties_.string("BEST_COMBO"),properties_.stringArray("ComboNames")[std::size_t(stats_.combo)]},
        {properties_.string("BABIES_HATCHED"),std::to_string(nativeWord(stats_.babies))},
        {properties_.string("FOSSILS_ASSEMBLED"),std::to_string(nativeWord(stats_.assembled))},
        {properties_.string("FINAL_SCORE"),std::to_string(stats_.score)}}};
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const int baseline = 65+20*int(i);
        const SDL_Color color = i == 0 || i == 4 ? SDL_Color{255,255,255,255} : SDL_Color{230,230,255,255};
        text(rows[i].first,225,baseline,color,small_);
        text(rows[i].second,437-small_.StringWidth(rows[i].second),baseline,color,small_);
    }
    text("RANK -",225,185,{255,200,200,255},large_);
    text(properties_.stringArray("gScoreNames")[stats_.displayRank()],225,208,{200,255,200,255},large_);
    const std::string title = "FOSSIL PUZZLE HIGH SCORES";
    text(title,245-large_.StringWidth(title)/2,260,{255,255,255,255},large_);
    g.SetFont(&small_); g.SetColor({0,0,0,100}); g.FillRect(56,268,388,94);
    for (std::size_t i = 0; i < 5; ++i) {
        const auto score = scores_.valueText(i); const int y = 282+int(i)*(small_.height()-2);
        text(scores_.entries[i].name,60,y,{255,255,255,255},small_);
        text(score,438-small_.StringWidth(score),y,{255,255,255,255},small_);
    }
}
