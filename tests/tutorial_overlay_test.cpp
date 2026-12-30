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
    SDL_Event event{};
    event.type = type; event.button.windowID = 1; event.button.button = SDL_BUTTON_LEFT;
    event.button.state = type == SDL_MOUSEBUTTONDOWN ? SDL_PRESSED : SDL_RELEASED;
    event.button.clicks = 1; event.button.x = bounds.x+bounds.w/2; event.button.y = bounds.y+bounds.h/2;
    return event;
}
class Preview {
public:
    Preview(SDL_Renderer* renderer, const ImageLoader& resources, std::filesystem::path output)
        : renderer_(renderer), output_(std::move(output)), session_(12345,[renderer,&resources](EggRandom random) {
              return std::make_unique<StompedBoardPreview>(renderer,1,resources,StompedLevels::load(resources,"default.egg"),2,
                  12345,StompedBoardPreview::Start::Arrival,std::shared_ptr<ComboAnnouncements>{},std::shared_ptr<Sexy::LegacyMTRand>{},
                  std::optional<EggRandom>(random),true);
          }), view_(renderer,resources), overlay_(renderer,1,resources)
    {
        overlay_.sync(session_);
    }
    void update()
    {
        const auto ticks = session_.activeTicks(), generation = session_.gameGeneration(); session_.update();
        if (session_.gameGeneration() != generation) { view_.reset(); ++viewResets_; }
        else if (!session_.stomped() && session_.activeTicks() != ticks) { view_.update((session_.runtime().bonusMask()&1) != 0); ++viewUpdates_; }
        overlay_.sync(session_);
    }
    void waitStep(int state, unsigned limit = 1000)
    {
        if (state == 50) { state = 51; }
        for (unsigned tick = 0; tick < limit && (!session_.step() || session_.step()->state != state); ++tick) {
            expect(!session_.unsupportedEntry(),"Unexpected unsupported Tutorial entry"); update();
        }
        expect(session_.step() && session_.step()->state == state && overlay_.visible(),"Tutorial did not show the expected scene");
    }
    void pressContinue()
    {
        expect(session_.step() && !session_.step()->waitForGame && overlay_.visible(),"Continue requested outside an explanatory scene");
        const auto state = session_.flow().state(); const auto bounds = overlay_.continueBounds();
        expect(overlay_.handleEvent(mouse(SDL_MOUSEBUTTONDOWN,bounds),true),"Continue did not capture mouse down");
        expect(overlay_.takeRequest() == -1,"Continue submitted on mouse down");
        expect(overlay_.handleEvent(mouse(SDL_MOUSEBUTTONUP,bounds),true),"Continue did not consume captured mouse up");
        expect(session_.flow().state() == state && overlay_.transitionPending(),"Button callback changed session before event-batch commit");
        const int request = overlay_.takeRequest();
        expect(request == 100 && overlay_.takeRequest() == -1,"Continue request was missing or delivered twice");
        expect(session_.button(request),"Session rejected the real Continue callback");
        overlay_.sync(session_); expect(!overlay_.visible(),"Continue did not immediately hide the old overlay");
    }
    void pressEndlessLink()
    {
        expect(session_.step() && session_.step()->state == 3 && session_.step()->modeLinks,"Endless link requested outside the mode-link explanation");
        const auto& step = *session_.step(); const SDL_Rect bounds{step.x+10,step.y+120,140,18};
        expect(overlay_.handleEvent(mouse(SDL_MOUSEBUTTONDOWN,bounds),true),"Endless link did not capture mouse down");
        expect(overlay_.takeRequest() == -1,"Endless link submitted on mouse down");
        expect(overlay_.handleEvent(mouse(SDL_MOUSEBUTTONUP,bounds),true),"Endless link did not consume captured mouse up");
        const int request = overlay_.takeRequest();
        expect(request == 1000 && overlay_.takeRequest() == -1 && session_.flow().state() == 3,
            "Endless link lost its original callback id or changed session before event-batch commit");
        expect(session_.button(request),"Session rejected the real Endless link callback");
        overlay_.sync(session_); expect(!overlay_.visible(),"Endless link did not immediately hide the mode-link explanation");
    }
    void continueTo(int state)
    {
        while (!session_.step() || session_.step()->state < state) {
            if (!session_.step()) { waitStep(session_.flow().state()); }
            if (session_.step()->state == state) { break; }
            pressContinue(); waitStep(session_.flow().state());
        }
        expect(session_.step()->state == state,"Tutorial skipped the requested scene");
    }
    void cancelCapture()
    {
        const auto bounds = overlay_.continueBounds();
        expect(overlay_.handleEvent(mouse(SDL_MOUSEBUTTONDOWN,bounds),true),"Focus test did not capture Continue");
        SDL_Event lost{}; lost.type = SDL_WINDOWEVENT; lost.window.windowID = 1; lost.window.event = SDL_WINDOWEVENT_FOCUS_LOST;
        expect(!overlay_.handleEvent(lost,false),"Unfocused overlay retained input capture");
        overlay_.handleEvent(mouse(SDL_MOUSEBUTTONUP,bounds),true);
        expect(overlay_.takeRequest() == -1 && session_.step() && session_.step()->state == 1,
            "Mouse release after focus loss submitted a stale Continue");
    }
    void expectNoContinue()
    {
        expect(session_.step() && session_.step()->waitForGame,"No-Continue check requires a practical lesson");
        const auto bounds = overlay_.continueBounds();
        expect(!overlay_.handleEvent(mouse(SDL_MOUSEBUTTONDOWN,bounds),true),"Practical lesson exposed Continue");
        overlay_.handleEvent(mouse(SDL_MOUSEBUTTONUP,bounds),true);
        expect(overlay_.takeRequest() == -1,"Practical lesson emitted a Continue request");
    }
    std::vector<std::uint32_t> capture(const char* name)
    {
        SDL_RenderSetClipRect(renderer_,nullptr);
        SDL_SetRenderDrawColor(renderer_,24,28,32,255); SDL_RenderClear(renderer_);
        const SDL_Rect incoming{10,15,620,450}; SDL_RenderSetClipRect(renderer_,&incoming);
        const auto random = session_.runtime().randomPreview(); const auto ticks = session_.runtime().ticks();
        const auto gameTime = session_.runtime().gameTime(); const auto state = session_.flow().state();
        const auto delay = session_.flow().entryDelay(); const auto cells = session_.runtime().field().grid.cells;
        if (session_.stomped()) { session_.stomped()->draw(); } else { view_.draw(session_.runtime(),250,40); }
        const auto base = pixels();
        overlay_.draw();
        expect(session_.runtime().randomPreview() == random && session_.runtime().ticks() == ticks &&
            session_.runtime().gameTime() == gameTime && session_.flow().state() == state &&
            session_.flow().entryDelay() == delay && session_.runtime().field().grid.cells == cells,
            "Tutorial Draw changed RNG, game/Tutor clocks or the actual grid");
        SDL_Rect after{}; SDL_RenderGetClipRect(renderer_,&after);
        expect(SDL_RenderIsClipEnabled(renderer_) && after.x == incoming.x && after.y == incoming.y &&
            after.w == incoming.w && after.h == incoming.h,"Tutorial Draw changed caller clip");
        auto result = pixels(); unsigned changed = 0;
        for (std::size_t i = 0; i < result.size(); ++i) { if (base[i] != result[i]) { ++changed; } }
        bool onScreen = false;
        if (overlay_.visible() && session_.step()) {
            const auto& s = *session_.step(); const SDL_Rect bounds{s.x,s.y,s.width,s.height};
            onScreen = SDL_HasIntersection(&bounds,&incoming);
        }
        expect(onScreen ? changed > 500 : changed == 0,"Tutorial on-screen geometry did not agree with rendered pixels");
        auto* image = SDL_CreateRGBSurfaceWithFormatFrom(result.data(),640,480,32,640*4,SDL_PIXELFORMAT_ARGB8888);
        expect(image != nullptr,SDL_GetError());
        const int saved = SDL_SaveBMP(image,(output_/name).u8string().c_str()); SDL_FreeSurface(image);
        expect(saved == 0,SDL_GetError()); SDL_RenderSetClipRect(renderer_,nullptr);
        return result;
    }
    void expectMarkedEggShake()
    {
        const auto& grid = session_.runtime().field().grid;
        expect((grid.cell(4,3)&0x1ff) == 0x103,"Green demonstration did not mark its actual egg");
        const auto original = capture("tutorial-25-ready.bmp");
        // Native grid coordinates: field translation 150, left 250-width/2,
        // odd-row stagger 16, egg center +16, and row pitch 33.
        const int centerX = 150+250-session_.runtime().field().width/2+16+4*33+16;
        const int centerY = int(grid.originY)+3*33;
        unsigned changed = 0;
        for (int attempt = 0; attempt < 4 && changed <= 20; ++attempt) {
            const auto shaken = capture("tutorial-25-shake.bmp"); changed = 0;
            for (int y = centerY-24; y <= centerY+24; ++y) { for (int x = centerX-24; x <= centerX+24; ++x) {
                expect(x >= 0 && x < 640 && y >= 0 && y < 480,"Marked egg shake check is outside the visible field");
                const auto index = std::size_t(y*640+x);
                if (original[index] != shaken[index]) { ++changed; }
            } }
        }
        expect(changed > 20,"Marked green egg did not visibly shake between Draw calls");
    }
    TutorialSession& session() { return session_; }
    TutorialOverlay& overlay() { return overlay_; }
    std::uint64_t viewUpdates() const { return viewUpdates_; }
    std::uint64_t viewResets() const { return viewResets_; }
private:
    std::vector<std::uint32_t> pixels()
    {
        std::vector<std::uint32_t> result(640*480);
        expect(SDL_RenderReadPixels(renderer_,nullptr,SDL_PIXELFORMAT_ARGB8888,result.data(),640*4) == 0,SDL_GetError());
        return result;
    }
    SDL_Renderer* renderer_;
    std::filesystem::path output_;
    TutorialSession session_;
    EndlessView view_;
    TutorialOverlay overlay_;
    std::uint64_t viewUpdates_ = 0, viewResets_ = 0;
};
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
        ImageLoader resources(std::filesystem::u8path(argv[1]));
        const auto output = std::filesystem::u8path(argv[2]); std::filesystem::create_directories(output);
        {
            Preview linked(renderer.get(),resources,output); linked.waitStep(1); linked.continueTo(3); linked.capture("tutorial-03-link.bmp");
            linked.pressEndlessLink(); linked.update();
            expect(linked.session().flow().enteredState() == 50 && linked.session().flow().state() == 51 && linked.viewResets() == 1 &&
                linked.session().runtime().sectionResetCount() == 1 && !linked.overlay().visible(),"SDL Endless link did not replace one actual game and reset presentation");
            linked.capture("tutorial-50-link-hidden.bmp"); linked.waitStep(51); linked.capture("tutorial-51-link.bmp");
            expect(linked.viewResets() == 1 && linked.session().runtime().sectionResetCount() == 1,"Endless link repeated its section replacement");
        }
        Preview preview(renderer.get(),resources,output);
        expect(!preview.overlay().visible(),"Tutorial showed text before initial delay");
        preview.capture("tutorial-startup.bmp"); preview.waitStep(1); preview.capture("tutorial-01.bmp");
        preview.cancelCapture(); preview.pressContinue();
        for (int tick = 0; tick < 25; ++tick) {
            preview.update(); expect(!preview.overlay().visible(),"Continue delay showed an overlay before 25 ticks elapsed");
        }
        preview.capture("tutorial-hidden.bmp"); preview.update(); preview.waitStep(2); preview.capture("tutorial-02.bmp");
        preview.continueTo(3); preview.capture("tutorial-03.bmp");
        preview.continueTo(14); preview.capture("tutorial-14.bmp");
        expect(preview.session().runtime().activeChargeSwap(),"Red recipe did not issue a real charge swap");
        preview.continueTo(16);
        auto& game = preview.session().runtime();
        for (int tick = 0; tick < 250 && (game.activeChargeSwap() || game.field().grid.originY < -11); ++tick) { preview.update(); }
        expect(preview.session().step() && preview.session().step()->state == 16 && game.shots().loaded() && game.shots().loaded()->type() == 1,
            "Red lesson advanced without a match or did not load red");
        preview.capture("tutorial-16.bmp");
        preview.expectNoContinue();
        game.aim(250,40); expect(bool(game.click().flightId),"Red demonstration could not launch an actual shot");
        preview.update(); preview.capture("tutorial-red-shot.bmp"); preview.waitStep(17);
        expect((game.field().grid.cell(4,3)&255) == 0 && (game.field().grid.cell(4,0)&255) == 2,
            "Red shot did not clear the red target while preserving its blue anchor");
        preview.continueTo(20); expect(game.activeChargeSwap(),"Blue recipe did not issue a real charge swap");
        preview.continueTo(21);
        for (int tick = 0; tick < 300 && (game.activeChargeSwap() || game.field().grid.originY < -11); ++tick) { preview.update(); }
        expect(preview.session().step() && preview.session().step()->state == 21 && game.shots().loaded() && game.shots().loaded()->type() == 2,
            "Blue lesson advanced without a match or did not load blue");
        preview.capture("tutorial-21.bmp"); game.aim(250,40);
        expect(bool(game.click().flightId),"Blue demonstration could not launch an actual shot");
        preview.update(); preview.capture("tutorial-blue-shot.bmp"); preview.waitStep(22);
        expect((game.field().grid.cell(5,2)&255) == 0 && (game.field().grid.cell(6,5)&255) == 0 && !game.fallingEggs().empty(),
            "Blue match did not clear its target and detach the red pair");
        preview.continueTo(23); preview.capture("tutorial-23.bmp");
        expect(game.field().grid.cell(4,4) == 18 && game.field().grid.cell(4,5) == 19,"Rock explanation did not install its actual grid");
        preview.continueTo(25); preview.capture("tutorial-25-entry.bmp");
        expect(game.activeChargeSwap(),"Green recipe did not issue a real charge swap");
        for (int tick = 0; tick < 300 && (game.activeChargeSwap() || game.field().grid.originY < -11); ++tick) { preview.update(); }
        expect(game.shots().loaded() && game.shots().loaded()->type() == 3 && !game.shots().loaded()->bonus(),
            "Green practical lesson did not load the expected ordinary green egg");
        preview.expectMarkedEggShake(); preview.continueTo(27); preview.expectNoContinue(); preview.capture("tutorial-27.bmp");
        game.aim(250,40); expect(bool(game.click().flightId),"Green baby demonstration could not launch an actual shot");
        preview.update(); preview.capture("tutorial-green-shot.bmp"); preview.waitStep(28); preview.expectNoContinue();
        expect(!game.debris().hatchlings.empty() && game.babiesHatched() == 1 && game.rewardsIssued() == 0,
            "Green match did not create its real bonus baby before the natural reward");
        preview.capture("tutorial-28-baby.bmp");
        for (int tick = 0; tick < 70; ++tick) { preview.update(); }
        expect(!game.debris().hatchlings.empty() && !game.rewardsIssued(),"Baby did not remain visible during its natural fall");
        preview.capture("tutorial-28-fall.bmp");
        for (int tick = 0; tick < 1000 && !game.rewardsIssued(); ++tick) { preview.update(); }
        expect(game.rewardsIssued() == 1 && game.debris().hatchlings.empty() && game.pendingBonus() == 20 &&
            preview.session().flow().state() == 28,"Baby did not reach its natural off-screen reward boundary");
        preview.expectNoContinue(); preview.capture("tutorial-28-reward.bmp");
        unsigned fired = 0;
        for (int tick = 0; tick < 1500 && preview.session().flow().state() == 28; ++tick) {
            if (game.shots().loaded()) { game.aim(250,40); if (game.click().flightId) { ++fired; } }
            preview.update();
        }
        expect(fired >= 1 && preview.session().flow().state() == 29 && game.shots().loaded() && game.shots().loaded()->bonus() != 0,
            "Reward lesson did not observe a bonus egg loaded through the real feeder");
        const auto bonus = game.shots().loaded()->bonus(); preview.waitStep(29);
        expect(game.shots().loaded()->bonus() == bonus && !game.activeChargeSwap() && !game.click().accepted,
            "Bonus explanation changed the natural loaded bonus or failed to block firing");
        preview.capture("tutorial-29-bonus.bmp");
        for (int tick = 0; tick < 120; ++tick) { preview.update(); }
        expect(game.shots().loaded() && game.shots().loaded()->bonus() == bonus && preview.session().flow().state() == 29,
            "Settling the scene changed the explained bonus egg");
        preview.capture("tutorial-29-settled.bmp"); preview.continueTo(30);
        expect(game.shots().loaded()->bonus() == bonus && !game.click().accepted,"Bonus instructions changed the natural loaded bonus or enabled firing");
        preview.capture("tutorial-30.bmp");
        preview.continueTo(31); preview.capture("tutorial-31-entry.bmp");
        expect(game.field().grid.lastRow == 9 && game.field().grid.eggTypeLimit() == 3 && game.field().dynamites.count() == 0,
            "Bonus catalogue did not retain the native generated field without dynamite attachments");
        for (int tick = 0; tick < 300 && game.field().grid.originY < -11; ++tick) { preview.update(); }
        preview.capture("tutorial-31.bmp"); preview.continueTo(32); preview.capture("tutorial-32.bmp");
        preview.continueTo(34); preview.capture("tutorial-34.bmp");
        preview.continueTo(38); preview.capture("tutorial-38-entry.bmp");
        expect(game.activeChargeSwap(),"Duration explanation did not request its Lightbulb charge through NextEgg");
        for (int tick = 0; tick < 150 && game.activeChargeSwap(); ++tick) { preview.update(); }
        expect(game.shots().loaded() && game.shots().loaded()->type() == 2 && game.shots().loaded()->bonus() == 1 && game.bonusMask() == 0,
            "Duration explanation did not prepare a real blue Lightbulb egg before activation");
        preview.capture("tutorial-38.bmp"); preview.continueTo(39); preview.expectNoContinue();
        for (int tick = 0; tick < 300 && game.field().grid.originY < -11; ++tick) { preview.update(); }
        expect(game.shots().loaded() && game.shots().loaded()->type() == 2 && game.shots().loaded()->bonus() == 1 && !game.activeChargeSwap(),
            "Lightbulb practical lesson changed its already prepared charge");
        preview.capture("tutorial-39.bmp"); game.aim(250,40);
        expect(bool(game.click().flightId),"Lightbulb practical lesson could not fire its actual bonus egg");
        preview.update(); preview.capture("tutorial-lightbulb-shot.bmp");
        for (int tick = 0; tick < 200 && game.bonuses().collections().empty(); ++tick) { preview.update(); }
        expect(game.bonuses().collections().size() == 1 && game.bonuses().collections().front().type == 1 &&
            game.bonuses().collections().front().ticks == 19 && game.bonusMask() == 0 && preview.session().flow().state() == 39,
            "Lightbulb shot did not create its native in-transit collection before activating");
        preview.capture("tutorial-39-collection.bmp");
        for (int tick = 0; tick < 9; ++tick) { preview.update(); }
        expect(game.bonusMask() == 0 && preview.session().flow().state() == 39,"Lightbulb lesson advanced before collection arrival");
        preview.capture("tutorial-39-collection-moving.bmp");
        preview.waitStep(40);
        expect((game.bonusMask()&1) && game.bonuses().active(1) && game.bonuses().collections().empty() && !game.click().accepted,
            "Kroney orbit explanation did not follow actual Lightbulb activation");
        preview.capture("tutorial-40.bmp");
        preview.continueTo(41); preview.capture("tutorial-41-entry.bmp");
        expect(game.field().grid.lastRow == 9 && game.field().grid.eggTypeLimit() == 4 && game.field().dynamites.count() > 0,
            "Losing-game explanation did not retain the native nine-color generated puzzle and its attachments");
        for (int tick = 0; tick < 300 && game.field().grid.originY < -11; ++tick) { preview.update(); }
        preview.capture("tutorial-41.bmp"); preview.continueTo(42); preview.capture("tutorial-42.bmp");
        preview.continueTo(43); preview.expectNoContinue(); preview.capture("tutorial-43.bmp");
        unsigned dangerShots = 0;
        for (int tick = 0; tick < 20000 && preview.session().flow().state() == 43; ++tick) {
            if (game.shots().loaded() && game.shots().flights().empty()) { game.aim(250,40); if (game.click().flightId) { ++dangerShots; } }
            preview.update();
        }
        expect(dangerShots > 0 && preview.session().flow().state() == 44 && game.dangerTicks() > 30 &&
            game.motion().phase() == EndlessMotion::Phase::Playing,"Actual shots did not reach the warning-line lesson naturally");
        preview.waitStep(44); preview.capture("tutorial-44.bmp");
        const auto frozenTick = game.ticks(), frozenTime = game.gameTime(), frozenView = preview.viewUpdates();
        const auto frozenRandom = game.randomPreview(); const auto frozenDanger = game.dangerTicks();
        const auto frozenSand = game.kroney().remaining(); const auto frozenCells = game.field().grid.cells;
        const auto bonusClocks = [&] {
            std::vector<int> result; for (const auto& effect : game.bonuses().effects()) { result.push_back(effect.remaining); }
            return result;
        };
        const auto frozenBonus = bonusClocks();
        expect(game.scriptGates().countdown336 == 1 && !preview.session().paused(),"Warning explanation did not freeze only the game");
        for (int tick = 0; tick < 400; ++tick) { preview.update(); }
        expect(game.ticks() == frozenTick && game.gameTime() == frozenTime && preview.viewUpdates() == frozenView &&
            game.randomPreview() == frozenRandom && game.dangerTicks() == frozenDanger && game.kroney().remaining() == frozenSand &&
            game.field().grid.cells == frozenCells && bonusClocks() == frozenBonus,
            "Warning explanation advanced the frozen game, MT, bonus or view animation clocks");
        preview.capture("tutorial-44-frozen.bmp"); const std::string warning = preview.session().step()->messageKey;
        preview.pressContinue();
        expect(game.scriptGates().countdown336 == 0 && game.ticks() == frozenTick,"SDL Continue44 did not clear game336 during event-batch commit");
        preview.update(); expect(game.ticks() == frozenTick+1,"Game did not resume on the first update after SDL Continue44");
        preview.waitStep(45); preview.expectNoContinue();
        expect(preview.session().step()->x == -5000 && warning == preview.session().step()->messageKey,
            "Off-screen loss sequence replaced the retained warning text");
        preview.capture("tutorial-45-offscreen.bmp"); bool crushing = false, fading = false;
        for (int tick = 0; tick < 1000 && (!preview.session().step() || preview.session().step()->state != 46); ++tick) {
            if (!crushing && game.motion().phase() == EndlessMotion::Phase::Crushing) { crushing = true; preview.capture("tutorial-45-crushing.bmp"); }
            if (!fading && game.motion().phase() == EndlessMotion::Phase::GameOver && game.motion().gameOverAlpha() > 0 && game.motion().gameOverAlpha() <= 50) {
                fading = true; preview.capture("tutorial-45-gameover.bmp");
            }
            preview.update();
        }
        expect(crushing && fading && preview.session().step() && preview.session().step()->state == 46 &&
            game.motion().gameOverAlpha() > 50 && game.scriptGates().countdown336 == 1,
            "Loss sequence did not naturally crush, fade and freeze on OUCH");
        preview.capture("tutorial-46.bmp");
        const auto endedTick = game.ticks(), endedTime = game.gameTime(), endedView = preview.viewUpdates();
        const auto endedRandom = game.randomPreview(); const auto endedAlpha = game.motion().gameOverAlpha();
        const auto endedCells = game.field().grid.cells;
        preview.continueTo(47); preview.capture("tutorial-47.bmp"); preview.continueTo(48); preview.capture("tutorial-48.bmp");
        preview.continueTo(49); preview.capture("tutorial-49.bmp");
        expect(game.ticks() == endedTick && game.gameTime() == endedTime && preview.viewUpdates() == endedView &&
            game.randomPreview() == endedRandom && game.motion().gameOverAlpha() == endedAlpha && game.field().grid.cells == endedCells,
            "Tutor46..49 failed to advance independently of the frozen game and view clocks");
        preview.pressContinue(); preview.waitStep(51); preview.capture("tutorial-51.bmp");
        expect(game.sectionResetCount() == 1 && preview.viewResets() == 1 && game.motion().phase() == EndlessMotion::Phase::Playing &&
            game.dangerTicks() == 0 && game.shots().acceptedClicks() == 0 && game.bonusMask() == 0,
            "Completed basics did not replace the lost game and reset its presentation exactly once");
        preview.continueTo(52); preview.capture("tutorial-52.bmp"); preview.continueTo(53); preview.capture("tutorial-53.bmp");
        preview.continueTo(54); preview.expectNoContinue(); preview.capture("tutorial-54.bmp");
        for (int tick = 0; tick < 500 && preview.session().flow().state() == 54; ++tick) {
            if (game.shots().loaded()) { game.aim(250,40); game.click(); }
            preview.update();
        }
        expect(preview.session().flow().state() == 55 && game.shots().acceptedClicks() > 3,
            "Endless practical lesson did not advance after four real clicks");
        preview.waitStep(55); preview.capture("tutorial-55.bmp"); preview.continueTo(56); preview.capture("tutorial-56.bmp");
        preview.continueTo(57); preview.expectNoContinue(); preview.capture("tutorial-57.bmp");
        expect(game.kroney().duration() == 10.f && game.scriptGates().inputBlocked580 == 1 && game.scriptGates().countdown336 == 0,
            "Whirley observation lesson did not accelerate Kroney while blocking shots");
        for (int tick = 0; tick < 2000 && preview.session().flow().state() == 57; ++tick) { preview.update(); }
        expect(preview.session().flow().state() == 58 && !game.whirleys().empty() && game.whirleys().front().y() < 380 &&
            game.kroney().duration() == 100000.f,"Real Kroney elapsed event did not produce the observed Whirley");
        preview.waitStep(58); preview.capture("tutorial-58.bmp");
        const auto birdX = game.whirleys().front().x(), birdY = game.whirleys().front().y(), birdFrame = game.whirleys().front().frame();
        const auto birdTick = game.ticks(), birdView = preview.viewUpdates(); const auto birdRandom = game.randomPreview();
        expect(preview.session().step()->x == int(birdX) && preview.session().step()->y == int(double(birdY)-110) &&
            preview.session().step()->target && preview.session().step()->target->x == int(double(birdX)+150),
            "Whirley introduction confused its local panel X with its global arrow target");
        preview.pressContinue();
        expect(game.scriptGates().countdown336 == 1,"SDL Continue58 incorrectly unfreezes the game");
        preview.waitStep(59); preview.capture("tutorial-59.bmp"); preview.continueTo(60); preview.capture("tutorial-60.bmp");
        preview.continueTo(61); preview.capture("tutorial-61.bmp");
        expect(game.ticks() == birdTick && preview.viewUpdates() == birdView && game.randomPreview() == birdRandom &&
            game.whirleys().front().x() == birdX && game.whirleys().front().y() == birdY && game.whirleys().front().frame() == birdFrame,
            "Whirley explanation scenes advanced their frozen carrier or game/view clocks");
        preview.continueTo(62); preview.expectNoContinue(); preview.capture("tutorial-62.bmp");
        expect(game.scriptGates().countdown336 == 0 && game.whirleys().front().vx() == 0 && game.whirleys().front().vy() == 0 &&
            game.whirleys().front().maximumX() == 0 && game.whirleys().front().maximumY() == 0,
            "Stopped-carrier lesson did not zero all four native motion fields and resume the game");
        unsigned carrierShots = 0;
        for (int tick = 0; tick < 1500 && !game.whirleysShot(); ++tick) {
            if (game.shots().loaded() && game.shots().flights().empty()) {
                const auto carry = game.whirleys().front().carryCenter(); game.aim(carry.x,carry.y);
                if (game.click().flightId) { ++carrierShots; }
            }
            preview.update();
        }
        expect(carrierShots > 0 && game.whirleysShot() == 1 && !game.whirleys().empty() &&
            game.whirleys().front().phase() == Whirley::Phase::Shot && preview.session().flow().state() == 62,
            "Ordinary projectile did not hit the real carried-egg rectangle or lesson skipped departure");
        preview.capture("tutorial-62-whirley-shot.bmp");
        for (int tick = 0; tick < 200 && !game.whirleys().empty(); ++tick) {
            expect(preview.session().flow().state() == 62,"Whirley lesson advanced before complete departure"); preview.update();
        }
        expect(game.whirleys().empty() && preview.session().flow().state() == 63,"Whirley lesson did not wait for complete off-screen departure");
        preview.waitStep(63); preview.capture("tutorial-63.bmp"); const auto conclusionTick = game.ticks();
        const auto conclusionView = preview.viewUpdates(); const auto conclusionRandom = game.randomPreview();
        preview.continueTo(64); preview.capture("tutorial-64.bmp"); preview.continueTo(65); preview.capture("tutorial-65.bmp");
        expect(game.ticks() == conclusionTick && preview.viewUpdates() == conclusionView && game.randomPreview() == conclusionRandom &&
            game.sectionResetCount() == 1,"Endless conclusion repeated reset or advanced the frozen game/view clocks");
        preview.pressContinue();
        preview.waitStep(67); preview.capture("tutorial-67-from-basics.bmp");
        expect(preview.session().stomped() && !preview.session().unsupportedEntry() && game.ticks() == conclusionTick &&
            preview.session().gameGeneration() == 2 && preview.viewResets() == 2 && preview.session().stomped()->roundIndex() == 9,
            "Full basics/Endless route did not replace its frozen game with actual Normal Stomped exactly once");
        std::cout << "Tutorial SDL real-assets basics/Endless through65, real Stomped transition67, events and Draw invariants passed\n";
        return 0;
    } catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
