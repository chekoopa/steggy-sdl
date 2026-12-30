#include "time_trial_view.h"
#include <iostream>
#include <memory>
#include <stdexcept>

namespace {
void expect(bool value,const char* message) { if(!value) { throw std::runtime_error(message); } }
using Pixels=std::vector<std::uint32_t>;
void labels()
{
    expect(timeTrialTimerText(0)=="0:00" && timeTrialTimerText(-99)=="0:00" &&
        timeTrialTimerText(-100)=="0:01" && timeTrialTimerText(-101)=="0:01" &&
        timeTrialTimerText(-5999)=="0:59" && timeTrialTimerText(-6000)=="1:00" &&
        timeTrialTimerText(-6001)=="1:00" && timeTrialTimerText(-12345)=="2:03",
        "Native Time Trial timer signed multiply boundaries differ");
    expect(timeTrialRowsText(29,false)=="30" && timeTrialRowsText(14,false)=="15" &&
        timeTrialRowsText(59,false)=="60" && timeTrialRowsText(59,true)=="0" &&
        timeTrialRowsText(-1,false)=="0","Native Time Trial rows text differs");
    bool rejected=false; try { timeTrialTimerText(1); } catch(const std::invalid_argument&) { rejected=true; }
    expect(rejected,"Positive Time Trial elapsed score was accepted");
}
}
int main(int argc,char** argv)
{
    try {
        labels(); expect(argc==3,"Expected data directory and output directory");
        SDL_SetMainReady(); expect(SDL_Init(0)==0,SDL_GetError());
        struct Quit { ~Quit() { SDL_Quit(); } } quit;
        std::unique_ptr<SDL_Surface,decltype(&SDL_FreeSurface)> surface(
            SDL_CreateRGBSurfaceWithFormat(0,640,480,32,SDL_PIXELFORMAT_ARGB8888),SDL_FreeSurface);
        expect(bool(surface),SDL_GetError());
        std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)> renderer(SDL_CreateSoftwareRenderer(surface.get()),SDL_DestroyRenderer);
        expect(bool(renderer),SDL_GetError());
        const ImageLoader resources(std::filesystem::u8path(argv[1]));
        const auto output=std::filesystem::u8path(argv[2]); std::filesystem::create_directories(output);
        const auto rows=resources.load("images/RowsToGo");
        const auto rope=resources.load("images/rope");
        const auto cleared=resources.load("images/cleared");
        const auto inchy=resources.load("images/inchy-large"),mouth=resources.load("images/inchy-large-mouth",false);
        const SDL_Rect incoming{7,9,626,463};
        CommonFieldView actorReference(renderer.get(),resources);
        for(int run=1;run<=4;++run) {
            const int difficulty=run==4 ? 2 : run;
            const auto tag=run==4 ? std::string("tutorial") : std::to_string(difficulty);
            TimeTrialRuntime game(difficulty,12345,run==4); TimeTrialView view(renderer.get(),resources);
            const auto capture=[&](const std::string& name) {
                SDL_RenderSetClipRect(renderer.get(),nullptr); SDL_SetRenderDrawColor(renderer.get(),24,28,32,255); SDL_RenderClear(renderer.get());
                SDL_RenderSetClipRect(renderer.get(),&incoming);
                const auto random=game.randomPreview(); const auto tick=game.ticks();
                const auto winTick=game.winTicks();
                const auto cells=game.field().grid.cells; const auto y=game.field().grid.originY;
                view.draw(game,250,0);
                expect(random==game.randomPreview() && tick==game.ticks() && winTick==game.winTicks() && cells==game.field().grid.cells && y==game.field().grid.originY,
                    "Time Trial Draw consumed MT/recoil, moved the grid or advanced simulation");
                SDL_Rect clip{}; SDL_RenderGetClipRect(renderer.get(),&clip);
                expect(SDL_RenderIsClipEnabled(renderer.get()) && clip.x==incoming.x && clip.y==incoming.y && clip.w==incoming.w && clip.h==incoming.h,
                    "Time Trial Draw did not restore caller clip");
                Pixels pixels(640*480);
                expect(SDL_RenderReadPixels(renderer.get(),nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),640*4)==0,SDL_GetError());
                if(!name.empty()) {
                    auto* image=SDL_CreateRGBSurfaceWithFormatFrom(pixels.data(),640,480,32,640*4,SDL_PIXELFORMAT_ARGB8888);
                    expect(image!=nullptr,SDL_GetError()); const int result=SDL_SaveBMP(image,(output/name).u8string().c_str());
                    SDL_FreeSurface(image); expect(result==0,SDL_GetError());
                }
                return pixels;
            };
            expect(game.maximumRows()==0,"Native row maximum was updated outside Draw");
            const auto entry=capture("time-trial-entry-"+tag+".bmp");
            expect(game.maximumRows()==unsigned(game.field().rows),"Draw omitted native row high-water side effect");
            unsigned compared=0;
            for(int y=0;y<35;++y) { for(int x=0;x<81;++x) {
                const auto pixel=rows.pixels[std::size_t(y*rows.width+x)];
                if((pixel>>24)==255) {
                    expect(entry[std::size_t((273+y)*640+552+x)]==pixel,"RowsToGo was misplaced or covered by an invented Kroney"); ++compared;
                }
            } }
            expect(compared>30,"RowsToGo opaque placement fixture is empty");
            const auto checkRope=[&](const Pixels& pixels) {
                unsigned opaque=0;
                for(int y=0;y<rope.height;++y) { for(int x=0;x<rope.width;++x) {
                    const auto pixel=rope.pixels[std::size_t(y*rope.width+x)];
                    if((pixel>>24)==255) {
                        expect(pixels[std::size_t((283+y)*640+322+x)]==pixel,
                            "Time Trial rope did not follow its native danger line250+33"); ++opaque;
                    }
                } }
                expect(opaque>10,"Native Rope opaque fixture is empty");
            };
            checkRope(entry);
            for(unsigned tick=0;tick<200;++tick) { game.update(); view.update(false); }
            expect(game.ready(),"Time Trial did not complete native entrance");
            const auto ready=capture("time-trial-ready-"+tag+".bmp");
            checkRope(ready);
            expect(entry!=ready && ready==capture({}),"Time Trial idle draw is not repeatable or entrance remained still");
            if(!game.isTutorial()) {
                const auto previous=game.scriptGates(); auto blocked=previous; blocked.inputBlocked580=1; game.setGates(blocked);
                const auto noPrompt=capture({}); unsigned changed=0;
                for(int y=310;y<365;++y) { for(int x=150;x<633;++x) { changed+=ready[std::size_t(y*640+x)]!=noPrompt[std::size_t(y*640+x)]; } }
                expect(changed>100,"Time Trial native instruction prompt or its input-block suppression is missing"); game.setGates(previous);
            }
            // Let the real finite field reach its own lower limit. This used
            // to switch both actors into terror despite native game+329=0.
            for(unsigned tick=0;tick<300;++tick) { game.update(); view.update(false); }
            expect(game.dangerTicks()>0 && !game.won(),"Time Trial panic regression never crossed the native danger threshold");
            const auto noPanic=capture("time-trial-no-panic-"+tag+".bmp");
            const auto actors=[&](unsigned danger) {
                SDL_RenderSetClipRect(renderer.get(),nullptr);SDL_SetRenderDrawColor(renderer.get(),24,28,32,255);SDL_RenderClear(renderer.get());
                SDL_RenderSetClipRect(renderer.get(),&incoming);
                CommonFieldFrame f{game.field().grid,game.field().dynamites,game.shots(),game.tank(),nullptr,game.bonuses(),game.debris(),
                    game.fallingEggs(),game.explosions(),game.shells(),game.fallingDynamites()};
                f.width=game.field().width;f.dangerLineY=250;f.dangerTicks=danger;f.tutorial=game.isTutorial();
                f.drawOffset=[] { return std::pair<int,int>{0,0}; };
                actorReference.draw(f,250,0);
                Pixels pixels(640*480);
                expect(SDL_RenderReadPixels(renderer.get(),nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),640*4)==0,SDL_GetError());
                return pixels;
            };
            const auto calm=actors(0),panic=actors(1);
            for(const auto bounds:{SDL_Rect{224,372,144,98},SDL_Rect{466,372,108,98}}) {
                unsigned differs=0;
                for(int y=bounds.y;y<bounds.y+bounds.h;++y) { for(int x=bounds.x;x<bounds.x+bounds.w;++x) {
                    const auto i=std::size_t(y*640+x);
                    expect(noPanic[i]==calm[i],"Time Trial inherited an actor panic pose, alert or sweat below its line");
                    differs+=calm[i]!=panic[i];
                } }
                expect(differs>100,"Panic regression could not distinguish the normal and terror actor sprites");
            }
            game.setPaused(true); const auto ticks=game.ticks(); game.update(); expect(game.ticks()==ticks,"Time Trial pause advanced simulation");
            const auto paused=capture("time-trial-paused-"+tag+".bmp");
            expect(noPanic!=paused,"Time Trial omitted native pause control");
            unsigned pauseField=0;
            for(int y=385;y<440;++y) { for(int x=150;x<633;++x) { pauseField+=noPanic[std::size_t(y*640+x)]!=paused[std::size_t(y*640+x)]; } }
            expect(game.isTutorial() ? pauseField==0 : pauseField>100,"Native Tutorial pause-label suppression differs");
            game.setPaused(false); game.clearScriptedGrid(); game.editField().grid.lastRow=0;
            game.update();expect(game.won() && game.winTicks()==0 && game.winAlpha()==0,"Time Trial Inchy did not start at creation tick0");
            const auto checkInchy=[&](const Pixels& pixels,unsigned body,int mouthFrame) {
                unsigned opaque=0;
                // The upper body lies above Cleared, which must cover the
                // lower part of Inchy rather than be hidden underneath him.
                for(int y=0;y<85;++y) { for(int x=0;x<162;++x) {
                    const auto pixel=inchy.pixels[std::size_t(y*inchy.width+int(body)*162+x)];
                    if((pixel>>24)==255) {
                        expect(pixels[std::size_t((60+y)*640+190+x)]==pixel,"Time Trial end Inchy body or position differs");++opaque;
                    }
                } }
                expect(opaque>100,"Time Trial Inchy body fixture is empty");
                if(mouthFrame<0) { return; }
                opaque=0;
                for(int y=0;y<22;++y) { for(int x=0;x<23;++x) {
                    const auto pixel=mouth.pixels[std::size_t(y*mouth.width+mouthFrame*23+x)];
                    if((pixel>>24)==255) {
                        expect(pixels[std::size_t((148+y)*640+262+x)]==pixel,"Time Trial end Inchy mouth frame or position differs");++opaque;
                    }
                } }
                expect(opaque>10,"Time Trial Inchy mouth fixture is empty");
            };
            checkInchy(capture("time-trial-inchy-entry-"+tag+".bmp"),1,-1);
            for(unsigned tick=0;tick<124;++tick) { game.update(); }
            checkInchy(capture({}),1,-1);
            game.update();expect(game.winTicks()==125,"Time Trial Inchy pop clock differs");
            checkInchy(capture("time-trial-inchy-pop-"+tag+".bmp"),0,-1);
            for(unsigned tick=125;tick<175;++tick) { game.update(); }
            checkInchy(capture("time-trial-inchy-talk-"+tag+".bmp"),0,2);
            constexpr unsigned ends[]={180,195,205,220,230};constexpr int frames[]={1,3,0,2,-1};
            for(unsigned i=0;i<5;++i) {
                while(game.winTicks()<ends[i]) { game.update(); }
                checkInchy(capture({}),0,frames[i]);
            }
            expect(game.won() && game.winAlpha()==255,"Empty finite Time Trial field did not reach Cleared alpha");
            const auto won=capture("time-trial-cleared-"+tag+".bmp");
            expect(won!=ready,"Time Trial omitted Cleared presentation");
            unsigned clearedPixels=0;
            const int left=400-cleared.width/2,top=220-cleared.height/2;
            for(int y=0;y<cleared.height;++y) { for(int x=0;x<cleared.width;++x) {
                const auto pixel=cleared.pixels[std::size_t(y*cleared.width+x)];
                if((pixel>>24)==255) {
                    expect(won[std::size_t((top+y)*640+left+x)]==pixel,
                        "Native centered Cleared sprite was absent, misplaced or incorrectly suppressed by Tutorial"); ++clearedPixels;
                }
            } }
            expect(clearedPixels>100,"Native Cleared opaque fixture is empty");
        }
        std::cout<<"Time Trial native timer boundaries, row counter, no-Kroney field, passive clipped Draw, entrance, pause and Cleared passed\n";
        return 0;
    } catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
}
