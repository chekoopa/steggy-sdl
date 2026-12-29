#pragma once
#include <cstdint>
#include <functional>
#include <optional>

// Tutor::Update 0x4408B0 and ButtonDepress 0x43A9E0. Unknown fields retain
// native byte offsets rather than being assigned speculative gameplay roles.
struct TutorialObservations {
    float gridY = 0, gridLastRow = 0;
    int gridBottom = 0;
    bool grid1632 = true, grid2028 = true;
    bool game92Object12Object8 = false;
    unsigned bonusMask = 0;
    int dangerTicks = 0;
    std::uint8_t gameOver305 = 0;
    int gameOverAlpha = 0, game180 = 0, remaining920 = 0;
    int whirleyCount = 0;
    float firstWhirleyY = 0;
    bool museumOpen = false;
};

struct TutorialUpdate {
    std::optional<int> entryRequested;
    std::optional<float> gridY, game616Field28, kroneyDuration;
    bool clearGrid = false, clearGame336 = false;
    unsigned advances = 0;
};

class TutorialFlow {
public:
    struct Entry { bool waitForGame = false; };
    // The callback applies a verified scene entry synchronously, updating the
    // observations if it changes the game. nullopt means unsupported: no body
    // or timer tick is simulated until a backend can actually enter that scene.
    using Enter = std::function<std::optional<Entry>(int, TutorialObservations&)>;
    explicit TutorialFlow(int state = 0);
    int state() const { return state_; }
    int enteredState() const { return entered_; }
    int entryDelay() const { return delay_; }
    int countdown() const { return countdown_; }
    bool waitForGame() const { return waitForGame_; }
    bool button(int id); // Native callback: 0/100 Continue; 1000..1003 links.
    bool takeClearGame336() { const bool result = clearGame336_; clearGame336_ = false; return result; }
    // An alternative to the synchronous callback. A previous update that
    // returned entryRequested did not consume the unsupported simulation tick.
    bool commitEntry(int state, Entry entry);
    TutorialUpdate update(TutorialObservations& observations, const Enter& enter = {});
private:
    int state_, entered_ = -1, delay_ = 0, countdown_ = 0;
    bool waitForGame_ = false, clearGame336_ = false;
};
