#pragma once
#include "generated_grid.h"
#include <cstdint>
#include <vector>

enum class FossilMode { Strategic, Panic };
enum class FossilSetup { Pipe, Fill, Triangle, InvertedTriangle };
inline constexpr int fossilCampaignFossils = 15, fossilPartsPerFossil = 3;

// Native 45-entry tables at 0x52B1C0 / 0x52B108; these are mode rules,
// independent of the difficulty argument (0x40C5F0 always uses difficulty 2).
struct FossilRoundConfig {
    FossilMode mode = FossilMode::Strategic;
    int fossil = 1, part = 1, width = 288;
    unsigned colors = 4;
    int eggWidth = 4, rows = 5;
    unsigned pendingBonus = 1;
    float kroneySeconds = 50;
    EggCellPosition fragmentCell{3,4};
    int fragmentImageX = 104, fragmentImageY = 112;
    unsigned fragmentMask = 1;
    const char* fragmentResource = "images/fossils/trilobyte";
    float fallSpeed = 0.02f, fallSpeedUp = 0.01f;
    FossilSetup setup = FossilSetup::Pipe;
    std::uint32_t outlineRgb = 0xffc0c0;
};
struct FossilFragmentMask {
    int width = 0, height = 0;
    std::vector<std::uint8_t> alpha; // Selected channel(s), 0x436800; mask1 is red.
};
struct FossilField {
    FossilRoundConfig config;
    StompedGrid grid;
    GridDynamites dynamites;
    unsigned hatchPeriodTicks = 800;
};

// Native index is 3*fossil+part-4. The final 15/3 ends the campaign.
FossilRoundConfig fossilRound(FossilMode mode, int fossil, int part);
FossilRoundConfig initialFossilRound(FossilMode mode);
// Native SETUP dispatch 0x408680..0x4089D9, preceding fragment stamping.
// Placement and attached dynamite variants consume the same MT callback.
FossilField generateFossilField(const FossilRoundConfig& config, const GridDynamites::NextRandom& next, float retainedLastRow = 0);
// Compatibility entry point restricted to PIPE; use generateFossilField for tables.
FossilField generateFossilPipe(const FossilRoundConfig& config, const GridDynamites::NextRandom& next);
// 0x413A70: alpha-derived type51 footprint and type50 anchor; consumes no RNG.
void placeFossilFragment(FossilField& field, const FossilFragmentMask& mask);
FossilField makeFossilRound(const FossilRoundConfig& config, const FossilFragmentMask& mask,
    const GridDynamites::NextRandom& next, float retainedLastRow = 0);
