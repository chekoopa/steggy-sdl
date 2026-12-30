#include "endless_view.h"

namespace {
CommonFieldFrame frame(EndlessRuntime& r)
{
    auto f = makeCommonFieldFrame(r,r.field().width,r.field().center,
        r.motion().phase()!=EndlessMotion::Phase::Playing,r.motion().gameOverAlpha());
    f.chargeSwap=r.activeChargeSwap(); f.whirleys=&r.whirleys();
    return f;
}
}
EndlessView::EndlessView(SDL_Renderer* renderer,const ImageLoader& resources) : common_(renderer,resources) {}
void EndlessView::draw(EndlessRuntime& r,int x,int y) { auto f=frame(r); common_.draw(f,x,y); }
std::optional<EggCellPosition> EndlessView::aimHint(const EndlessRuntime& r,int y) const
{
    // The adapter contains draw-only references; the query remains passive.
    auto f=frame(const_cast<EndlessRuntime&>(r)); return common_.aimHint(f,y);
}
