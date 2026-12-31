#pragma once
#include "endless_runtime.h"
#include "common_field_view.h"
#include "inchy_intro_view.h"

// Endless-specific state adapter for the shared native field renderer.
class EndlessView {
public:
    EndlessView(SDL_Renderer*,const ImageLoader&);
    void update(bool lightbulb) { common_.update(lightbulb); }
    void reset() { common_.reset(); }
    void draw(EndlessRuntime&,int pointerX,int pointerY,const std::function<void(SDL_Point)>& drawResults={});
    // Bind before Update; the borrowed view must outlive the configured runtime.
    void configureScore(EndlessRuntime&);
    std::optional<EggCellPosition> aimHint(const EndlessRuntime&,int pointerY) const;
private:
    CommonFieldView common_;
    InchyIntroView inchy_;
    UiImage gameOver_,bolt_;
};
