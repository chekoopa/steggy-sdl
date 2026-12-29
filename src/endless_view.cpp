#include "endless_view.h"
#include <algorithm>

EndlessView::EndlessView(SDL_Renderer* renderer, const ImageLoader& resources)
    : renderer_(renderer), font_(BitmapFont::load(resources,"data/AnnounceFont.txt")), text_(renderer,font_)
{
    for (const auto* name : {"sidebar","scorefont","jungleback","eggsheet","bomb","sparksheet","dynamitesheet",
        "bonus(egg)sheet","leftwall","rightwall","rope","foot","ceiling","slingshot","rubberband","handsheet",
        "steggy","steggyterror","alert","tanksheet","tankeyesheet","tankmouthsheet","tankterror","tanksweat",
        "textballoons","textwords","eggpilesheet","menuoverlap","sidebarbuttons","pausebuttons","gameover","aimx",
        "kroneysheet","kroneyhourglasssheet","kroneysandtopsheet","kroneysandbottomsheet","kroneyfacesheet","kroneyflipsheet"}) {
        images_.emplace(name,UiImage(renderer,resources.load(std::string("images/")+name)));
    }
}
void EndlessView::draw(EndlessRuntime& runtime, int pointerX, int pointerY)
{
    SdlUiGraphics screen(renderer_);
    image("sidebar").draw(screen,0,0);
    // Score is not advanced by this diagnostic runtime.
    screen.DrawImage(image("scorefont").texture(),{0,0,17,39},109,62);
    screen.DrawImage(image("sidebarbuttons").texture(),{0,0,102,52},24,148);
    screen.DrawImage(image("sidebarbuttons").texture(),{0,53,97,29},26,414);
    screen.DrawImage(image("pausebuttons").texture(),{runtime.paused() ? 50 : 0,0,25,24},98,285);
    // The standalone diagnostic has no Options owner; dim the label already
    // painted into SideBar rather than presenting it as an active control.
    screen.SetColor({0,0,0,150}); screen.FillRect(31,243,91,34);
    const int recoil = runtime.takeDrawRecoil();
    SdlUiGraphics field(renderer_,150,recoil); field.ClipRect(0,-recoil,490,480);
    image("jungleback").draw(field,0,0);
    const auto& grid = runtime.field().grid;
    const int width = runtime.field().width, left = 250-width/2;
    const bool lost = runtime.motion().phase() != EndlessMotion::Phase::Playing;
    const auto bonus = [&](SdlUiGraphics& g, unsigned type, int x, int y) {
        if (type >= 1 && type <= 10) { g.DrawImage(image("bonus(egg)sheet").texture(),{int(type-1)*26,0,26,29},x-13,y-14); }
    };
    int last = int(grid.lastRow);
    if (runtime.dangerTicks() && runtime.flash() && !grid.serializedTail[21] && !lost) {
        last = std::clamp((int(352.0-double(grid.originY))+16)/33,-1,99);
    }
    for (int row = 0; row <= last; ++row) { for (int col = 0; col < width/33+1; ++col) {
        const auto word = grid.cell(col,row), type = word&255;
        if (type < 1 || type > 19) { continue; }
        const auto jitter = word&0x100 ? shake_.nextOffset() : std::pair<int,int>{0,0};
        if (const auto* d = runtime.field().dynamites.at({col,row})) {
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
    for (int x = left; x < left+width; x += 26) { image("rope").draw(field,x,385); }
    if (!lost) {
        const auto polygon = AimGuide::shortArrow(250,runtime.aimAngle(),pointerX,pointerY);
        std::vector<SDL_Point> points; for (const auto p : polygon) { points.push_back({p.x,p.y}); }
        field.fillPolygon(points,{Uint8(aim_.red()),Uint8(aim_.cyan()),Uint8(aim_.cyan()),120});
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
    for (const auto& egg : runtime.fallingEggs()) {
        float unused = 0; sprite(field,egg.type(),egg.bonus(),egg.x(),egg.y(),unused);
    }
    auto& shots = runtime.shots();
    for (auto& f : shots.flightsForDraw()) { if (!f.foreground) { sprite(field,f.egg.type(),f.egg.bonus(),f.egg.x(),f.egg.y(),f.spark); } }
    const int slingClip = double(grid.originY)+image("slingshot").bounds().h/2 > 432 ? int(double(grid.originY)+image("slingshot").bounds().h/2) : 0;
    if (slingClip < 480) {
        SdlUiGraphics clipped(renderer_,150,recoil); clipped.ClipRect(0,slingClip,490,480-slingClip);
        image("slingshot").draw(clipped,250-image("slingshot").bounds().w/2,432-image("slingshot").bounds().h/2);
        if (shots.loaded()) { const auto& e = *shots.loaded(); sprite(clipped,e.type(),e.bonus(),e.x(),e.y(),shots.loadedSparkForDraw()); }
    }
    for (auto& f : shots.flightsForDraw()) { if (f.foreground) { sprite(field,f.egg.type(),f.egg.bonus(),f.egg.x(),f.egg.y(),f.spark); } }
    if (slingClip < 480) {
        SdlUiGraphics clipped(renderer_,150,recoil); clipped.ClipRect(0,slingClip,490,480-slingClip);
        const auto loaded = shots.loaded() ? std::optional<SlingshotMotion::EggPosition>{{shots.loaded()->x(),shots.loaded()->y()}} : std::nullopt;
        std::optional<SlingshotMotion::EggPosition> flying;
        for (const auto& f : shots.flights()) { if (shots.bandFlight() == f.id) { flying = {{f.egg.x(),f.egg.y()}}; break; } }
        const auto bands = [&](const auto& segments) { for (const auto& segment : segments) { for (const auto p : rasterBand(segment)) { image("rubberband").draw(clipped,p.x,p.y-6); } } };
        bands(shots.launcher().loadedBands(250,loaded));
        const auto hand = shots.launcher().hand(loaded);
        clipped.DrawImage(image("handsheet").texture(),{int(hand.frame)*81,0,81,118},hand.x-40,hand.y-59);
        bands(shots.launcher().releasedBands(250,flying));
    }
    image("leftwall").draw(field,left-56,0); image("rightwall").draw(field,250+width/2-30,0);
    const int actorClip = grid.originY > 372 ? int(grid.originY) : 0;
    if (actorClip < 480) {
        SdlUiGraphics clipped(renderer_,150,recoil); clipped.ClipRect(0,actorClip,490,480-actorClip);
        auto& feeder = shots.feederForDraw();
        for (auto* egg : {&feeder.held(),&feeder.thrown()}) { if (*egg) { auto& e = **egg; sprite(clipped,e.egg.type,e.egg.bonus,e.x,e.y,e.spark); } }
        image(runtime.dangerTicks() ? "steggyterror" : "steggy").draw(clipped,74,int(feeder.bodyOffset()+372));
    }
    if (runtime.dangerTicks() && shots.feeder().alertVisible() && !lost) { image("alert").draw(field,151,int(shots.feeder().bodyOffset()+360)); }
    const int tankY = Tank::centerY(grid.originY);
    if (runtime.dangerTicks()) {
        image("tankterror").draw(field,316,tankY-61);
        if (shots.feeder().alertVisible()) { image("tanksweat").draw(field,341,tankY-77); }
    } else {
        const auto& tank = runtime.tank();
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
    image("menuoverlap").draw(screen,150,0);
    // Endless::Draw 0x40D0A0 draws Kroney after the common field foreground.
    const auto& clock = runtime.kroney(); const int frame = int(clock.frame());
    if (clock.phase() == Kroney::Phase::Flip) {
        field.DrawImage(image("kroneyflipsheet").texture(),{frame%5*154,frame/5*196,154,196},405-77,int(clock.bodyY()+12)-98);
    } else {
        field.DrawImage(image("kroneysheet").texture(),{frame*82,0,82,130},414-41,int(clock.bodyY()-4)-65);
        field.DrawImage(image("kroneyhourglasssheet").texture(),{frame*42,0,42,66},414-21,int(clock.bodyY()+14)-33);
        const int top = int(31.0*clock.sandFraction()), bottom = int(36.0*(1.0-clock.sandFraction()));
        if (top < 31) { field.DrawImage(image("kroneysandtopsheet").texture(),{frame*42,top,42,31-top},393,int(double(clock.bodyY())-19.0+top)); }
        if (bottom < 36) { field.DrawImage(image("kroneysandbottomsheet").texture(),{frame*42,bottom,42,36-bottom},393,int(double(clock.bodyY())+11.0+bottom)); }
        field.DrawImage(image("kroneyfacesheet").texture(),{frame*29,clock.faceAt5580() ? 43 : 0,29,43},375-14,int(clock.bodyY()-15)-21);
    }
    if (runtime.motion().gameOverAlpha()) {
        auto& over = image("gameover"); const int x = 250-over.bounds().w/2, y = 240-over.bounds().h/2;
        const auto alpha = Uint8(runtime.motion().gameOverAlpha());
        over.drawRegion(field,over.bounds(),x+3,y+3,{0,0,0,alpha}); over.drawRegion(field,over.bounds(),x,y,{255,255,255,alpha});
    }
    if (runtime.paused()) {
        const auto layout = font_.layout("Paused"); const int x = 250-layout.width/2+150;
        text_.draw(layout,x+4,404+recoil,{0,0,0,255}); text_.draw(layout,x,400+recoil,{255,255,0,255});
    }
}
