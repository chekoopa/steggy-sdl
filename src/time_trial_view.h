#pragma once
#include "common_field_view.h"
#include "inchy_intro_view.h"
#include "time_trial_runtime.h"
#include "properties.h"

std::string timeTrialTimerText(std::int64_t elapsedTicks);
std::string timeTrialRowsText(float lastRow,bool won);

class TimeTrialView {
public:
    TimeTrialView(SDL_Renderer*,const ImageLoader&);
    void update(bool lightbulb) { common_.update(lightbulb); }
    void reset() { common_.reset(); }
    // Common Draw paints the results before the persistent Inchy controller;
    // Time Trial's outer Cleared overlay is disabled once results exist.
    void draw(TimeTrialRuntime&,int pointerX,int pointerY,const std::function<void()>& drawResults={});
    std::optional<EggCellPosition> aimHint(const TimeTrialRuntime&,int pointerY) const;
private:
    void timer(SdlUiGraphics&,std::int64_t);
    void rowCounter(SdlUiGraphics&,const TimeTrialRuntime&);
    void prompt(SdlUiGraphics&,const TimeTrialRuntime&);
    CommonFieldView common_;
    InchyIntroView inchy_;
    UiImage rows_,cleared_,score_;
    SdlUiFont font_,promptFont_;
    Properties properties_;
};
