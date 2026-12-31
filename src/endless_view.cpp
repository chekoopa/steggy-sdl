#include "endless_view.h"

namespace {
CommonFieldFrame frame(EndlessRuntime& r)
{
    auto f = makeCommonFieldFrame(r,r.field().width,r.field().center,
        r.motion().phase()!=EndlessMotion::Phase::Playing,r.motion().gameOverAlpha());
    f.chargeSwap=r.activeChargeSwap(); f.whirleys=&r.whirleys();
    f.genericScore=r.score();f.scorePopups=&r.scorePopups();
    f.whiteBackground=r.bombFlash() && r.bombFlash()->bomb();
    // Endless paints the outer GameOver label after the common controller.
    f.gameOverAlpha=0;
    return f;
}
}
EndlessView::EndlessView(SDL_Renderer* renderer,const ImageLoader& resources)
    : common_(renderer,resources),inchy_(renderer,resources),gameOver_(renderer,resources.load("images/gameover")),
      bolt_(renderer,resources.load("images/bolt")) {}
void EndlessView::configureScore(EndlessRuntime& r) {
    r.setScoreMeasure([this](const std::string& text) { return common_.measureScoreText(text); });
}
void EndlessView::draw(EndlessRuntime& r,int x,int y,const std::function<void(SDL_Point)>& drawResults)
{
    auto f=frame(r);SDL_Point recoil{};
    f.drawOffset=[&] { const auto xy=r.takeDrawOffset();recoil={xy.first,xy.second};return xy; };
    f.beforeMenuOverlap=[&](SdlUiGraphics& g) {
        if(r.bombFlash() && r.bombFlash()->visible()) {
            const auto size=bolt_.bounds();bolt_.draw(g,255-size.w/2,350-size.h/2);
        }
    };
    f.afterCommon=[&](SdlUiGraphics& g) {
        if(drawResults) { drawResults(recoil); }
        if(r.isTutorial() || r.motion().phase()!=EndlessMotion::Phase::GameOver) { return; }
        inchy_.draw(g,40,60,InchyIntroKind::GameOver,r.gameOverTicks());
        if(drawResults || !r.motion().gameOverAlpha()) { return; }
        const auto bounds=gameOver_.bounds();const int cx=250-bounds.w/2,cy=240-bounds.h/2;
        const auto alpha=Uint8(r.motion().gameOverAlpha());
        gameOver_.drawRegion(g,bounds,cx+3,cy+3,{0,0,0,alpha});
        gameOver_.drawRegion(g,bounds,cx,cy,{255,255,255,alpha});
    };
    common_.draw(f,x,y);
}
std::optional<EggCellPosition> EndlessView::aimHint(const EndlessRuntime& r,int y) const
{
    // The adapter contains draw-only references; the query remains passive.
    auto f=frame(const_cast<EndlessRuntime&>(r)); return common_.aimHint(f,y);
}
