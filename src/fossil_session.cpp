#include "fossil_session.h"
#include "fossil_museum.h"
#include <stdexcept>

FossilSession::FossilSession(std::unique_ptr<FossilRuntime> game, MuseumFactory factory)
    : game_(std::move(game)), museumFactory_(std::move(factory))
{
    if (!game_) { throw std::invalid_argument("Missing Fossil game"); }
}
FossilSession::~FossilSession() = default;
void FossilSession::setPaused(bool value)
{
    game_->setPaused(value); museumCaptured_ = museumHover_ = false;
    if (museum_) { museum_->handleEvent(SDL_Event{},false); }
}
bool FossilSession::createMuseum(bool automatic)
{
    if (!museumFactory_) { missingMuseumBackend_ = true; return false; }
    FossilMuseumCollection state;
    state.firstFossil = state.currentFossil = game_->field().config.fossil;
    state.currentPart = game_->field().config.part; state.page = savedPage_;
    // Source masks remain zero until the NEXT round's Init. Automatic
    // 42D000 reveals its newly collected part over that previous image.
    auto window = museumFactory_(state);
    if (!window) { throw std::runtime_error("Museum factory returned no controller"); }
    if (automatic) { window->revealCollectedFragment(); }
    else { window->setPage(savedPage_); }
    museum_ = std::move(window); game_->setMuseumActive(true);
    museumCaptured_ = museumHover_ = false; missingMuseumBackend_ = false;
    return true;
}
bool FossilSession::openMuseum()
{
    if (nextFragmentUnsupported_) { return false; }
    if (museum_) { closePending_ = true; return true; }
    return createMuseum(false);
}
void FossilSession::closeMuseum()
{
    if (!museum_) { closePending_ = false; return; }
    savedPage_ = museum_->page();
    const bool advance = museum_->revealing();
    museum_.reset(); game_->setMuseumActive(false); closePending_ = false;
    // 40A930 would initialize part2 here. Keep this explicit verified boundary
    // until its configuration/generator is ported; never replay part1 silently.
    if (advance) { nextFragmentUnsupported_ = true; }
}
void FossilSession::update()
{
    if (paused() || nextFragmentUnsupported_ || missingMuseumBackend_) { return; }
    if (museum_) {
        museum_->update(game_->scriptGates().countdown336 != 0);
        if (museum_->takeCloseRequest()) { closePending_ = true; }
        if (closePending_) { closeMuseum(); }
    }
    if (nextFragmentUnsupported_) { return; }
    game_->update(); // Museum-active game returns without a simulation tick.
    if (!museum_ && game_->takeMuseumRequest()) { createMuseum(true); }
}
bool FossilSession::handleMuseumEvent(const SDL_Event& event, bool focused)
{
    if (!focused || paused() || nextFragmentUnsupported_) {
        museumCaptured_ = museumHover_ = false;
        if (museum_) { museum_->handleEvent(event,false); }
        return false;
    }
    const auto bounds = museumButtonBounds();
    const auto inside = [&](int x, int y) { const SDL_Point p{x,y}; return SDL_PointInRect(&p,&bounds) != 0; };
    if (event.type == SDL_MOUSEMOTION) { museumHover_ = inside(event.motion.x,event.motion.y); }
    if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) {
        museumHover_ = inside(event.button.x,event.button.y);
        if (museumHover_) { museumCaptured_ = true; return true; }
    }
    if (event.type == SDL_MOUSEBUTTONUP && event.button.button == SDL_BUTTON_LEFT) {
        const bool captured = museumCaptured_; museumCaptured_ = false;
        museumHover_ = inside(event.button.x,event.button.y);
        if (captured) { if (museumHover_) { openMuseum(); } return true; }
    }
    if (!museum_) { return false; }
    const bool handled = museum_->handleEvent(event,true);
    // Keep Sidebar New Game/Exit and diagnostic Pause usable, while clicks in
    // the Museum field cannot fall through to the slingshot behind it.
    if (event.type == SDL_MOUSEBUTTONDOWN || event.type == SDL_MOUSEBUTTONUP) { return handled || event.button.x >= 150; }
    if (event.type == SDL_MOUSEMOTION) { return handled || museumCaptured_ || event.motion.x >= 150; }
    return handled || event.type == SDL_MOUSEWHEEL;
}
