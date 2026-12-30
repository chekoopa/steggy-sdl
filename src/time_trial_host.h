#pragma once
#include "time_trial_runtime.h"
#include "high_scores.h"
#include "intro_menu_state.h"
#include <SDL.h>
#include <functional>
#include <memory>

class ComboAnnouncements;
class SdlUiGraphics;
class TimeTrialEndScreen;
struct AudioSink;

// App-owned ordinary Time Trial. The owner handles menu/dialogs, fresh replay,
// score-name entry and persistence. Call update after the SDL event batch.
class TimeTrialHost {
public:
    using SidebarPainter=std::function<void(SdlUiGraphics&)>;
    TimeTrialHost(SDL_Renderer*,Uint32 windowId,const ImageLoader&,EggRandom,int difficulty,
        std::shared_ptr<ComboAnnouncements> sidebarActor={},
        HighScoreTable scores=HighScoreTable::defaults(HighScoreMode::TimeTrial));
    // Loaded state already owns its continued RNG and Sidebar animation.
    TimeTrialHost(SDL_Renderer*,Uint32 windowId,const ImageLoader&,TimeTrialRuntime,
        std::shared_ptr<ComboAnnouncements>,HighScoreTable);
    ~TimeTrialHost();
    TimeTrialHost(const TimeTrialHost&)=delete;
    TimeTrialHost& operator=(const TimeTrialHost&)=delete;
    bool handleEvent(const SDL_Event&,bool focused);
    void update();
    void draw(const SidebarPainter& drawSidebar={});
    void suspendInput();
    void setAudio(AudioSink*);
    void setModalPaused(bool);
    bool paused() const;
    TimeTrialRuntime& game();
    const TimeTrialRuntime& game() const;
    const TimeTrialEndScreen* results() const;
    bool resultsBegan() const;
    bool takeResultsRequest();
    void setScores(HighScoreTable);
    static constexpr GameMode gameMode() { return GameMode::TimeTrial; }
    int difficulty() const;
    EggRandom randomState() const;
    bool takeNewGameRequest();
    bool takeExitRequest();
    bool takeOptionsRequest();
    bool takeReplayRequest();
    // The owner handles the common slot dialog with the Time Trial codec.
    bool takeSaveRequest();
    int cursorKind() const;
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
