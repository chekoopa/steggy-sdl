#pragma once
#include "endless_shots.h"
#include "egg_effects.h"
#include "grid_objects.h"
#include "tank.h"
#include "kroney.h"
#include "timed_bonuses.h"
#include "whirley.h"
#include "aim_guide.h"
#include "ui_bridge.h"
#include <functional>
#include <map>

// Borrowed game state for the common 0x4044A0 field and actor drawing. Each
// actual game supplies its own state; this frame owns no simulation or clocks.
struct CommonFieldFrame {
    const StompedGrid& grid;
    const GridDynamites& dynamites;
    EndlessShots& shots;
    const Tank& tank;
    const Kroney* kroney;
    const TimedBonuses& bonuses;
    const EggDebris& debris;
    const std::vector<FallingEgg>& fallingEggs;
    const std::vector<EggExplosion>& explosions;
    const std::vector<EggShellFragment>& shells;
    const std::vector<FallingDynamite>& fallingDynamites;
    int width=490, center=250, aimAngle=0, dangerLineY=352;
    unsigned dangerTicks=0, gameOverAlpha=0;
    bool flash=false, lost=false, paused=false, tutorial=false, chargeSwap=false;
    bool panicEnabled=true; // Native game+329, separate from the grid's danger counter.
    bool whiteBackground=false;
    std::pair<int,int> bonusTarget{};
    std::function<int()> drawRecoil{};
    std::function<std::pair<int,int>()> drawOffset{};
    const std::vector<Whirley>* whirleys=nullptr;
    bool menuOverlapAfterClock=false;
    bool hideTutorialGameOver=true;
    bool hideTutorialPause=false;
    std::optional<std::int32_t> genericScore={};
    const std::vector<ScorePopup>* scorePopups=nullptr;
    std::function<void(SdlUiGraphics&)> beforeWalls{}, afterClock{}, sidebar{}, sidebarScore{}, afterCommon{};
    std::function<void(SdlUiGraphics&)> beforeMenuOverlap{};
    const std::vector<Whirley>& carriers() const {
        static const std::vector<Whirley> empty;
        return whirleys ? *whirleys : empty;
    }
};

template<class Game>
CommonFieldFrame makeCommonFieldFrame(Game& r,int width,int center,bool lost,unsigned alpha)
{
    CommonFieldFrame f{r.field().grid,r.field().dynamites,r.shots(),r.tank(),&r.kroney(),r.bonuses(),r.debris(),
        r.fallingEggs(),r.explosions(),r.shells(),r.fallingDynamites()};
    f.width=width; f.center=center; f.aimAngle=r.aimAngle(); f.dangerTicks=r.dangerTicks();
    f.gameOverAlpha=alpha; f.flash=r.flash(); f.lost=lost; f.paused=r.paused(); f.tutorial=r.isTutorial();
    f.bonusTarget=r.bonusTarget(); f.drawRecoil=[&r] { return r.takeDrawRecoil(); };
    return f;
}

class CommonFieldView {
public:
    CommonFieldView(SDL_Renderer*,const ImageLoader&);
    void update(bool lightbulb) { aim_.update(lightbulb); }
    void reset() { aim_=AimGuide{}; }
    void draw(CommonFieldFrame&,int pointerX,int pointerY);
    void drawSidebar(const CommonFieldFrame&);
    std::pair<int,int> measureScoreText(const std::string& text) const { return {font_.layout(text).width,font_.height()}; }
    std::optional<EggCellPosition> aimHint(const CommonFieldFrame&,int pointerY) const;
private:
    void drawSceneEffects(const CommonFieldFrame&,SdlUiGraphics&);
    UiImage& image(const char* name) { return images_.at(name); }
    SDL_Renderer* renderer_;
    std::map<std::string,UiImage> images_;
    std::vector<UiImage> shellAtlases_;
    AimGuide aim_;
    EggShake shake_{12345};
    BitmapFont font_;
    TextRenderer text_;
};
