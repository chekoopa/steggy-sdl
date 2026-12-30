#include "endless_view.h"
#include <cmath>
#include <iostream>
#include <memory>
#include <stdexcept>

namespace {
void expect(bool v, const char* message) { if (!v) { throw std::runtime_error(message); } }
using Pixels = std::vector<std::uint32_t>;
void clearBonusPresentation(EndlessRuntime& game)
{
    auto& bonuses = const_cast<TimedBonuses&>(game.bonuses());
    bonuses.clearEffects();
    const_cast<std::vector<TimedBonusCollection>&>(bonuses.collections()).clear();
}
}
int main(int argc, char** argv)
{
    try {
        expect(argc == 3,"Expected data directory and output directory");
        SDL_SetMainReady(); expect(SDL_Init(0) == 0,SDL_GetError());
        struct Quit { ~Quit() { SDL_Quit(); } } quit;
        std::unique_ptr<SDL_Surface,decltype(&SDL_FreeSurface)> surface(SDL_CreateRGBSurfaceWithFormat(0,640,480,32,SDL_PIXELFORMAT_ARGB8888),SDL_FreeSurface);
        expect(bool(surface),SDL_GetError());
        std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)> renderer(SDL_CreateSoftwareRenderer(surface.get()),SDL_DestroyRenderer);
        expect(bool(renderer),SDL_GetError());
        const ImageLoader resources(std::filesystem::u8path(argv[1]));
        const auto output = std::filesystem::u8path(argv[2]); std::filesystem::create_directories(output);
        EndlessRuntime game(1,12345,true); game.clearScriptedGrid();
        game.editMotion().setReady(true); game.editField().grid.originY = 60;
        game.editField().descent.setRate(0); game.placeScriptedEgg({4,0},2); game.setGates({}); game.aim(250,40);
        const SDL_Rect incoming{10,15,620,450};
        const auto capture = [&](EndlessView& view, EndlessRuntime& runtime, int px, int py) {
            SDL_RenderSetClipRect(renderer.get(),nullptr); SDL_SetRenderDrawColor(renderer.get(),24,28,32,255); SDL_RenderClear(renderer.get());
            SDL_RenderSetClipRect(renderer.get(),&incoming);
            const auto rng = runtime.randomPreview(); const auto ticks = runtime.ticks(), time = runtime.gameTime();
            const auto cells = runtime.field().grid.cells; const auto collections = runtime.bonuses().collections(); const auto effects = runtime.bonuses().effects();
            view.draw(runtime,px,py);
            expect(runtime.randomPreview() == rng && runtime.ticks() == ticks && runtime.gameTime() == time && runtime.field().grid.cells == cells,
                "Bonus/Aim Draw changed simulation or RNG");
            expect(runtime.bonuses().collections().size() == collections.size() && runtime.bonuses().effects().size() == effects.size(),"Draw changed bonus list sizes");
            for (std::size_t i = 0; i < collections.size(); ++i) { const auto& p = runtime.bonuses().collections()[i];
                expect(p.x == collections[i].x && p.y == collections[i].y && p.ticks == collections[i].ticks,"Draw advanced bonus collection"); }
            for (std::size_t i = 0; i < effects.size(); ++i) { const auto& p = runtime.bonuses().effects()[i];
                expect(p.radius == effects[i].radius && p.remaining == effects[i].remaining && p.visible == effects[i].visible,"Draw advanced bonus orbit"); }
            SDL_Rect after{}; SDL_RenderGetClipRect(renderer.get(),&after);
            expect(SDL_RenderIsClipEnabled(renderer.get()) && after.x == incoming.x && after.y == incoming.y &&
                after.w == incoming.w && after.h == incoming.h,"Bonus/Aim Draw changed caller clip");
            Pixels pixels(640*480); expect(SDL_RenderReadPixels(renderer.get(),nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),640*4) == 0,SDL_GetError());
            return pixels;
        };
        const auto save = [&](const char* name, const Pixels& pixels) {
            auto* image = SDL_CreateRGBSurfaceWithFormatFrom(const_cast<std::uint32_t*>(pixels.data()),640,480,32,640*4,SDL_PIXELFORMAT_ARGB8888);
            expect(image != nullptr,SDL_GetError()); const int result = SDL_SaveBMP(image,(output/name).u8string().c_str()); SDL_FreeSurface(image); expect(result == 0,SDL_GetError());
        };
        EndlessView aim(renderer.get(),resources), shortAim(renderer.get(),resources);
        for (int tick = 0; tick < 600; ++tick) { aim.update(true); }
        const auto direct = aim.aimHint(game,40);
        const auto expectedLanding = EggFlight::launch(250,game.aimAngle(),1).traceAim(game.field().grid,game.field().width,250,-576).landing;
        expect(direct && expectedLanding && direct->column == expectedLanding->column && direct->row == expectedLanding->row,"Lightbulb hint did not use real projectile collision");
        expect(aim.aimHint(game,420).has_value() && !aim.aimHint(game,421),"Lightbulb pointer cutoff differs");
        const auto directPixels = capture(aim,game,250,40); save("endless-lightbulb-direct.bmp",directPixels);
        const auto cross = resources.load("images/aimx");
        // AimX's source mask peaks at alpha82. Reconstruct the exact native
        // compositing over the real background and strip instead of comparing
        // its translucent source RGB directly with the finished framebuffer.
        capture(shortAim,game,250,450);
        const auto directTrace = EggFlight::launch(250,game.aimAngle(),1).traceAim(game.field().grid,game.field().width,250,-576);
        const int centerX = 150+250-game.field().width/2+direct->column*33+(direct->row%2 ? 16 : 0)+16;
        const int centerY = int(double(game.field().grid.originY)+direct->row*33);
        {
            SdlUiGraphics field(renderer.get(),150,0); field.ClipRect(250-game.field().width/2,0,game.field().width,480);
            std::vector<SDL_Point> strip;
            for (const auto p : AimGuide::reflectedStrip(directTrace)) { strip.push_back({p.x,p.y}); }
            field.fillPolygon(strip,{0,255,255,120});
            UiImage marker(renderer.get(),cross); marker.draw(field,centerX-150-cross.width/2,centerY-cross.height/2);
        }
        Pixels markerReference(640*480);
        expect(SDL_RenderReadPixels(renderer.get(),nullptr,SDL_PIXELFORMAT_ARGB8888,markerReference.data(),640*4) == 0,SDL_GetError());
        unsigned matched = 0;
        for (int y = 0; y < cross.height; ++y) { for (int x = 0; x < cross.width; ++x) {
            const auto p = cross.pixels[y*cross.width+x]; const int sx = centerX-cross.width/2+x, sy = centerY-cross.height/2+y;
            if ((p>>24) > 0 && sx >= 150 && sx < 630 && sy >= 15 && sy < 465) {
                expect(directPixels[sy*640+sx] == markerReference[sy*640+sx],"AimX composite differs at predicted grid cell"); ++matched;
            }
        } }
        expect(matched > 100,"AimX comparison lacked visible mask coverage at predicted grid cell");
        game.aim(1500,100);
        const auto reflected = EggFlight::launch(250,game.aimAngle(),1).traceAim(game.field().grid,game.field().width,250,-516);
        expect(reflected.points.size() > 2,"Reflected aim fixture did not bounce off a wall");
        // Pointer below 422 suppresses the short arrow, leaving an independent
        // baseline for testing the full reflected strip's board crop.
        const auto longPixels = capture(aim,game,1500,100), shortPixels = capture(shortAim,game,1500,450);
        unsigned changed = 0; const int left = 150+250-game.field().width/2, right = left+game.field().width;
        for (int y = 15; y < 465; ++y) { for (int x = 10; x < 630; ++x) {
            if (longPixels[y*640+x] != shortPixels[y*640+x]) { ++changed; expect(x >= left && x < right,"Extended strip escaped board clip"); }
        } }
        expect(changed > 100,"Reflected strip was not visibly drawn"); save("endless-lightbulb-reflected.bmp",longPixels);
        game.aim(250,40); auto unswapped = game;
        auto lost = game; lost.editMotion().lose(); expect(!aim.aimHint(lost,100),"Loss exposed Lightbulb hint");
        game.beginScriptedCharge(3); expect(!aim.aimHint(game,100),"Charge swap exposed Lightbulb hint");
        expect(aim.aimHint(unswapped,40).has_value(),"Reset fixture lost its active Lightbulb hint");
        aim.reset(); expect(!aim.aimHint(unswapped,40),"New session retained previous Lightbulb extension");
        // Use the real collection/effect model on a fresh diagnostic runtime;
        // this tests rendering, not the backend's activation or score callbacks.
        EndlessRuntime icons(1,777,true);
        for (int tick = 0; tick < 200; ++tick) { icons.update(); }
        auto& bonuses = const_cast<TimedBonuses&>(icons.bonuses());
        const auto target = icons.bonusTarget();
        bonuses.collectTo({{4,2},1u|(1u<<9)},icons.field().grid,icons.field().width,target.first,target.second,100);
        expect(bonuses.collections().size() == 1,"Bonus presentation fixture did not collect");
        EndlessView iconView(renderer.get(),resources); UiImage iconAtlas(renderer.get(),resources.load("images/bonus(view)sheet"));
        const auto compareIcon = [&](bool active) {
            const auto actual = capture(iconView,icons,250,450);
            auto baseline = icons; clearBonusPresentation(baseline); const auto blank = capture(iconView,baseline,250,450);
            expect(actual != blank,"Bonus sprite comparison had no visible coverage");
            { SdlUiGraphics field(renderer.get(),150,0); field.ClipRect(0,0,490,480);
                if (active) { for (const auto& effect : bonuses.effects()) { if (effect.visible) {
                    const auto center = icons.bonusTarget(); const auto p = bonuses.orbitPosition(effect,center.first,center.second);
                    field.DrawImage(iconAtlas.texture(),{int(effect.type-1)*33,0,33,34},p.first,p.second);
                } } } else { for (const auto& icon : bonuses.collections()) {
                    field.DrawImage(iconAtlas.texture(),{int(icon.type-1)*33,0,33,34},int(icon.x)-16,int(icon.y)-17);
                } }
            }
            Pixels expected(640*480); expect(SDL_RenderReadPixels(renderer.get(),nullptr,SDL_PIXELFORMAT_ARGB8888,expected.data(),640*4) == 0,SDL_GetError());
            expect(actual == expected,"Collection or active orbit sprite geometry differs"); return actual;
        };
        compareIcon(false);
        for (int tick = 0; tick < 85; ++tick) { icons.update(); }
        expect(bonuses.effects().size() == 1 && bonuses.effects()[0].radius == 65,"Endless orbit did not reach native radius");
        save("endless-bonus-orbit.bmp",compareIcon(true));
        // Literal width changes model Widen/Narrow's resulting geometry.
        // The icon target and Kroney must follow the same moving right edge.
        const auto body = resources.load("images/kroneysheet");
        for (int width : {400,202}) {
            icons.editField().width = width;
            const auto frame = int(icons.kroney().frame());
            const auto pixels = compareIcon(true);
            const int bodyLeft = 150+250+width/2+11-41, bodyTop = int(icons.kroney().bodyY()-4)-65;
            unsigned seen = 0;
            // The top strip lies above the hourglass/face overlays. Its GIF
            // mask peaks at 254; blending can change each channel by one unit.
            for (int y = 0; y < 25; ++y) { for (int x = 0; x < 82; ++x) {
                const auto color = body.pixels[y*body.width+frame*82+x];
                const int sx = bodyLeft+x, sy = bodyTop+y;
                if ((color>>24) >= 254 && sx >= 150 && sx < 630 && sy >= 15 && sy < 465) {
                    const auto actual = pixels[sy*640+sx]; bool near = true;
                    for (int shift : {0,8,16}) { if (std::abs(int((actual>>shift)&255)-int((color>>shift)&255)) > 2) { near = false; } }
                    if (near) { ++seen; }
                }
            } }
            expect(seen > 100,"Kroney body did not follow Widen/Narrow's field edge");
            save(width == 400 ? "endless-bonus-wide.bmp" : "endless-bonus-narrow.bmp",pixels);
        }
        SDL_RenderSetClipRect(renderer.get(),nullptr);
        std::cout << "Endless bonus collection/orbit, reflected Lightbulb/AimX, clip, gates and passive Draw passed\n"; return 0;
    } catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
