#pragma once
#include "ui_bridge.h"
#include <array>
#include <memory>
#include <optional>
#include <cstdint>

// App fossil images are one-based; index0 is unused. Masks use the original
// cumulative channel flags (1 red, 2 green, 4 blue), not a fragment counter.
struct FossilMuseumCollection {
    int firstFossil = 1, currentFossil = 1, currentPart = 1;
    std::array<unsigned,16> collectedMasks{};
    int page = 0; // Native game+788 / Museum+12: horizontal pixel offset.
};

// Explicit controller state; textures, widgets and captured input stay local.
struct FossilMuseumState {
    enum class Label { Close, NextFragment, NextFossil, Beware, EndGame };
    struct Rex {
        int delay=100,crackTicks=0,pieces=4;
        float frame=0;
        bool complete=false;
    };
    int scroll=0,y=0,alpha=0,glowAlpha=0,wait=0;
    bool reveal=false,closeDisabled=false,closeRequest=false;
    bool rexStartRequest=false,completionBonusRequest=false;
    Label label=Label::Close;
    std::optional<Rex> rex;
    std::uint64_t clock=0;
};

// Museum 0x42CAE0 / 0x42E300 / 0x42E460. The owner holds the actual object
// while open and handles its close request after dispatching the event batch.
// It does not initialize or advance the next Fossil round.
class FossilMuseum {
public:
    FossilMuseum(SDL_Renderer* renderer, Uint32 windowId, const ImageLoader& resources, FossilMuseumCollection collection);
    ~FossilMuseum();
    FossilMuseum(const FossilMuseum&) = delete;
    FossilMuseum& operator=(const FossilMuseum&) = delete;
    bool handleEvent(const SDL_Event& event, bool focused);
    void update(bool freeze336 = false);
    void draw();
    bool takeCloseRequest();
    // Native terminal BEWARE creates a Rex controller; only END_GAME closes.
    bool takeRexStartRequest();
    bool takeCompletionBonusRequest();
    void setAudio(AudioSink* audio); // Transient; attaching never replays events.
    bool closeEnabled() const;
    const std::string& closeLabel() const;
    bool hasRex() const; // Remains true after the ending animation completes.
    bool rexActive() const;
    bool rexComplete() const;
    int rexDelay() const;
    int rexPiecesRemaining() const;
    int rexCrackTicks() const;
    float rexFrame() const;
    int page() const;
    void setPage(int value); // 0x42C050: clamp negative offsets to zero.
    void revealCollectedFragment(); // Automatic collection entry 0x42D000.
    bool revealing() const;
    int entranceY() const;
    int revealAlpha() const;
    int outlineAlpha() const;
    int revealWait() const;
    std::uint64_t ticks() const;
    bool capturing() const;
    FossilMuseumState state() const;
    void restoreState(const FossilMuseumState&);
    int cursorKind() const;
    SDL_Rect closeBounds() const;
    SDL_Rect leftBounds() const;
    SDL_Rect rightBounds() const;
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
