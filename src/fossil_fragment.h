#pragma once
#include "fossil_round.h"
#include "image_loader.h"
#include <utility>

// 0x413990 / 0x436720 / 0x436800: two independent copies of the fossil JPG,
// with alpha selected from its raw suffix-underscore RGB mask. Numeric pixels
// use Image's ARGB8888 layout: bit1=red, bit2=green, bit4=blue; selected
// channels are ORed, rather than added or multiplied by the original alpha.
struct FossilFragmentImages {
    Image selected, allParts;
    FossilFragmentMask footprint;
    int offsetX = 0, offsetY = 0; // 0x413A50: source-image position of the anchor.
    std::pair<int,int> topLeft(int anchorX, int anchorY) const;
};

FossilFragmentImages makeFossilFragmentImages(const Image& color, const Image& channelMask,
    unsigned channelBits, int offsetX, int offsetY);
// Bypass ImageLoader's ordinary single-channel alpha convention for both
// reads: fossil masks encode three distinct pieces in their RGB channels.
FossilFragmentImages loadFossilFragmentImages(const ImageLoader& resources, const FossilRoundConfig& config);

// 0x417760 -> 0x407FB0 -> 0x409DF0: field-local coordinates, before the host's
// +150 screen translation. Type50 records this anchor; type51 is invisible.
std::pair<int,int> fossilFragmentGridAnchor(const StompedGrid& grid, EggCellPosition cell,
    int width, int center = 250);

// The native fragment image object has no Update clock. Once detached, its
// type50 anchor uses the shared FallingEgg 0x414840 motion and Draw callback.
