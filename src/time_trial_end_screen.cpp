#include "time_trial_end_screen.h"
#include <algorithm>
#include <stdexcept>
#include <limits>

std::size_t TimeTrialEndStats::rank(std::int32_t negativeTicks)
{
    // 0x411FF0 thresholds / 0x412540: strict signed comparisons. Skill does
    // not alter these thresholds; faster negative values rank higher.
    std::size_t result=0;
    for(std::size_t i=0;i<20;++i) {
        if(negativeTicks>-72000+int(i)*3000) { result=i; }
    }
    return result;
}
std::int32_t TimeTrialEndStats::score() const
{
    // Port guard: the native Sidebar value and .HS record are signed i32.
    if(elapsedTicks>0 || elapsedTicks<std::numeric_limits<std::int32_t>::min()) {
        throw std::invalid_argument("Unsupported Time Trial elapsed score");
    }
    return std::int32_t(elapsedTicks);
}
std::string TimeTrialEndStats::timeText() const
{
    HighScoreTable format{HighScoreMode::TimeTrial,{}};
    format.entries[0].score=score(); return format.valueText(0);
}

TimeTrialEndScreen::ReplayButton::ReplayButton(Sexy::ButtonListener& listener, const UiImage& image,
    const SdlUiFont& font, std::string label) : Sexy::ButtonWidget(5,listener), image_(image), font_(font) { mLabel = std::move(label); }
void TimeTrialEndScreen::ReplayButton::Draw(Sexy::Graphics* g)
{
    const int shift = IsButtonDown() ? 1 : 0;
    image_.draw(*g,shift,shift); g->SetFont(&font_); g->SetColor({255,255,255,255});
    g->DrawString(mLabel,(mWidth-font_.StringWidth(mLabel))/2+shift,
        (mHeight+font_.GetAscent()-font_.GetAscent()/6-1)/2+shift);
}
TimeTrialEndScreen::TimeTrialEndScreen(SDL_Renderer* renderer, Uint32 windowId, const ImageLoader& resources,
    const Properties& properties, TimeTrialEndStats stats, HighScoreTable scores, int initialOffset)
    : renderer_(renderer), properties_(properties), stats_(stats), scores_(std::move(scores)),
      background_(renderer,resources.load("images/dialog")), buttonImage_(renderer,resources.load("images/largedbutton")),
      large_(renderer,BitmapFont::load(resources,"data/whitefont.txt")), small_(renderer,BitmapFont::load(resources,"data/whitefontsmall.txt")),
      button_(static_cast<Sexy::ButtonListener&>(*this),buttonImage_,large_,properties.string("PLAY_THIS_PUZZLE_AGAIN")), host_(windowId)
{
    if (background_.bounds().w != 144 || background_.bounds().h != 144 || buttonImage_.bounds().w != 382 || buttonImage_.bounds().h != 65 ||
        properties.stringArray("gScoreNames").size() != 20) { throw std::runtime_error("Unsupported Time Trial results resources"); }
    if (initialOffset < -480 || initialOffset > 0) { throw std::runtime_error("Invalid Time Trial results position"); }
    stats_.score();
    if(stats_.difficulty<1 || stats_.difficulty>3 || scores_.mode!=HighScoreMode::TimeTrial) { throw std::invalid_argument("Unsupported Time Trial results state"); }
    offset_ = initialOffset; host_.add(button_); layout();
}
void TimeTrialEndScreen::layout() { button_.Resize(209,offset_+370,382,65); }
void TimeTrialEndScreen::handleEvent(const SDL_Event& event, bool focused)
{
    host_.setFocused(focused);
    if (!replay_) { host_.handleEvent(event); }
}
void TimeTrialEndScreen::update()
{
    // 0x405070 uses truncation toward zero, not rounding.
    offset_ = int(double(offset_)*double(0.9f)); layout(); host_.update();
}
void TimeTrialEndScreen::setScores(HighScoreTable scores)
{
    if(scores.mode!=HighScoreMode::TimeTrial) { throw std::invalid_argument("Time Trial results require a time table"); }
    scores_=std::move(scores);
}
void TimeTrialEndScreen::draw(SDL_Point recoil)
{
    drawPanel(recoil);
    drawReplay();
}
void TimeTrialEndScreen::drawReplay()
{
    // Native Replay is a separate root widget, drawn after Game::Draw returns
    // and resets its legacy translation (0x40FC16 / WidgetManager 0x47A8E8).
    host_.draw(renderer_);
}
void TimeTrialEndScreen::drawPanel(SDL_Point recoil)
{
    SdlUiGraphics g(renderer_,150+recoil.x,offset_+recoil.y);
    g.ClipRect(-recoil.x,-offset_-recoil.y,490,480);
    g.drawImageBox(background_.texture(),background_.bounds(),{10,0,480,480});
    const auto text = [&](const std::string& value, int x, int baseline, SDL_Color color, const SdlUiFont& font) {
        g.SetFont(&font); g.SetColor({0,0,0,255}); g.DrawString(value,x+2,baseline+2);
        g.SetColor(color); g.DrawString(value,x,baseline);
    };
    const auto value=stats_.score();
    const auto time=stats_.timeText();
    const std::array<std::pair<std::string,std::string>,5> rows{{
        {properties_.string("GAME_TIME"),time},
        {properties_.string("ROWS_CLEARED"),std::to_string(stats_.maxRows)},
        {properties_.string("EGGS_BROKEN"),std::to_string(stats_.broken)},
        {properties_.string("EGGS_DROPPED"),std::to_string(stats_.dropped)},
        {properties_.string("FINAL_SCORE"),time}}};
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const int baseline = 65+20*int(i);
        const SDL_Color color = i == 0 || i == 4 ? SDL_Color{255,255,255,255} : SDL_Color{230,230,255,255};
        text(rows[i].first,225,baseline,color,small_);
        text(rows[i].second,437-small_.StringWidth(rows[i].second),baseline,color,small_);
    }
    text("RANK -",225,185,{255,200,200,255},large_);
    text(properties_.stringArray("gScoreNames")[TimeTrialEndStats::rank(value)],225,208,{200,255,200,255},large_);
    const std::string title = "TIME TRIAL HIGH SCORES";
    text(title,245-large_.StringWidth(title)/2,260,{255,255,255,255},large_);
    g.SetFont(&small_); g.SetColor({0,0,0,100}); g.FillRect(56,268,388,94);
    for (std::size_t i = 0; i < 5; ++i) {
        const auto score = scores_.valueText(i); const int y = 282+int(i)*(small_.height()-2);
        text(scores_.entries[i].name,60,y,{255,255,255,255},small_);
        text(score,438-small_.StringWidth(score),y,{255,255,255,255},small_);
    }
}
