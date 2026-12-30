#include "tutorial_overlay.h"
#include "endless_view.h"
#include "stomped_board_preview.h"
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
void expect(bool value, const char* message)
{
    if (!value) { throw std::runtime_error(message); }
}
SDL_Event mouse(Uint32 type, SDL_Rect bounds)
{
    SDL_Event event{}; event.type=type; event.button.windowID=1; event.button.button=SDL_BUTTON_LEFT;
    event.button.state=type==SDL_MOUSEBUTTONDOWN ? SDL_PRESSED : SDL_RELEASED; event.button.clicks=1;
    event.button.x=bounds.x+bounds.w/2; event.button.y=bounds.y+bounds.h/2; return event;
}
}
int main(int argc, char** argv)
{
    try {
        expect(argc == 3,"Expected data directory and output directory");
        SDL_SetMainReady(); expect(SDL_Init(0) == 0,SDL_GetError());
        struct Quit { ~Quit() { SDL_Quit(); } } quit;
        std::unique_ptr<SDL_Surface,decltype(&SDL_FreeSurface)> surface(
            SDL_CreateRGBSurfaceWithFormat(0,640,480,32,SDL_PIXELFORMAT_ARGB8888),SDL_FreeSurface);
        expect(bool(surface),SDL_GetError());
        std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)> renderer(SDL_CreateSoftwareRenderer(surface.get()),SDL_DestroyRenderer);
        expect(bool(renderer),SDL_GetError());
        const ImageLoader resources(std::filesystem::u8path(argv[1]));
        const auto output=std::filesystem::u8path(argv[2]); std::filesystem::create_directories(output);
        unsigned factories=0; std::optional<EggRandom> inheritedRandom;
        TutorialSession session(12345,[&](EggRandom random) {
            ++factories; inheritedRandom=random;
            return std::make_unique<StompedBoardPreview>(renderer.get(),1,resources,StompedLevels::load(resources,"default.egg"),2,
                12345,StompedBoardPreview::Start::Arrival,std::shared_ptr<ComboAnnouncements>{},
                std::shared_ptr<Sexy::LegacyMTRand>{},std::optional<EggRandom>{std::move(random)},true);
        });
        TutorialOverlay overlay(renderer.get(),1,resources); EndlessView endless(renderer.get(),resources);
        const auto update=[&] {
            const auto ticks=session.activeTicks(), generation=session.gameGeneration(); const bool wasStomped=session.stomped()!=nullptr;
            session.update(); overlay.sync(session);
            if (!session.stomped()) {
                if (session.gameGeneration()!=generation) { endless.reset(); }
                else if (!wasStomped && session.activeTicks()!=ticks) { endless.update((session.runtime().bonusMask()&1)!=0); }
            }
        };
        const auto wait=[&](int state, unsigned limit=2000) {
            for (unsigned tick=0; tick<limit && (!session.step() || session.step()->state!=state); ++tick) {
                expect(!session.unsupportedEntry(),"Unexpected unsupported Tutorial entry"); update();
            }
            expect(session.step() && session.step()->state==state && overlay.visible(),"Tutorial did not display the expected scene");
        };
        const auto press=[&](SDL_Rect bounds, int expected) {
            const int state=session.flow().state();
            expect(overlay.handleEvent(mouse(SDL_MOUSEBUTTONDOWN,bounds),true),"Tutorial widget did not capture mouse down");
            expect(overlay.takeRequest()==-1,"Tutorial widget submitted on mouse down");
            expect(overlay.handleEvent(mouse(SDL_MOUSEBUTTONUP,bounds),true),"Tutorial widget did not consume captured mouse up");
            const int request=overlay.takeRequest();
            expect(request==expected && overlay.takeRequest()==-1 && session.flow().state()==state,"Tutorial widget callback lost id or committed inside the event batch");
            expect(session.button(request),"Session rejected the actual SDL callback"); overlay.sync(session);
            expect(!overlay.visible(),"Tutorial callback did not immediately hide the old overlay");
        };
        const auto next=[&](int state) { press(overlay.continueBounds(),100); wait(state); };
        const auto noContinue=[&] {
            expect(session.step() && session.step()->waitForGame,"Practical lesson did not expose native wait state");
            const auto bounds=overlay.continueBounds();
            expect(!overlay.handleEvent(mouse(SDL_MOUSEBUTTONDOWN,bounds),true),"Practical lesson captured a hidden Continue");
            overlay.handleEvent(mouse(SDL_MOUSEBUTTONUP,bounds),true);
            expect(overlay.takeRequest()==-1 && !session.button(100),"Practical lesson allowed a Continue request");
        };
        const auto capture=[&](const char* name) {
            SDL_RenderSetClipRect(renderer.get(),nullptr); SDL_SetRenderDrawColor(renderer.get(),24,28,32,255); SDL_RenderClear(renderer.get());
            const SDL_Rect incoming{10,15,620,450}; SDL_RenderSetClipRect(renderer.get(),&incoming);
            const auto ticks=session.activeTicks(); const int state=session.flow().state(), delay=session.flow().entryDelay();
            auto* board=session.stomped();
            const auto random=board ? board->randomPreview() : session.runtime().randomPreview();
            const auto cells=board ? board->grid().cells : session.runtime().field().grid.cells;
            const auto gameTime=board ? board->gameTime() : session.runtime().gameTime();
            const int remaining=board ? board->pressure().remaining() : 0;
            if (board) { board->draw(); } else { endless.draw(session.runtime(),250,40); }
            std::vector<std::uint32_t> base(640*480), pixels(640*480);
            expect(SDL_RenderReadPixels(renderer.get(),nullptr,SDL_PIXELFORMAT_ARGB8888,base.data(),640*4)==0,SDL_GetError()); overlay.draw();
            expect(session.activeTicks()==ticks && session.flow().state()==state && session.flow().entryDelay()==delay &&
                (board ? board->randomPreview() : session.runtime().randomPreview())==random &&
                (board ? board->grid().cells : session.runtime().field().grid.cells)==cells &&
                (board ? board->gameTime() : session.runtime().gameTime())==gameTime && (!board || board->pressure().remaining()==remaining),
                "Tutorial Stomped Draw advanced RNG, grid, pressure or either simulation clock");
            SDL_Rect after{}; SDL_RenderGetClipRect(renderer.get(),&after);
            expect(SDL_RenderIsClipEnabled(renderer.get()) && after.x==incoming.x && after.y==incoming.y && after.w==incoming.w && after.h==incoming.h,
                "Tutorial Stomped Draw changed caller clip");
            expect(SDL_RenderReadPixels(renderer.get(),nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),640*4)==0,SDL_GetError());
            unsigned changed=0; for (std::size_t i=0; i<pixels.size(); ++i) { if (base[i]!=pixels[i]) { ++changed; } }
            expect(overlay.visible() ? changed>500 : changed==0,"Tutorial Stomped visibility did not agree with rendered pixels");
            auto* image=SDL_CreateRGBSurfaceWithFormatFrom(pixels.data(),640,480,32,640*4,SDL_PIXELFORMAT_ARGB8888); expect(image,SDL_GetError());
            const int saved=SDL_SaveBMP(image,(output/name).u8string().c_str()); SDL_FreeSurface(image); expect(saved==0,SDL_GetError());
            SDL_RenderSetClipRect(renderer.get(),nullptr);
        };
        expect(session.supportsStomped() && !session.stomped(),"Factory-enabled Tutorial started on the wrong backend");
        wait(1); next(2); next(3); capture("tutorial-stomped-link.bmp");
        const auto& links=*session.step(); press({links.x+10,links.y+139,140,18},1001); update();
        expect(session.flow().enteredState()==66 && session.flow().state()==67 && session.stomped() && factories==1 && !overlay.visible(),
            "Stomped link did not create exactly one actual board and queue the first explanation");
        expect(session.gameGeneration()==1 && session.stomped()->isTutorial() && session.stomped()->dynamites().count()==0 &&
            session.stomped()->pendingEggBonus()==0,"Native Stomped entry did not create a Tutorial board and clear attachments/reward");
        expect(inheritedRandom.has_value(),"Stomped factory did not receive the continued application RNG");
        {
            StompedBoardPreview reference(renderer.get(),1,resources,StompedLevels::load(resources,"default.egg"),2,12345,
                StompedBoardPreview::Start::Arrival,{}, {},std::optional<EggRandom>{*inheritedRandom},true);
            reference.clearTutorialDynamites();
            expect(session.stomped()->grid().cells==reference.grid().cells && session.stomped()->randomPreview()==reference.randomPreview(),
                "Stomped replacement did not use both inherited application RNG streams");
            StompedBoardPreview fresh(renderer.get(),1,resources,StompedLevels::load(resources,"default.egg"),2,12345,
                StompedBoardPreview::Start::Arrival,{}, {},{},true);
            expect(session.stomped()->randomPreview()!=fresh.randomPreview(),"Stomped replacement reseeded application RNG from the startup seed");
        }
        const float initialPreparedLastRow=session.stomped()->grid().lastRow;
        const auto oldTicks=session.runtime().ticks(); const auto oldRandom=session.runtime().randomPreview();
        wait(67); capture("tutorial-stomped-67.bmp");
        auto& board=*session.stomped();
        next(68); capture("tutorial-stomped-68.bmp"); next(69); capture("tutorial-stomped-69.bmp");
        next(70); capture("tutorial-stomped-70.bmp"); next(71);
        for (int tick=0; tick<4000 && (board.enteringRound() || board.changingCharge()); ++tick) { update(); }
        expect(!board.enteringRound() && !board.changingCharge() && !session.click(),"Stomped explanation did not settle with firing blocked");
        for (int row=4; row<=9; ++row) { for (int column=0; column<=9; ++column) {
            expect((board.grid().cell(column,row)&255)==0,"Arrival reload did not apply native Tutorial row4..9/column0..9 trim");
        } }
        expect(board.grid().lastRow==initialPreparedLastRow,"Tutorial trim recomputed lastRow instead of retaining the native prepared value");
        capture("tutorial-stomped-71.bmp"); next(72); noContinue();
        expect(board.pressure().remaining()==5,"Mama Meter lesson did not apply native entry72 pressure");
        capture("tutorial-stomped-72.bmp");
        session.setPaused(true); const auto pausedTick=session.activeTicks(), pausedTime=board.gameTime(); const auto pausedRandom=board.randomPreview();
        for (int tick=0; tick<100; ++tick) { update(); }
        expect(session.paused() && session.activeTicks()==pausedTick && board.gameTime()==pausedTime && board.randomPreview()==pausedRandom &&
            board.pressure().remaining()==5,"Pause did not delegate to and freeze the active Stomped board");
        session.setPaused(false);
        unsigned firstShots=0; bool firstShotFrame=false;
        for (int tick=0; tick<10000 && session.flow().state()==72; ++tick) {
            if (board.hasLoadedEgg() && !board.shotInFlight() && !board.enteringRound() && !board.changingCharge()) {
                session.aim(250+board.horizontalOffset(),40);
                if (session.click()) { ++firstShots; expect(board.shotInFlight(),"Tutorial click did not launch a real Stomped egg"); }
            }
            update(); if (!firstShotFrame && firstShots==1 && board.shotInFlight()) { capture("tutorial-stomped-72-shot.bmp"); firstShotFrame=true; }
        }
        expect(firstShots>=2 && session.flow().state()==73 && board.pressure().remaining()<4,
            "Real completed shots did not move Mama Meter below four and advance lesson72");
        wait(73); capture("tutorial-stomped-73.bmp");
        expect(!session.click(),"Mama getting-mad explanation left firing enabled");
        next(74); noContinue(); capture("tutorial-stomped-74.bmp"); const int beforeWrap=board.pressure().remaining();
        unsigned wrapShots=0;
        for (int tick=0; tick<10000 && session.flow().state()==74; ++tick) {
            if (board.hasLoadedEgg() && !board.shotInFlight() && !board.enteringRound() && !board.changingCharge()) {
                session.aim(250+board.horizontalOffset(),40);
                if (session.click()) { ++wrapShots; expect(board.shotInFlight(),"Meter-wrap click did not launch a real Stomped egg"); }
            }
            update();
        }
        expect(beforeWrap<=4 && wrapShots>=unsigned(beforeWrap) && session.flow().state()==75 && board.pressure().remaining()>4,
            "Real completed shots did not wrap Mama Meter above four and advance lesson74");
        wait(75); capture("tutorial-stomped-75.bmp"); next(76); capture("tutorial-stomped-76.bmp");
        next(77); capture("tutorial-stomped-77.bmp"); next(78); capture("tutorial-stomped-78.bmp");
        expect(factories==1 && session.runtime().ticks()==oldTicks && session.runtime().randomPreview()==oldRandom,
            "Stomped teaching repeated replacement or advanced the inactive Endless backend");
        press(overlay.continueBounds(),100);
        for (int tick=0; tick<30 && !session.unsupportedEntry(); ++tick) { update(); }
        expect(session.unsupportedEntry()==79 && session.flow().enteredState()==78,"Unsupported Fossil replacement was fabricated");
        const auto frozenTick=session.activeTicks(); const auto frozenRandom=board.randomPreview();
        for (int tick=0; tick<50; ++tick) { update(); }
        expect(session.activeTicks()==frozenTick && board.randomPreview()==frozenRandom,"Unsupported boundary advanced Stomped simulation");
        std::cout << "Tutorial Stomped SDL link, real board, completed-shot pressure/wrap, pause, rendering and boundary79 passed\n";
        return 0;
    } catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
