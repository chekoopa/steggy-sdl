#pragma once
#include "high_scores.h"
#include "properties.h"
#include "ui_bridge.h"

struct TimeTrialEndStats {
    std::int64_t elapsedTicks = 0;
    std::uint64_t broken = 0, dropped = 0;
    unsigned maxRows = 0;
    int difficulty = 2;
    static std::size_t rank(std::int32_t negativeTicks);
    std::int32_t score() const;
    std::string timeText() const;
};

class TimeTrialEndScreen : private Sexy::ButtonListener {
public:
    void setAudio(AudioSink* audio) { host_.setAudio(audio); }
    TimeTrialEndScreen(SDL_Renderer* renderer, Uint32 windowId, const ImageLoader& resources,
        const Properties& properties, TimeTrialEndStats stats, HighScoreTable scores, int initialOffset = -480);
    void handleEvent(const SDL_Event& event, bool focused);
    void update();
    void draw(SDL_Point recoil = {});
    void drawPanel(SDL_Point recoil = {});
    void drawReplay();
    void suspendInput() { host_.setFocused(false); }
    bool takeReplayRequest() { const bool result = replay_; replay_ = false; return result; }
    int offset() const { return offset_; }
    SDL_Rect replayBounds() const { return {button_.mX,button_.mY,button_.mWidth,button_.mHeight}; }
    const TimeTrialEndStats& stats() const { return stats_; }
    void setScores(HighScoreTable scores);
    int cursorKind() const { return host_.cursorKind(); }
private:
    class ReplayButton : public Sexy::ButtonWidget {
    public:
        ReplayButton(Sexy::ButtonListener& listener, const UiImage& image, const SdlUiFont& font, std::string label);
        void Draw(Sexy::Graphics* graphics) override;
    private:
        const UiImage& image_;
        const SdlUiFont& font_;
    };
    void ButtonDepress(int) override { replay_ = true; }
    void layout();
    SDL_Renderer* renderer_;
    const Properties& properties_;
    TimeTrialEndStats stats_;
    HighScoreTable scores_;
    UiImage background_, buttonImage_;
    SdlUiFont large_, small_;
    ReplayButton button_;
    WidgetHost host_;
    int offset_ = -480;
    bool replay_ = false;
};
