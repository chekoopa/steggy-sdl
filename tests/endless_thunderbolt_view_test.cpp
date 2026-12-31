#include "endless_view.h"
#include "audio_sink.h"
#include <algorithm>
#include <iostream>
#include <memory>
#include <stdexcept>

namespace {
void expect(bool value,const char* message) { if(!value) { throw std::runtime_error(message); } }
using Pixels=std::vector<std::uint32_t>;
bool sameRandom(EggRandom a,EggRandom b)
{
    for(unsigned i=0;i<64;++i) { if(a.range(20)!=b.range(20) || a.fallback()!=b.fallback()) { return false; } }
    return true;
}
struct RecordedAudio : AudioSink {
    std::vector<std::string> sounds;
    void sound(const char* name) override { sounds.emplace_back(name); }
};
struct Canvas {
    std::unique_ptr<SDL_Surface,decltype(&SDL_FreeSurface)> surface{
        SDL_CreateRGBSurfaceWithFormat(0,640,480,32,SDL_PIXELFORMAT_ARGB8888),SDL_FreeSurface};
    std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)> renderer{
        surface ? SDL_CreateSoftwareRenderer(surface.get()) : nullptr,SDL_DestroyRenderer};
    SDL_Rect clip{10,15,620,450};
    Canvas() { expect(bool(surface)&&bool(renderer),SDL_GetError()); }
    void clear(std::uint32_t color=0xff181c20u) {
        SDL_RenderSetClipRect(renderer.get(),nullptr);
        SDL_SetRenderDrawColor(renderer.get(),Uint8(color>>16),Uint8(color>>8),Uint8(color),255);
        SDL_RenderClear(renderer.get()); SDL_RenderSetClipRect(renderer.get(),&clip);
    }
    Pixels read() {
        Pixels result(640*480);
        expect(SDL_RenderReadPixels(renderer.get(),nullptr,SDL_PIXELFORMAT_ARGB8888,result.data(),640*4)==0,SDL_GetError());
        return result;
    }
    Pixels draw(EndlessView& view,EndlessRuntime& game) {
        clear(); const auto random=game.randomState(); const auto ticks=game.ticks(),time=game.gameTime();
        const auto cells=game.field().grid.cells; const auto y=game.field().grid.originY;
        const auto danger=game.dangerTicks(); const auto state=game.bombFlash() ? std::optional<BombFlash::State>{game.bombFlash()->state()} : std::nullopt;
        auto expected=random;
        if(game.bonusMask()&0x70u) { expected.fallback(); expected.fallback(); }
        view.draw(game,250,450);
        expect(sameRandom(game.randomState(),expected),"Thunderbolt Draw changed RNG beyond the two native geometry-shake values");
        expect(game.ticks()==ticks && game.gameTime()==time && game.field().grid.cells==cells &&
            game.field().grid.originY==y && game.dangerTicks()==danger,"Thunderbolt Draw updated simulation state");
        expect(bool(game.bombFlash())==bool(state),"Thunderbolt Draw created or removed its controller");
        if(state) { const auto& after=game.bombFlash()->state();
            expect(after.remaining==state->remaining && after.toggleTicks==state->toggleTicks && after.bomb==state->bomb &&
                after.originalType==state->originalType,"Thunderbolt Draw advanced its controller clock");
        }
        SDL_Rect after{}; SDL_RenderGetClipRect(renderer.get(),&after);
        expect(SDL_RenderIsClipEnabled(renderer.get()) && after.x==clip.x && after.y==clip.y && after.w==clip.w && after.h==clip.h,
            "Thunderbolt Draw changed the caller clip");
        return read();
    }
    void save(const std::filesystem::path& output,const char* name,const Pixels& pixels) {
        auto* image=SDL_CreateRGBSurfaceWithFormatFrom(const_cast<std::uint32_t*>(pixels.data()),640,480,32,640*4,SDL_PIXELFORMAT_ARGB8888);
        expect(image!=nullptr,SDL_GetError()); const int result=SDL_SaveBMP(image,(output/name).u8string().c_str());
        SDL_FreeSurface(image); expect(result==0,SDL_GetError());
    }
};
void setup(EndlessRuntime& game)
{
    game.clearScriptedGrid();game.editField().grid.lastRow=0;game.editField().grid.originY=160;
    game.editField().width=306;game.editField().descent.setRate(0);game.editField().hatchMarks={};
    game.editField().grid.serializedTail[23]=0;game.editMotion().setReady(true);game.setGates({});
    game.placeScriptedEgg({4,0},2);game.shots().reset(QueuedEgg{2,0},QueuedEgg{3,0});game.aim(250,40);
    // Reach a real Normal Kroney pose without consuming either game RNG stream.
    Kroney clock(100000);for(unsigned i=0;i<400;++i) { clock.update(false); }game.editKroney()=clock;
}
bool near(std::uint32_t a,std::uint32_t b)
{
    for(unsigned shift:{0u,8u,16u}) { if(std::abs(int((a>>shift)&255)-int((b>>shift)&255))>2) { return false; } }
    return true;
}
void sourceVisible(const Pixels& actual,const Image& source,SDL_Rect crop,int x,int y,SDL_Rect probe,unsigned minimum,const char* label)
{
    unsigned covered=0,matched=0;
    for(int py=probe.y;py<probe.y+probe.h;++py) { for(int px=probe.x;px<probe.x+probe.w;++px) {
        const auto color=source.pixels[std::size_t((crop.y+py)*source.width+crop.x+px)];
        if((color>>24)<254 || (((color>>16)&255)>235 && ((color>>8)&255)>235 && (color&255)>235)) { continue; }
        const int sx=x+px,sy=y+py;if(sx<10 || sx>=630 || sy<15 || sy>=465) { continue; }
        ++covered;if(near(actual[std::size_t(sy*640+sx)],color)) { ++matched; }
    } }
    if(covered<minimum || matched*100<covered*95) {
        throw std::runtime_error(std::string("Thunderbolt source probe ")+label+": matched "+std::to_string(matched)+
            " of "+std::to_string(covered)+" opaque colored pixels (minimum coverage "+std::to_string(minimum)+")");
    }
}
void whiteBackground(Canvas& canvas,const ImageLoader& resources,const std::filesystem::path& output)
{
    EndlessRuntime game(2,19763,true);setup(game);RecordedAudio audio;game.setAudio(&audio);
    expect(game.beginThunderbolt() && game.bombFlash()->bomb(),"Native Thunderbolt did not enter its bomb phase");
    expect(audio.sounds==std::vector<std::string>{"thunderbolt"},"Thunderbolt creation sound was missing or duplicated");
    EndlessView view(canvas.renderer.get(),resources);const auto actual=canvas.draw(view,game);
    canvas.save(output,"endless-thunderbolt-white-background.bmp",actual);
    for(int y=215;y<250;++y) { for(int x=350;x<450;++x) {
        expect(actual[std::size_t(y*640+x)]==0xffffffffu,"Thunderbolt did not replace the free field background with white");
    } }
    // Native source colors prove this is a background, not a white overlay.
    sourceVisible(actual,resources.load("images/eggsheet"),{35,0,35,39},378,141,{0,4,35,35},200,"grid egg");
    const auto sling=resources.load("images/slingshot");
    // Loaded bands are stamped AFTER Slingshot, from native y396 with a
    // twelve-pixel brush. The top twenty rows end at y386, before that later
    // native occlusion; compare both wooden forks rather than the covered arm.
    sourceVisible(actual,sling,{0,0,sling.width,sling.height},400-sling.width/2,432-sling.height/2,
        {0,0,sling.width,20},400,"slingshot forks above the loaded bands");
    sourceVisible(actual,resources.load("images/tanksheet"),{0,0,108,122},466,372,{0,0,108,20},80,"Tank");
    const auto steggy=resources.load("images/steggy");
    sourceVisible(actual,steggy,{0,0,steggy.width,steggy.height},224,367,{0,0,steggy.width,20},30,"Steggy");
    expect(audio.sounds.size()==1,"Drawing Thunderbolt replayed its creation sound");
    game.setAudio(nullptr);
}
void boltComposite(Canvas& canvas,const ImageLoader& resources,const std::filesystem::path& output,EndlessRuntime original,int offsetY,const char* filename)
{
    auto active=original;expect(active.beginThunderbolt(),"Bolt fixture could not create the native controller");
    const auto ticks=active.ticks();for(unsigned i=0;i<15;++i) { active.update(); }
    expect(active.bombFlash()->visible() && active.bombFlash()->state().remaining==160 && active.ticks()==ticks,
        "Original-egg phase did not arrive on the fifteenth controller-only Update");
    EndlessView actualView(canvas.renderer.get(),resources),baselineView(canvas.renderer.get(),resources);
    const auto actual=canvas.draw(actualView,active);
    const auto blank=canvas.draw(baselineView,original);
    const auto bolt=resources.load("images/bolt");UiImage image(canvas.renderer.get(),bolt);
    {
        SdlUiGraphics field(canvas.renderer.get(),150,offsetY);field.ClipRect(0,-offsetY,490,480);
        image.draw(field,255-bolt.width/2,350-bolt.height/2);
    }
    const auto expected=canvas.read();expect(actual==expected && actual!=blank,
        "Original-egg Thunderbolt sprite differs from its native resource, center or shared translation");
    unsigned changed=0;
    for(int y=0;y<480;++y) { for(int x=0;x<640;++x) {
        if(actual[std::size_t(y*640+x)]!=blank[std::size_t(y*640+x)]) {
            ++changed;expect(x>=150+255-bolt.width/2 && x<150+255-bolt.width/2+bolt.width &&
                y>=offsetY+350-bolt.height/2 && y<offsetY+350-bolt.height/2+bolt.height,
                "Bolt changed pixels outside its native bounds");
        }
        if(x<canvas.clip.x || x>=canvas.clip.x+canvas.clip.w || y<canvas.clip.y || y>=canvas.clip.y+canvas.clip.h) {
            expect(actual[std::size_t(y*640+x)]==0xff181c20u,"Translated Thunderbolt escaped the caller clip");
        }
    } }
    expect(changed>300,"Bolt test did not cover enough visible source pixels");canvas.save(output,filename,actual);
}
EndlessRuntime recoilScene()
{
    EndlessRuntime game(2,9517,true);game.clearScriptedGrid();game.editField().grid.lastRow=0;
    game.editField().grid.originY=-50;game.editField().descent.setRate(0);game.editField().hatchMarks={};
    game.editField().grid.serializedTail[23]=0;game.editMotion().setReady(true);game.setGates({});
    game.editKroney().setDuration(100000);game.placeScriptedEgg({4,0},2);game.placeScriptedEgg({5,0},2);
    game.shots().reset(QueuedEgg{0,0},QueuedEgg{3,0});game.aim(250,30);
    expect(bool(game.click().flightId),"Translation fixture did not fire a real bomb");
    for(unsigned i=0;i<200 && game.impacts().empty();++i) { game.update(); }
    expect(game.impacts().size()==1 && game.impacts().front().state==EggFlight::State::Detonated && game.recoilY()==-50,
        "Real bomb did not establish the native field Draw translation");
    setup(game);return game;
}
void insertionOrder(Canvas& canvas,const ImageLoader& resources)
{
    EndlessRuntime game(2,441,true);setup(game);CommonFieldView common(canvas.renderer.get(),resources);
    auto frame=makeCommonFieldFrame(game,306,250,false,0);
    // A diagnostic translated frame makes the insertion hook overlap fixed
    // MenuOverlap, which the actual centered bolt never reaches geometrically.
    frame.drawOffset=[] { return std::make_pair(-230,0); };
    frame.beforeMenuOverlap=[](SdlUiGraphics& field) { field.SetColor({235,17,193,255});field.FillRect(0,0,490,480); };
    canvas.clear();common.draw(frame,250,450);const auto actual=canvas.read();
    const auto menu=resources.load("images/menuoverlap");UiImage overlap(canvas.renderer.get(),menu);
    canvas.clear(0xffeb11c1u);{ SdlUiGraphics screen(canvas.renderer.get());overlap.draw(screen,150,0); }
    const auto expectedMenu=canvas.read();unsigned menuPixels=0;
    for(int y=15;y<350;++y) { for(int x=150;x<150+menu.width;++x) {
        expect(actual[std::size_t(y*640+x)]==expectedMenu[std::size_t(y*640+x)],
            "Native insertion hook rendered after fixed MenuOverlap");++menuPixels;
    } }
    expect(menuPixels>1000,"MenuOverlap insertion probe had insufficient coverage");
    const auto body=resources.load("images/kroneysheet");
    // The top strip is above hourglass/face overlays. It must survive the
    // opaque hook, proving that Kroney follows the same insertion point.
    expect(game.kroney().bodyY()==120,"Kroney source probe did not reach its native settled body position");
    sourceVisible(actual,body,{int(game.kroney().frame())*82,0,82,130},150-230+403+11-41,51,{0,0,82,20},80,"Kroney after insertion hook");
}
void bonusDrawBudget(Canvas& canvas,const ImageLoader& resources)
{
    EndlessRuntime game(2,7006,true);game.clearScriptedGrid();game.editField().grid.lastRow=0;game.editField().grid.originY=-50;
    game.editField().descent.setRate(0);game.editField().hatchMarks={};game.editField().grid.serializedTail[23]=0;
    game.editMotion().setReady(true);game.setGates({});game.editKroney().setDuration(100000);
    game.placeScriptedEgg({4,0},2);game.placeScriptedEgg({5,0},2);game.shots().reset(QueuedEgg{2,6},QueuedEgg{3,0});game.aim(250,30);
    expect(bool(game.click().flightId),"Shake fixture did not fire its real Widen egg");
    for(unsigned i=0;i<230 && !(game.bonusMask()&32);++i) { game.update(); }
    expect(game.bonusMask()&32,"Real Widen collection did not activate");
    game.shots().reset(QueuedEgg{2,0},QueuedEgg{3,0});expect(game.beginThunderbolt(),"Active Widen could not start Thunderbolt");
    EndlessView view(canvas.renderer.get(),resources);canvas.draw(view,game);
    expect(game.bombFlash()->state().remaining==175,"Geometry-bonus Draw advanced the independent flash clock");
}
}
int main(int argc,char** argv)
{
    try {
        expect(argc==3,"Expected data directory and output directory");
        SDL_setenv("SDL_AUDIODRIVER","dummy",1);SDL_SetMainReady();expect(SDL_Init(0)==0,SDL_GetError());
        struct Quit { ~Quit() { SDL_Quit(); } } quit;
        const ImageLoader resources(std::filesystem::u8path(argv[1]));const auto output=std::filesystem::u8path(argv[2]);
        std::filesystem::create_directories(output);Canvas canvas;whiteBackground(canvas,resources,output);
        EndlessRuntime normal(2,19763,true);setup(normal);boltComposite(canvas,resources,output,normal,0,"endless-thunderbolt-bolt.bmp");
        canvas.clip={173,21,430,420};boltComposite(canvas,resources,output,recoilScene(),-50,"endless-thunderbolt-recoil.bmp");
        canvas.clip={10,15,620,450};insertionOrder(canvas,resources);bonusDrawBudget(canvas,resources);
        std::cout<<"Endless Thunderbolt white background, native bolt, foreground layers, clip, recoil and Draw RNG budget passed\n";
        return 0;
    } catch(const std::exception& e) { std::cerr<<e.what()<<'\n';return 1; }
}
