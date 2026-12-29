#pragma once
#include "endless_runtime.h"
#include "tutorial_flow.h"
#include <optional>

struct TutorialPoint { int x, y; };
struct TutorialStep {
    int state;
    const char* messageKey;
    int x, y, width, height;
    int insetX = 0, insetY = 0;
    std::optional<TutorialPoint> target;
    bool modeLinks = false, waitForGame = false;
};

// First verified section of Tutor: states 0..24 over its actual Endless game.
// Unsupported scene entry is reported and freezes progression; it is never
// replaced with a different mode or an invented teaching outcome.
class TutorialSession {
public:
    explicit TutorialSession(std::uint32_t seed = 12345);
    void update();
    bool button(int id); // Call after finishing the current event batch.
    void setPaused(bool value) { runtime_.setPaused(value); }
    bool paused() const { return runtime_.paused(); }
    EndlessRuntime& runtime() { return runtime_; }
    const EndlessRuntime& runtime() const { return runtime_; }
    const TutorialFlow& flow() const { return flow_; }
    const std::optional<TutorialStep>& step() const { return step_; }
    std::optional<int> unsupportedEntry() const { return unsupported_; }
private:
    TutorialObservations observe() const;
    std::optional<TutorialFlow::Entry> enter(int state, TutorialObservations& observations);
    EndlessRuntime runtime_;
    TutorialFlow flow_;
    std::optional<TutorialStep> step_;
    std::optional<int> unsupported_;
};
