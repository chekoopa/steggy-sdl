#pragma once
#include "endless_runtime.h"
#include "tutorial_flow.h"
#include <optional>
#include <memory>

class StompedBoardPreview;
class FossilSession;

struct TutorialPoint { int x, y; };
struct TutorialStep {
    int state;
    const char* messageKey;
    int x, y, width, height;
    int insetX = 0, insetY = 0;
    std::optional<TutorialPoint> target;
    bool modeLinks = false, waitForGame = false;
};

// Tutor uses its actual game class. A host-supplied Stomped factory extends
// the headless Endless section (0..65) through Stomped (66..78); the optional
// Fossil factory adds the real first-fragment game and Museum lessons (79..98).
// Unsupported scene entry is reported and freezes progression; it is never
// replaced with a different mode or an invented teaching outcome.
class TutorialSession {
public:
    using StompedFactory = std::function<std::unique_ptr<StompedBoardPreview>(EggRandom)>;
    using FossilFactory = std::function<std::unique_ptr<FossilSession>(EggRandom)>;
    explicit TutorialSession(std::uint32_t seed = 12345, StompedFactory stompedFactory = {}, FossilFactory fossilFactory = {});
    ~TutorialSession();
    void update();
    bool button(int id); // Call after finishing the current event batch.
    void setPaused(bool value);
    bool paused() const;
    void aim(int pointerX, int pointerY);
    bool click(); // True when a projectile was launched by the active game.
    std::uint64_t activeTicks() const;
    std::uint64_t gameGeneration() const { return runtime_.sectionResetCount()+(stomped_ ? 1u : 0u)+(fossil_ ? 1u : 0u); }
    bool supportsStomped() const { return bool(stompedFactory_); }
    bool supportsFossil() const { return bool(fossilFactory_); }
    FossilSession* fossil() { return fossil_.get(); }
    const FossilSession* fossil() const { return fossil_.get(); }
    StompedBoardPreview* stomped() { return stomped_.get(); }
    const StompedBoardPreview* stomped() const { return stomped_.get(); }
    const EndlessShotGates& stompedGates() const { return stompedGates_; }
    EndlessRuntime& runtime() { return runtime_; }
    const EndlessRuntime& runtime() const { return runtime_; }
    const TutorialFlow& flow() const { return flow_; }
    const std::optional<TutorialStep>& step() const { return step_; }
    std::optional<int> unsupportedEntry() const { return unsupported_; }
private:
    TutorialObservations observe() const;
    std::optional<TutorialFlow::Entry> enter(int state, TutorialObservations& observations);
    EndlessRuntime runtime_;
    StompedFactory stompedFactory_;
    std::unique_ptr<StompedBoardPreview> stomped_;
    FossilFactory fossilFactory_;
    std::unique_ptr<FossilSession> fossil_;
    EndlessShotGates stompedGates_;
    TutorialFlow flow_;
    std::optional<TutorialStep> step_;
    std::optional<int> unsupported_;
};
