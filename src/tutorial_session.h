#pragma once
#include "endless_runtime.h"
#include "tutorial_flow.h"
#include <optional>
#include <memory>

class StompedBoardPreview;
class FossilSession;
class TimeTrialRuntime;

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
// Time Trial completes 99..110; 111 emits completed() for owner menu teardown.
// Unsupported scene entry is reported and freezes progression; it is never
// replaced with a different mode or an invented teaching outcome.
class TutorialSession {
public:
    using StompedFactory = std::function<std::unique_ptr<StompedBoardPreview>(EggRandom)>;
    using FossilFactory = std::function<std::unique_ptr<FossilSession>(EggRandom)>;
    using TimeTrialFactory = std::function<std::unique_ptr<TimeTrialRuntime>(EggRandom)>;
    explicit TutorialSession(std::uint32_t seed = 12345, StompedFactory stompedFactory = {}, FossilFactory fossilFactory = {}, TimeTrialFactory timeTrialFactory = {});
    TutorialSession(EggRandom random, StompedFactory stompedFactory = {}, FossilFactory fossilFactory = {}, TimeTrialFactory timeTrialFactory = {});
    ~TutorialSession();
    void update();
    bool button(int id); // Call after finishing the current event batch.
    void setPaused(bool value);
    bool paused() const;
    void aim(int pointerX, int pointerY);
    bool click(); // True when a projectile was launched by the active game.
    std::uint64_t activeTicks() const;
    std::uint64_t gameGeneration() const { return runtime_.sectionResetCount()+(stomped_ ? 1u : 0u)+(fossil_ ? 1u : 0u)+(timeTrial_ ? 1u : 0u); }
    bool supportsStomped() const { return bool(stompedFactory_); }
    bool supportsFossil() const { return bool(fossilFactory_); }
    bool supportsTimeTrial() const { return bool(timeTrialFactory_); }
    bool completed() const { return completed_; } // 111 requests owner return to the main menu.
    EggRandom randomState() const;
    std::shared_ptr<Sexy::LegacyMTRand> activeVisualRandom() const;
    TimeTrialRuntime* timeTrial() { return timeTrial_.get(); }
    const TimeTrialRuntime* timeTrial() const { return timeTrial_.get(); }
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
    TimeTrialFactory timeTrialFactory_;
    std::unique_ptr<TimeTrialRuntime> timeTrial_;
    EndlessShotGates stompedGates_;
    TutorialFlow flow_;
    std::optional<TutorialStep> step_;
    std::optional<int> unsupported_;
    bool completed_ = false;
};
