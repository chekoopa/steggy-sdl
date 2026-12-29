#pragma once
#include "stomped_levels.h"
#include <optional>

// Literal setup commands recovered from Tutor::EnterState (0x43B2C0).
// These are recipes for the shared field runtime, not Stomped rounds: replacing
// cells also requires clearing live grid effects and rebuilding native links.
struct TutorialCell { EggCellPosition position; unsigned type; };
struct TutorialHatch { EggCellPosition position; int lifetime; };
struct TutorialStaticScene {
    std::vector<TutorialCell> cells;
    std::optional<unsigned> loadedType; // Change only type; retain the charge's bonus.
    std::optional<TutorialHatch> hatch;
    // All recipes clear cells and call 0x4159F0 after placement. That function
    // uses the runtime's existing lastRow; it does not recompute it from cells.
};

// Only fixed-cell scenes are represented here. Generated rows, engine changes,
// per-frame logic and scene presentation are separate parts of the tutorial.
std::optional<TutorialStaticScene> tutorialStaticScene(unsigned state);
