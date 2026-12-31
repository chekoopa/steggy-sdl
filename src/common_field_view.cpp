#include "common_field_view.h"
#include <algorithm>
#include <variant>
#include <type_traits>
#include <stdexcept>
#include "whirley.h"

CommonFieldView::CommonFieldView(SDL_Renderer* renderer, const ImageLoader& resources)
    : renderer_(renderer), font_(BitmapFont::load(resources,"data/AnnounceFont.txt")), text_(renderer,font_)
{
    for (const auto* name : {"sidebar","scorefont","jungleback","eggsheet","bomb","sparksheet","dynamitesheet",
        "bonus(egg)sheet","bonus(view)sheet","leftwall","rightwall","rope","foot","ceiling","slingshot","rubberband","handsheet",
        "steggy","steggyterror","alert","tanksheet","tankeyesheet","tankmouthsheet","tankterror","tanksweat",
        "textballoons","textwords","eggpilesheet","menuoverlap","sidebarbuttons","pausebuttons","gameover","aimx",
        "kroneysheet","kroneyhourglasssheet","kroneysandtopsheet","kroneysandbottomsheet","kroneyfacesheet","kroneyflipsheet",
        "boomsheet","yolksheet","eggwhite","wowstarsheet","babysheet","whirleysheet","whirleyalarm"}) {
        images_.emplace(name,UiImage(renderer,resources.load(std::string("images/")+name,std::string(name) != "pausebuttons")));
    }
    if (image("boomsheet").bounds().w != 704 || image("boomsheet").bounds().h != 246 ||
        image("yolksheet").bounds().w != 74 || image("yolksheet").bounds().h != 60 ||
        image("eggwhite").bounds().w != 10 || image("eggwhite").bounds().h != 10 ||
        image("wowstarsheet").bounds().w != 60 || image("wowstarsheet").bounds().h != 11 ||
        image("babysheet").bounds().w != 192 || image("babysheet").bounds().h != 64 ||
        image("bonus(view)sheet").bounds().w != 330 || image("bonus(view)sheet").bounds().h != 34 ||
        image("whirleysheet").bounds().w != 360 || image("whirleysheet").bounds().h != 240 ||
        image("whirleyalarm").bounds().w != 100 || image("whirleyalarm").bounds().h != 100) {
        throw std::runtime_error("Unsupported Endless effect atlas geometry");
    }
    const auto eggPixels = resources.load("images/eggsheet");
    for (unsigned piece = 0; piece < 4; ++piece) {
        shellAtlases_.emplace_back(renderer,makeEggShellAtlas(eggPixels,resources.load("images/crackmask"+std::to_string(piece+1),false)));
    }
}
void CommonFieldView::drawSidebar(const CommonFieldFrame& runtime)
{
    SdlUiGraphics screen(renderer_);
    image("sidebar").draw(screen,0,0);
    if (runtime.sidebarScore) { runtime.sidebarScore(screen); }
    else if (runtime.genericScore) {
        // 0x434F49 uses signed decimal, 17px glyphs and 15px advance.
        const auto digits=std::to_string(*runtime.genericScore);int x=124-int(digits.size())*15;
        for(const char digit:digits) {
            if(digit>='0'&&digit<='9') { screen.DrawImage(image("scorefont").texture(),{(digit-'0')*17,0,17,39},x,62); }
            x+=15;
        }
    }
    else { screen.DrawImage(image("scorefont").texture(),{0,0,17,39},109,62); }
    screen.DrawImage(image("sidebarbuttons").texture(),{0,0,102,52},24,148);
    screen.DrawImage(image("sidebarbuttons").texture(),{0,53,97,29},26,414);
    screen.DrawImage(image("pausebuttons").texture(),{runtime.paused ? 50 : 0,0,25,24},98,285);
    // Sidebar Resize/Draw: the disk is visible in Tutorial, but native
    // ButtonDepress ignores Save while app+4244 is set (0x435A25).
    if (runtime.tutorial) { screen.DrawImage(image("pausebuttons").texture(),{100,0,25,24},32,285); }
    // The standalone diagnostic has no Options owner; dim the label already
    // painted into SideBar rather than presenting it as an active control.
    screen.SetColor({0,0,0,150}); screen.FillRect(31,243,91,34);
    if (runtime.sidebar) { runtime.sidebar(screen); }
}
void CommonFieldView::draw(CommonFieldFrame& runtime, int pointerX, int pointerY)
{
    SdlUiGraphics screen(renderer_);
    drawSidebar(runtime);
    const auto offset=runtime.drawOffset ? runtime.drawOffset() : std::make_pair(0,runtime.drawRecoil());
    const int dx=offset.first,recoil=offset.second;
    SdlUiGraphics field(renderer_,150+dx,recoil); field.ClipRect(-dx,-recoil,490,480);
    if(runtime.whiteBackground) { field.SetColor({255,255,255,255});field.FillRect(0,0,490,480); }
    else { image("jungleback").draw(field,0,0); }
    const auto& grid = runtime.grid;
    const int width = runtime.width, left = 250-width/2;
    const bool lost = runtime.lost;
    const bool panic = runtime.panicEnabled && runtime.dangerTicks != 0;
    const auto bonus = [&](SdlUiGraphics& g, unsigned type, int x, int y) {
        if (type >= 1 && type <= 10) { g.DrawImage(image("bonus(egg)sheet").texture(),{int(type-1)*26,0,26,29},x-13,y-14); }
    };
    int last = int(grid.lastRow);
    if (runtime.dangerTicks && runtime.flash && !grid.serializedTail[21]) {
        last = std::clamp((int(double(runtime.dangerLineY)-double(grid.originY))+16)/33,-1,99);
    }
    for (int row = 0; row <= last; ++row) { for (int col = 0; col < width/33+1; ++col) {
        const auto word = grid.cell(col,row), type = word&255;
        if (type < 1 || type > 19) { continue; }
        const auto jitter = word&0x100 ? shake_.nextOffset() : std::pair<int,int>{0,0};
        if (const auto* d = runtime.dynamites.at({col,row})) {
            const auto xy = GridDynamites::world(*d,grid,width);
            field.DrawImage(image("dynamitesheet").texture(),{int(d->frame)*48,0,48,48},xy.first+jitter.first-24,xy.second+jitter.second-24);
            field.DrawImage(image("sparksheet").texture(),{int(d->spark)*11,0,11,11},
                int(double(xy.first)+double(d->vx)*29.0)+jitter.first-5,int(double(xy.second)+double(d->vy)*29.0)+jitter.second-5);
        }
        const int x = left+16+col*33+(row%2 ? 16 : 0)+jitter.first, y = int(grid.originY)+row*33+jitter.second;
        field.DrawImage(image("eggsheet").texture(),{int(type-1)*35,0,35,39},x-17,y-19); bonus(field,(word>>9)&15,x,y);
    } }
    if (grid.originY > 0) {
        const int edge = int(double(grid.originY)-16.0), footBottom = edge-(grid.serializedTail[28] ? 20 : 0);
        if (footBottom >= 0) { auto& foot = image("foot"); field.drawImageStretched(foot.texture(),foot.bounds(),left,footBottom-480,width,480); }
        if (grid.serializedTail[28]) { for (int x = left; x < left+width; x += 49) { image("ceiling").draw(field,x,edge-22); } }
    }
    for (int x = left; x < left+width; x += 26) { image("rope").draw(field,x,runtime.dangerLineY+33); }
    if (!lost && !runtime.chargeSwap) {
        auto polygon = AimGuide::shortArrow(250,runtime.aimAngle,pointerX,pointerY);
        std::optional<EggCellPosition> hint;
        const bool extended = aim_.extended(pointerY);
        if (extended) {
            const auto trace = EggFlight::launch(250,runtime.aimAngle,1).traceAim(grid,width,250,aim_.cutoff(pointerY),[&](int x, int y, bool) {
                for (const auto& bird : runtime.carriers()) { const auto kind = bird.previewProbe(x,y); if (kind) { return int(kind); } } return 0;
            });
            aim_.recordEnd(trace.endY,pointerY);
            polygon = AimGuide::reflectedStrip(trace); hint = trace.landing;
        }
        const auto paint = [&](SdlUiGraphics& g) {
            std::vector<SDL_Point> points; for (const auto p : polygon) { points.push_back({p.x,p.y}); }
            g.fillPolygon(points,{Uint8(aim_.red()),Uint8(aim_.cyan()),Uint8(aim_.cyan()),120});
            if (hint) {
                const int x = left+hint->column*33+(hint->row%2 ? 16 : 0)+16;
                const int y = int(double(grid.originY)+hint->row*33);
                auto& cross = image("aimx"); cross.draw(g,x-cross.bounds().w/2,y-cross.bounds().h/2);
            }
        };
        if (extended) {
            SdlUiGraphics clipped(renderer_,150+dx,recoil); clipped.ClipRect(left,0,width,480); paint(clipped);
        } else { paint(field); }
    }
    const auto sprite = [&](SdlUiGraphics& g, unsigned type, unsigned item, float x, float y, float& spark) {
        if (!type) { image("bomb").draw(g,int(x)-39,int(y)-50); }
        else { g.DrawImage(image("eggsheet").texture(),{int(type-1)*35,0,35,39},int(x)-17,int(y)-19); }
        bonus(g,item,int(x),int(y));
        if (!type) {
            spark = float(double(spark)+0.2); if (spark >= 3) { spark = 0; }
            g.DrawImage(image("sparksheet").texture(),{int(spark)*11,0,11,11},int(x-23.f)-5,int(y-30.f)-5);
        }
    };
    for (const auto& egg : runtime.fallingEggs) {
        if (!egg.sceneOrder && egg.type() < 50) { float unused = 0; sprite(field,egg.type(),egg.bonus(),egg.x(),egg.y(),unused); }
    }
    auto& shots = runtime.shots;
    for (auto& f : shots.flightsForDraw()) { if (!f.foreground) { sprite(field,f.egg.type(),f.egg.bonus(),f.egg.x(),f.egg.y(),f.spark); } }
    const int slingClip = double(grid.originY)+image("slingshot").bounds().h/2 > 432 ? int(double(grid.originY)+image("slingshot").bounds().h/2) : 0;
    if (slingClip < 480) {
        SdlUiGraphics clipped(renderer_,150+dx,recoil); clipped.ClipRect(0,slingClip,490,480-slingClip);
        image("slingshot").draw(clipped,250-image("slingshot").bounds().w/2,432-image("slingshot").bounds().h/2);
        if (shots.loaded()) { const auto& e = *shots.loaded(); sprite(clipped,e.type(),e.bonus(),e.x(),e.y(),shots.loadedSparkForDraw()); }
    }
    for (auto& f : shots.flightsForDraw()) { if (f.foreground) { sprite(field,f.egg.type(),f.egg.bonus(),f.egg.x(),f.egg.y(),f.spark); } }
    if (slingClip < 480) {
        SdlUiGraphics clipped(renderer_,150+dx,recoil); clipped.ClipRect(0,slingClip,490,480-slingClip);
        const auto loaded = shots.loaded() ? std::optional<SlingshotMotion::EggPosition>{{shots.loaded()->x(),shots.loaded()->y()}} : std::nullopt;
        std::optional<SlingshotMotion::EggPosition> flying;
        for (const auto& f : shots.flights()) { if (shots.bandFlight() == f.id) { flying = {{f.egg.x(),f.egg.y()}}; break; } }
        const auto bands = [&](const auto& segments) { for (const auto& segment : segments) { for (const auto p : rasterBand(segment)) { image("rubberband").draw(clipped,p.x,p.y-6); } } };
        bands(shots.launcher().loadedBands(250,loaded));
        const auto hand = shots.launcher().hand(loaded);
        clipped.DrawImage(image("handsheet").texture(),{int(hand.frame)*81,0,81,118},hand.x-40,hand.y-59);
        bands(shots.launcher().releasedBands(250,flying));
    }
    if (runtime.beforeWalls) { runtime.beforeWalls(field); }
    image("leftwall").draw(field,left-56,0); image("rightwall").draw(field,250+width/2-30,0);
    const int actorClip = grid.originY > 372 ? int(grid.originY) : 0;
    if (actorClip < 480) {
        SdlUiGraphics clipped(renderer_,150+dx,recoil); clipped.ClipRect(0,actorClip,490,480-actorClip);
        auto& feeder = shots.feederForDraw();
        for (auto* egg : {&feeder.held(),&feeder.thrown()}) { if (*egg) { auto& e = **egg; sprite(clipped,e.egg.type,e.egg.bonus,e.x,e.y,e.spark); } }
        image(panic ? "steggyterror" : "steggy").draw(clipped,74,int(feeder.bodyOffset()+372));
    }
    if (panic && shots.feeder().alertVisible() && !lost) { image("alert").draw(field,151,int(shots.feeder().bodyOffset()+360)); }
    const int tankY = Tank::centerY(grid.originY);
    if (panic) {
        image("tankterror").draw(field,316,tankY-61);
        if (shots.feeder().alertVisible()) { image("tanksweat").draw(field,341,tankY-77); }
    } else {
        const auto& tank = runtime.tank;
        field.DrawImage(image("tanksheet").texture(),{int(tank.pose())*108,0,108,122},316,tankY-61);
        if (tank.pose() == Tank::Pose::Idle) { field.DrawImage(image("tankeyesheet").texture(),{int(tank.eyes())*14,0,14,13},342,tankY-21); }
        else if (tank.pose() == Tank::Pose::Speaking) {
            field.DrawImage(image("tankmouthsheet").texture(),{int(tank.mouth())*17,0,17,19},333,tankY-12);
            field.DrawImage(image("textballoons").texture(),{120,0,120,71},370,tankY-75);
            field.DrawImage(image("textwords").texture(),{int(tank.wordFrame())*83,0,83,32},388,tankY-62);
        }
    }
    for (int x : {-22,-172}) { field.DrawImage(image("eggpilesheet").texture(),{217,0,217,95},x,389); }
    for (int x : {330,480}) { field.DrawImage(image("eggpilesheet").texture(),{0,0,217,95},x,400); }
    // Common Draw 0x404660: active icons precede the fixed MenuOverlap and
    // Endless's Kroney. Collections remain in the later mixed scene list.
    const auto target = runtime.bonusTarget;
    for (const auto& effect : runtime.bonuses.effects()) {
        if (effect.visible) {
            const auto point = runtime.bonuses.orbitPosition(effect,target.first,target.second);
            field.DrawImage(image("bonus(view)sheet").texture(),{int(effect.type-1)*33,0,33,34},point.first,point.second);
        }
    }
    if(runtime.beforeMenuOverlap) { runtime.beforeMenuOverlap(field); }
    if (!runtime.menuOverlapAfterClock) { image("menuoverlap").draw(screen,150,0); }
    // Endless::Draw 0x40D0A0 draws Kroney after the common field foreground.
    if (runtime.kroney) {
    const auto& clock = *runtime.kroney; const int frame = int(clock.frame());
    const int rightEdge = runtime.center+width/2;
    if (clock.phase() == Kroney::Phase::Flip) {
        field.DrawImage(image("kroneyflipsheet").texture(),{frame%5*154,frame/5*196,154,196},rightEdge+2-77,int(clock.bodyY()+12)-98);
    } else {
        field.DrawImage(image("kroneysheet").texture(),{frame*82,0,82,130},rightEdge+11-41,int(clock.bodyY()-4)-65);
        field.DrawImage(image("kroneyhourglasssheet").texture(),{frame*42,0,42,66},rightEdge+11-21,int(clock.bodyY()+14)-33);
        const int top = int(31.0*clock.sandFraction()), bottom = int(36.0*(1.0-clock.sandFraction()));
        if (top < 31) { field.DrawImage(image("kroneysandtopsheet").texture(),{frame*42,top,42,31-top},rightEdge-10,int(double(clock.bodyY())-19.0+top)); }
        if (bottom < 36) { field.DrawImage(image("kroneysandbottomsheet").texture(),{frame*42,bottom,42,36-bottom},rightEdge-10,int(double(clock.bodyY())+11.0+bottom)); }
        field.DrawImage(image("kroneyfacesheet").texture(),{frame*29,clock.faceAt5580() ? 43 : 0,29,43},rightEdge-28-14,int(clock.bodyY()-15)-21);
        const float warningY = float(double(clock.bodyY())-4.0-50.0);
        if (clock.ringingPose()) { image("whirleyalarm").draw(field,rightEdge-59-50,int(warningY)-50); }
        if (clock.alertVisible()) {
            field.DrawImage(image("textballoons").texture(),{0,0,120,71},rightEdge-59-60,int(warningY)-35);
            field.DrawImage(image("textwords").texture(),{(clock.alternateAlarm43() ? 5 : 0)*83,0,83,32},rightEdge-60-41,
                int(float(double(clock.bodyY())-4.0-50.0-6.0))-16);
        }
    }
    }
    if (runtime.afterClock) { runtime.afterClock(field); }
    if (runtime.menuOverlapAfterClock) { image("menuoverlap").draw(screen,150,0); }
    // 0x4045FD calls Endless's game+588 list after Kroney and before the
    // generic particle lists. Draw's carried egg center intentionally differs
    // from Whirley's collision center (+/-8,+38 versus +/-11,+48).
    constexpr SDL_Point carryOffsets[] = {{0,0},{-1,1},{-2,2},{-3,2},{-4,2},{-3,2},
        {-3,1},{-3,1},{-3,0},{-3,0},{-2,0},{-1,0}};
    for (const auto& whirley : runtime.carriers()) {
        if (!whirley.alive()) { continue; }
        const int frame = int(whirley.frame());
        const bool left = whirley.vx() < 0;
        if (whirley.phase() != Whirley::Phase::Shot) {
            const auto offset = carryOffsets[frame];
            const float x = float(left ? double(whirley.x())+offset.x+8.0 : double(whirley.x())-8.0-offset.x);
            const float y = float(double(whirley.y())+offset.y+38.0);
            field.DrawImage(image("eggsheet").texture(),{int(whirley.eggType()-1)*35,0,35,39},int(x)-17,int(y)-19);
        }
        const int index = frame+(left ? 0 : 12);
        field.DrawImage(image("whirleysheet").texture(),{index%6*60,index/6*60,60,60},int(whirley.x())-30,int(whirley.y())-30);
    }
    // Generic game+208 list follows the entire game-specific foreground,
    // including Kroney and MenuOverlap; it precedes GameOver and pause text.
    drawSceneEffects(runtime,field);
    // 0x404DD5 appends common score text to game+232. 0x406D60 draws
    // this list after every game+208 particle and before Pause/GameOver.
    if(runtime.scorePopups) {
        for(const auto& popup:*runtime.scorePopups) {
            const auto layout=font_.layout(popup.text);
            text_.draw(layout,int(double(popup.x)+3.0)+150+dx,int(double(popup.y)+3.0)+recoil,{0,0,0,255});
            text_.draw(layout,int(popup.x)+150+dx,int(popup.y)+recoil,popup.yellow?SDL_Color{255,255,0,255}:SDL_Color{150,150,255,255});
        }
    }
    // 0x40D2A0 suppresses the GameOver label while app+4244 is set.
    // The alpha clock still advances so Tutor can wait for alpha > 50.
    if ((!runtime.tutorial || !runtime.hideTutorialGameOver) && runtime.gameOverAlpha) {
        auto& over = image("gameover"); const int x = 250-over.bounds().w/2, y = 240-over.bounds().h/2;
        const auto alpha = Uint8(runtime.gameOverAlpha);
        over.drawRegion(field,over.bounds(),x+3,y+3,{0,0,0,alpha}); over.drawRegion(field,over.bounds(),x,y,{255,255,255,alpha});
    }
    if (runtime.paused && (!runtime.tutorial || !runtime.hideTutorialPause)) {
        const auto layout = font_.layout("Paused"); const int x = 250-layout.width/2+150+dx;
        text_.draw(layout,x+4,404+recoil,{0,0,0,255}); text_.draw(layout,x,400+recoil,{255,255,0,255});
    }
    if (runtime.afterCommon) { runtime.afterCommon(field); }
}

