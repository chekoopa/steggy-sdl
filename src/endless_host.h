#pragma once
#include "endless_runtime.h"
#include "high_scores.h"
#include "intro_menu_state.h"
#include <SDL.h>
#include <functional>
#include <memory>

class ComboAnnouncements;
class SdlUiGraphics;
class EndlessEndScreen;
struct AudioSink;

// App-owned ordinary Endless. The owner handles dialogs, score persistence,
// menu transitions and fresh Replay construction after the SDL event batch.
class EndlessHost {
public:
    using SidebarPainter=std::function<void(SdlUiGraphics&)>;
    EndlessHost(SDL_Renderer*,Uint32 windowId,const ImageLoader&,EggRandom,int difficulty,
        std::shared_ptr<ComboAnnouncements> sidebarActor={},
        HighScoreTable scores=HighScoreTable::defaults(HighScoreMode::Endless));
    // Loaded state retains both RNG streams and its exact Sidebar animation.
    EndlessHost(SDL_Renderer*,Uint32 windowId,const ImageLoader&,EndlessRuntime,
        std::shared_ptr<ComboAnnouncements>,HighScoreTable);
    ~EndlessHost();
    EndlessHost(const EndlessHost&)=delete;
    EndlessHost& operator=(const EndlessHost&)=delete;
    bool handleEvent(const SDL_Event&,bool focused);
    void update();
    void draw(const SidebarPainter& drawSidebar={});
    void suspendInput();
    void setAudio(AudioSink*);
    void setModalPaused(bool);
    bool paused() const;
    EndlessRuntime& game();
    const EndlessRuntime& game() const;
    const EndlessEndScreen* results() const;
    bool resultsBegan() const;
    bool takeResultsRequest();
    void setScores(HighScoreTable);
    static constexpr GameMode gameMode() { return GameMode::Endless; }
    int difficulty() const;
    EggRandom randomState() const;
    bool takeNewGameRequest();
    bool takeExitRequest();
    bool takeOptionsRequest();
    bool takeReplayRequest();
    bool canSave() const;
    bool takeSaveRequest();
    int cursorKind() const;
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
