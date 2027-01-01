#include "fossil_session.h"
#include "fossil_museum.h"
#include "fossil_snapshot.h"
#include <stdexcept>

FossilSession::FossilSession(std::unique_ptr<FossilRuntime> game, MuseumFactory factory,RoundMaskFactory roundFactory)
    : game_(std::move(game)), museumFactory_(std::move(factory)),roundFactory_(std::move(roundFactory))
{
    if (!game_) { throw std::invalid_argument("Missing Fossil game"); }
    collection_.currentFossil=game_->field().config.fossil;
    collection_.currentPart=game_->field().config.part;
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
    const auto state=collectionState();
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
bool FossilSession::openMuseum(bool allowCompleted)
{
    if (nextFragmentUnsupported_ || (campaignComplete()&&!allowCompleted)) { return false; }
    if (museum_) {
        if(museum_->hasRex()) { return false; }
        closePending_ = true;return true;
    }
    return createMuseum(false);
}
void FossilSession::closeMuseum()
{
    if (!museum_) { closePending_ = false; return; }
    savedPage_ = museum_->page();
    const bool advance = museum_->revealing();
    if(advance) {
        const auto oldFossil=collection_.currentFossil,oldPart=collection_.currentPart;
        if(oldFossil==15 && oldPart==3) { game_->finishCampaign(); }
        else if(roundFactory_) {
            const int nextFossil=oldPart==3 ? oldFossil+1 : oldFossil;
            const int nextPart=oldPart==3 ? 1 : oldPart+1;
            const auto config=fossilRound(game_->field().config.mode,nextFossil,nextPart);
            const auto mask=roundFactory_(config);
            game_->advanceFragment(config,mask);
            pendingMaskCommit_={{oldFossil,(1u<<oldPart)-1u}};
            collection_.currentFossil=nextFossil;collection_.currentPart=nextPart;
        } else { nextFragmentUnsupported_=true; }
    }
    museum_.reset(); game_->setMuseumActive(false); closePending_ = false;
}
FossilMuseumCollection FossilSession::collectionState() const
{
    auto state=collection_;state.page=museum_ ? museum_->page() : savedPage_;return state;
}
FossilCampaignState FossilSession::campaignState() const
{
    FossilCampaignState state{collectionState(),pendingMaskCommit_,savedPage_,false,{},closePending_};
    if(museum_) { state.museum=museum_->state(); }
    return state;
}
void FossilSession::restoreCampaignState(const FossilCampaignState& state)
{
    if(museum_ || state.collection.currentFossil!=game_->displayRound().fossil ||
        state.collection.currentPart!=game_->displayRound().part || state.savedPage<0 ||
        (!state.museum&&state.collection.page!=state.savedPage) || state.pendingMaskCommit.has_value()!=game_->transitioning() ||
        state.museum.has_value()!=game_->museumActive()) {
        throw std::invalid_argument("Unsupported Fossil campaign ownership");
    }
    collection_=state.collection;pendingMaskCommit_=state.pendingMaskCommit;savedPage_=state.savedPage;
    museumCaptured_=museumHover_=false;
    if(state.museum) {
        if(!createMuseum(false)) { throw std::invalid_argument("Missing restored Museum factory"); }
        museum_->restoreState(*state.museum);
    }
    closePending_=state.closePending;
}
void FossilSession::update(bool museumWhilePaused)
{
    if ((paused()&&!museumWhilePaused) || nextFragmentUnsupported_ || missingMuseumBackend_ || campaignComplete()) { return; }
    updateMuseum(paused()||game_->scriptGates().countdown336 != 0);
    if (nextFragmentUnsupported_ || campaignComplete()) { return; }
    const auto generation=game_->roundGeneration();
    game_->update(); // Museum-active game returns without a simulation tick.
    if(game_->roundGeneration()!=generation && pendingMaskCommit_) {
        const auto [fossil,mask]=*pendingMaskCommit_;
        collection_.collectedMasks[std::size_t(fossil)]=mask;pendingMaskCommit_.reset();
    }
    if (!museum_ && game_->takeMuseumRequest()) { createMuseum(true); }
}
void FossilSession::updateMuseum(bool freeze336)
{
    if (museum_) {
        museum_->update(freeze336);
        if(museum_->takeCompletionBonusRequest()) { game_->awardCompletionBonus(); }
        if (museum_->takeCloseRequest()) { closePending_ = true; }
        if (closePending_) { closeMuseum(); }
    }
}
bool FossilSession::handleMuseumEvent(const SDL_Event& event, bool focused,bool allowPaused)
{
    if (!focused || (paused()&&!allowPaused) || nextFragmentUnsupported_ || (campaignComplete()&&!allowPaused)) {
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
        if (captured) { if (museumHover_) { openMuseum(allowPaused); } return true; }
    }
    if (!museum_) { return false; }
    const bool handled = museum_->handleEvent(event,true);
    // Keep Sidebar New Game/Exit and diagnostic Pause usable, while clicks in
    // the Museum field cannot fall through to the slingshot behind it.
    if (event.type == SDL_MOUSEBUTTONDOWN || event.type == SDL_MOUSEBUTTONUP) { return handled || event.button.x >= 150; }
    if (event.type == SDL_MOUSEMOTION) { return handled || museumCaptured_ || event.motion.x >= 150; }
    return handled || event.type == SDL_MOUSEWHEEL;
}