void CommonFieldView::drawSceneEffects(const CommonFieldFrame& runtime, SdlUiGraphics& field)
{
    using Particle = std::variant<const EggExplosion*,const EggWowStar*,const EggYolk*,const EggHatchling*,
        const EggWhiteDrop*,const EggShellFragment*,const FallingDynamite*,const FallingEgg*,const TimedBonusCollection*>;
    const auto& debris = runtime.debris;
    std::vector<std::pair<std::uint64_t,Particle>> ordered;
    const auto append = [&](const auto& particles) {
        for (const auto& p : particles) { ordered.emplace_back(p.drawOrder,&p); }
    };
    append(runtime.explosions); append(debris.stars); append(debris.yolks); append(debris.hatchlings);
    append(debris.whites); append(runtime.shells); append(runtime.fallingDynamites);
    append(runtime.bonuses.collections());
    for (const auto& egg : runtime.fallingEggs) { if (egg.sceneOrder) { ordered.emplace_back(*egg.sceneOrder,&egg); } }
    std::sort(ordered.begin(),ordered.end(),[](const auto& a, const auto& b) { return a.first < b.first; });
    for (const auto& entry : ordered) {
        std::visit([&](const auto* p) {
            using T = std::remove_cv_t<std::remove_pointer_t<decltype(p)>>;
            if constexpr (std::is_same_v<T,EggExplosion>) {
                const int frame = int(p->frame());
                const SDL_Rect source{frame%8*88,frame/8*123,88,123};
                if (p->large) {
                    const int x = int(p->x-75.f), y = int(p->y-100.f);
                    field.drawImageStretched(image("boomsheet").texture(),source,x,y,int(p->x+75.f)-x,int(p->y+100.f)-y);
                } else { field.DrawImage(image("boomsheet").texture(),source,int(p->x)-44,int(p->y)-61); }
            } else if constexpr (std::is_same_v<T,EggWowStar>) {
                const SDL_Rect source{int(p->frame)*12,0,12,11};
                field.DrawImage(image("wowstarsheet").texture(),source,int(double(p->x)-p->vx)-6,int(double(p->y)-p->vy)-5);
                field.DrawImage(image("wowstarsheet").texture(),source,int(p->x)-6,int(p->y)-5);
            } else if constexpr (std::is_same_v<T,EggYolk>) {
                field.DrawImage(image("yolksheet").texture(),{int(p->frame)*37,0,37,60},int(p->x)-18,int(p->y)-30);
            } else if constexpr (std::is_same_v<T,EggHatchling>) {
                field.DrawImage(image("babysheet").texture(),{int(p->frame)*64,0,64,64},int(p->x)-32,int(p->y)-32);
            } else if constexpr (std::is_same_v<T,EggWhiteDrop>) { image("eggwhite").draw(field,int(p->x)-5,int(p->y)-5); }
            else if constexpr (std::is_same_v<T,EggShellFragment>) {
                field.DrawImage(shellAtlases_.at(p->quadrant).texture(),{int(p->type-1)*35,0,35,39},int(p->x)-17,int(p->y)-19);
            } else if constexpr (std::is_same_v<T,FallingDynamite>) {
                field.DrawImage(image("dynamitesheet").texture(),{int(p->frame)*48,0,48,48},int(p->x)-24,int(p->y)-24);
            } else if constexpr (std::is_same_v<T,FallingEgg>) {
                if (p->type() >= 1 && p->type() <= 19) {
                    field.DrawImage(image("eggsheet").texture(),{int(p->type()-1)*35,0,35,39},int(p->x())-17,int(p->y())-19);
                    if (p->bonus() >= 1 && p->bonus() <= 10) {
                        field.DrawImage(image("bonus(egg)sheet").texture(),{int(p->bonus()-1)*26,0,26,29},int(p->x())-13,int(p->y())-14);
                    }
                }
            } else if constexpr (std::is_same_v<T,TimedBonusCollection>) {
                field.DrawImage(image("bonus(view)sheet").texture(),{int(p->type-1)*33,0,33,34},int(p->x)-16,int(p->y)-17);
            }
        },entry.second);
    }
}

std::optional<EggCellPosition> CommonFieldView::aimHint(const CommonFieldFrame& runtime, int pointerY) const
{
    if (!aim_.extended(pointerY) || runtime.chargeSwap || runtime.lost) { return {}; }
    return EggFlight::launch(250,runtime.aimAngle,1).traceAim(runtime.grid,runtime.width,250,aim_.cutoff(pointerY),[&](int x, int y, bool) {
        for (const auto& bird : runtime.carriers()) { const auto kind = bird.previewProbe(x,y); if (kind) { return int(kind); } } return 0;
    }).landing;
}
