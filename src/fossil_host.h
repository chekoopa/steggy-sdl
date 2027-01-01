#pragma once
#include "fossil_session.h"
#include "high_scores.h"
#include <functional>
#include <memory>

class ComboAnnouncements;
class FossilEndScreen;
struct RestoredFossil;
struct FossilCampaignState;

// App-owned ordinary Fossil campaign; the app owns dialogs and score storage.
class FossilHost {
public:
    using SidebarPainter=std::function<void(SdlUiGraphics&)>;
    FossilHost(SDL_Renderer*,Uint32,const ImageLoader&,EggRandom,FossilMode,
        std::shared_ptr<ComboAnnouncements> actor={},
        HighScoreTable scores=HighScoreTable::defaults(HighScoreMode::Fossil));
    FossilHost(SDL_Renderer*,Uint32,const ImageLoader&,RestoredFossil,
        HighScoreTable scores=HighScoreTable::defaults(HighScoreMode::Fossil));
    ~FossilHost();
    FossilHost(const FossilHost&)=delete;
    FossilHost& operator=(const FossilHost&)=delete;
    bool handleEvent(const SDL_Event&,bool focused);
    void update();
    void draw(const SidebarPainter& = {});
    void suspendInput();
    void setAudio(AudioSink*);
    void resumeMusic(); // Restore output from gameplay/Museum state without replaying SFX.
    void setModalPaused(bool);
    bool paused() const;
    FossilSession& session();
    const FossilSession& session() const;
    FossilRuntime& game();
    const FossilRuntime& game() const;
    FossilMode mode() const;
    int difficulty() const { return 2; }
    EggRandom randomState() const;
    FossilCampaignState campaignState() const;
    bool canSave() const;
    bool takeSaveRequest();
    unsigned gameOverTicks() const;
    const FossilEndScreen* results() const;
    bool resultsBegan() const;
    bool takeResultsRequest();
    void setScores(HighScoreTable);
    bool takeNewGameRequest();
    bool takeExitRequest();
    bool takeOptionsRequest();
    bool takeReplayRequest();
    int cursorKind() const;
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
