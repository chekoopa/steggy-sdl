#pragma once
#include "tutorial_session.h"
#include <SDL.h>
#include <functional>
#include <memory>

class ComboAnnouncements;
class SdlUiGraphics;
struct AudioSink;

// App-owned Tutorial scene. Input callbacks only queue requests; update runs
// after the event batch. The caller owns focus gating, dialogs and menu/title
// replacement. The shared Sidebar actor advances here, before the active game.
class TutorialHost {
public:
    using SidebarPainter = std::function<void(SdlUiGraphics&)>;
    TutorialHost(SDL_Renderer*, Uint32 windowId, const ImageLoader&, EggRandom random,
        std::shared_ptr<ComboAnnouncements> sidebarActor = {});
    ~TutorialHost();
    TutorialHost(const TutorialHost&) = delete;
    TutorialHost& operator=(const TutorialHost&) = delete;
    bool handleEvent(const SDL_Event&, bool focused);
    void update();
    // The owner can paint its Sidebar actor here, above the game but below Tutor.
    void draw(const SidebarPainter& drawSidebar = {});
    void suspendInput();
    void setAudio(AudioSink*);
    void setModalPaused(bool);
    bool modalPaused() const;
    TutorialSession& session();
    const TutorialSession& session() const;
    bool completed() const;
    bool takeNewGameRequest();
    bool takeExitRequest();
    bool takeOptionsRequest();
    int cursorKind() const;
    EggRandom randomState() const;
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
