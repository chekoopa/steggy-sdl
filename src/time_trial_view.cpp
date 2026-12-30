#include "time_trial_view.h"
#include <cmath>
#include <cstdio>
#include <limits>
#include <stdexcept>

namespace {
CommonFieldFrame frame(TimeTrialRuntime& r)
{
    CommonFieldFrame f{r.field().grid,r.field().dynamites,r.shots(),r.tank(),nullptr,r.bonuses(),r.debris(),
        r.fallingEggs(),r.explosions(),r.shells(),r.fallingDynamites()};
    f.width=r.field().width; f.center=r.field().center; f.aimAngle=r.aimAngle();
    f.dangerLineY=250;
    f.dangerTicks=r.dangerTicks(); f.flash=r.flash(); f.lost=r.won();
    f.panicEnabled=false; // 0x412090: game+329 stays zero even below the line.
    f.paused=r.paused(); f.tutorial=r.isTutorial(); f.bonusTarget=r.bonusTarget();
    f.hideTutorialPause=true;
    // 0x412750 calls the common Draw without either recoil or MT shake.
    f.drawOffset=[] { return std::pair<int,int>{0,0}; };
    return f;
}
}
std::string timeTrialTimerText(std::int64_t ticks)
{
    if(ticks>0 || ticks<std::numeric_limits<std::int32_t>::min()) {
        throw std::invalid_argument("Time Trial timer exceeds native signed range");
    }
    // 0x434F00: IMUL -1374389535; signed high dword >>5, then sign correction.
    // A negative timer has a nonnegative product, allowing the two shifts
    // to be combined while preserving the original signed multiplication.
    const auto seconds=(std::uint64_t(-ticks)*1374389535u)>>37;
    return std::to_string(seconds/60)+":"+(seconds%60<10 ? "0" : "")+std::to_string(seconds%60);
}
std::string timeTrialRowsText(float lastRow,bool won)
{
    if(won) { return "0"; }
    if(!std::isfinite(lastRow) || lastRow < -1 || lastRow > 99) {
        throw std::invalid_argument("Time Trial row counter exceeds native grid");
    }
    char text[16]{}; std::snprintf(text,sizeof(text),"%.0f",double(lastRow)+1.0); return text;
}
TimeTrialView::TimeTrialView(SDL_Renderer* renderer,const ImageLoader& resources)
    : common_(renderer,resources),inchy_(renderer,resources),rows_(renderer,resources.load("images/RowsToGo")),
      cleared_(renderer,resources.load("images/cleared")),score_(renderer,resources.load("images/scorefont")),
      font_(renderer,BitmapFont::load(resources,"data/whitefontsmall.txt")),
      promptFont_(renderer,BitmapFont::load(resources,"data/whitefont.txt")),
      properties_(Properties::parse(resources.readText("properties/default.xml")))
{
    if(score_.bounds().w!=187 || score_.bounds().h!=39) {
        throw std::runtime_error("Unsupported Time Trial timer atlas geometry");
    }
}
void TimeTrialView::timer(SdlUiGraphics& screen,std::int64_t ticks)
{
    const auto text=timeTrialTimerText(ticks); int x=124-int(text.size())*15;
    for(const char digit:text) {
        const int index=digit==':' ? 10 : digit-'0';
        screen.DrawImage(score_.texture(),{index*17,0,17,39},x,62); x+=15;
    }
}
void TimeTrialView::rowCounter(SdlUiGraphics& field,const TimeTrialRuntime& r)
{
    // 0x412AD0: RowsToGo replaces Kroney after the common foreground.
    rows_.draw(field,402,273);
    const auto text=timeTrialRowsText(r.field().grid.lastRow,r.won());
    field.SetFont(&font_); field.SetColor({255,255,255,255});
    field.DrawString(text,461-font_.StringWidth(text),332);
}
void TimeTrialView::draw(TimeTrialRuntime& r,int x,int y,const std::function<void()>& drawResults)
{
    auto f=frame(r);
    f.sidebarScore=[&](SdlUiGraphics& g) { timer(g,r.elapsedTicks()); };
    f.afterClock=[&](SdlUiGraphics& g) { rowCounter(g,r); r.recordRowsDraw(); };
    f.afterCommon=[&](SdlUiGraphics& g) {
        prompt(g,r);
        if(drawResults) { drawResults(); }
        if(!r.won()) { return; }
        // 0x404628 draws game+324 last in the common scene; Time Trial then
        // paints Cleared over it. Native mode2 shares the existing end animation.
        inchy_.draw(g,40,60,InchyIntroKind::GameOver,r.winTicks());
        if(drawResults || !r.winAlpha()) { return; }
        const auto bounds=cleared_.bounds(); const int cx=250-bounds.w/2,cy=220-bounds.h/2;
        const auto alpha=Uint8(r.winAlpha());
        cleared_.drawRegion(g,bounds,cx+3,cy+3,{0,0,0,alpha});
        cleared_.drawRegion(g,bounds,cx,cy,{255,255,255,alpha});
    };
    common_.draw(f,x,y);
}
void TimeTrialView::prompt(SdlUiGraphics& g,const TimeTrialRuntime& r)
{
    // Common instruction controller 0x432090 follows the mixed scene and
    // pause label. Tutorial suppresses this controller's text, not Cleared.
    if(r.isTutorial() || r.scriptGates().inputBlocked580==1 || !r.promptAlpha()) { return; }
    g.SetFont(&promptFont_);
    const auto alpha=Uint8(r.promptAlpha());
    const auto first=properties_.string("CLEAR_ALL_THE_EGGS"),second=properties_.string("AS_FAST_AS_YOU_CAN");
    const int firstX=250-promptFont_.StringWidth(first)/2,secondX=250-promptFont_.StringWidth(second)/2;
    g.SetColor({0,0,0,alpha}); g.DrawString(first,firstX+2,342); g.DrawString(second,secondX+2,362);
    g.SetColor({0,200,255,alpha}); g.DrawString(first,firstX,340); g.DrawString(second,secondX,360);
}
std::optional<EggCellPosition> TimeTrialView::aimHint(const TimeTrialRuntime& r,int y) const
{
    auto f=frame(const_cast<TimeTrialRuntime&>(r)); return common_.aimHint(f,y);
}
