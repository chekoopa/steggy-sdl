#pragma once
#include "fossil_runtime.h"
#include <SDL.h>
#include <functional>
#include <memory>

class FossilMuseum;
struct FossilMuseumCollection;

// Owns the real Museum around the headless first-fragment game. Native
// 0x40B420 updates Museum before deciding whether gameplay can run.
class FossilSession {
public:
    using MuseumFactory = std::function<std::unique_ptr<FossilMuseum>(const FossilMuseumCollection&)>;
    explicit FossilSession(std::unique_ptr<FossilRuntime> game, MuseumFactory museumFactory = {});
    ~FossilSession();
    void update();
    bool handleMuseumEvent(const SDL_Event& event, bool focused);
    bool openMuseum(); // Manual Sidebar action ignores game+580.
    void setPaused(bool value);
    bool paused() const { return game_->paused(); }
    bool supportsMuseum() const { return bool(museumFactory_); }
    FossilRuntime& runtime() { return *game_; }
    const FossilRuntime& runtime() const { return *game_; }
    FossilMuseum* museum() { return museum_.get(); }
    const FossilMuseum* museum() const { return museum_.get(); }
    bool nextFragmentUnsupported() const { return nextFragmentUnsupported_; }
    bool missingMuseumBackend() const { return missingMuseumBackend_; }
    bool museumButtonHovered() const { return museumHover_; }
    bool museumButtonPressed() const { return museumCaptured_ && museumHover_; }
    static constexpr SDL_Rect museumButtonBounds() { return {98,390,25,24}; } // 0x4351ED.
private:
    bool createMuseum(bool automatic);
    void closeMuseum();
    std::unique_ptr<FossilRuntime> game_;
    MuseumFactory museumFactory_;
    std::unique_ptr<FossilMuseum> museum_;
    int savedPage_ = 0;
    bool closePending_ = false, museumCaptured_ = false, museumHover_ = false;
    bool nextFragmentUnsupported_ = false, missingMuseumBackend_ = false;
};
