#pragma once
#include "endless_runtime.h"
#include "aim_guide.h"
#include "ui_bridge.h"
#include <map>

// Diagnostic presentation of the verified common field, bonus and particle
// drawing. Simulation and activation remain owned by EndlessRuntime.
class EndlessView {
public:
    EndlessView(SDL_Renderer* renderer, const ImageLoader& resources);
    void update(bool lightbulb) { aim_.update(lightbulb); }
    void reset() { aim_ = AimGuide{}; } // A new game's sling starts with its short red guide.
    void draw(EndlessRuntime& runtime, int pointerX, int pointerY);
    std::optional<EggCellPosition> aimHint(const EndlessRuntime& runtime, int pointerY) const;
private:
    void drawSceneEffects(const EndlessRuntime& runtime, SdlUiGraphics& field);
    UiImage& image(const char* name) { return images_.at(name); }
    SDL_Renderer* renderer_;
    std::map<std::string,UiImage> images_;
    std::vector<UiImage> shellAtlases_;
    AimGuide aim_;
    EggShake shake_{12345};
    BitmapFont font_;
    TextRenderer text_;
};
