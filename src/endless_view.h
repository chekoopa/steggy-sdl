#pragma once
#include "endless_runtime.h"
#include "aim_guide.h"
#include "ui_bridge.h"
#include <map>

// Diagnostic presentation of the verified common field drawing. It supplies
// no fabricated score, bonus effects or Whirley simulation.
class EndlessView {
public:
    EndlessView(SDL_Renderer* renderer, const ImageLoader& resources);
    void update(bool lightbulb) { aim_.update(lightbulb); }
    void draw(EndlessRuntime& runtime, int pointerX, int pointerY);
private:
    UiImage& image(const char* name) { return images_.at(name); }
    SDL_Renderer* renderer_;
    std::map<std::string,UiImage> images_;
    AimGuide aim_;
    EggShake shake_{12345};
    BitmapFont font_;
    TextRenderer text_;
};
