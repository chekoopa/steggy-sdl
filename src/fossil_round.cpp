#include "fossil_round.h"
#include <algorithm>
#include <stdexcept>

namespace {
void validate(const FossilRoundConfig& c)
{
    const bool strategic = c.mode == FossilMode::Strategic;
    if ((!strategic && c.mode != FossilMode::Panic) || c.fossil != 1 || c.part != 1 ||
        c.width != 288 || c.colors != (strategic ? 4u : 3u) || c.eggWidth != 4 || c.rows != 5 ||
        c.fragmentCell.column != 3 || c.fragmentCell.row != 4 || c.fragmentImageX != 104 ||
        c.fragmentImageY != 112 || c.fragmentMask != 1) {
        throw std::invalid_argument("Unsupported Fossil round; only the first Strategic/Panic PIPE is verified");
    }
}
EggCellPosition tile(int x, int y)
{
    const int row = (y+16)/33;
    return {(x-(row%2 ? 16 : 0))/33,row};
}
void validateMask(const FossilFragmentMask& mask)
{
    // Port input bounds, separate from the native fixed-resource traversal.
    if (mask.width < 1 || mask.width > 1024 || mask.height < 1 || mask.height > 1024 ||
        mask.alpha.size() != std::size_t(mask.width)*std::size_t(mask.height)) {
        throw std::invalid_argument("Invalid Fossil fragment alpha mask");
    }
}
}

FossilRoundConfig initialFossilRound(FossilMode mode)
{
    FossilRoundConfig c; c.mode = mode;
    if (mode == FossilMode::Panic) { c.colors = 3; c.kroneySeconds = 20; c.fallSpeedUp = 0.04f; }
    validate(c);
    return c;
}
FossilField generateFossilPipe(const FossilRoundConfig& config, const GridDynamites::NextRandom& next)
{
    validate(config);
    if (!next) { throw std::invalid_argument("Missing Fossil shared random source"); }
    FossilField field; field.config = config;
    field.grid.setEggTypeLimit(config.colors);
    field.grid.serializedTail[23] = 1; // 0x415770: enable temporary baby marks.
    field.grid.serializedTail[28] = 0; // 0x40B310: disable ceiling placement.
    field.hatchPeriodTicks = 200u*std::max(1u,8u-config.colors); // 0x40B328..0x40B347.
    // 0x4086F0 maps (game.center+16,100) through WorldToLocal/PixelToCell.
    // originY is zero here, and row3's stagger cancels the extra 16 pixels.
    const int centerColumn = (config.width/2)/33;
    for (int row = 0; row < config.rows; ++row) {
        for (int col = centerColumn-config.eggWidth/2; col < centerColumn-config.eggWidth/2+config.eggWidth; ++col) {
            if (col < 0 || col >= config.width/33) { continue; }
            const unsigned color = next()%config.colors+1;
            placeGeneratedEgg(field.grid,field.dynamites,{col,row},color,0,next);
        }
    }
    // 0x4159F0 positions the existing lastRow; no second lastRow scan occurs.
    field.grid.originY = float(-((double(field.grid.lastRow)+1.0)*33.0+16.0));
    return field;
}
void placeFossilFragment(FossilField& field, const FossilFragmentMask& mask)
{
    validate(field.config); validateMask(mask);
    const auto anchor = field.config.fragmentCell;
    int startImageX = field.config.fragmentImageX;
    int startGridX = anchor.column*33+(anchor.row%2 ? 16 : 0);
    while (startImageX >= 33) { startImageX -= 33; startGridX -= 33; }
    std::vector<EggCellPosition> footprint;
    const auto opaque = [&](int x, int y) { return mask.alpha[std::size_t(y*mask.width+x)] > 10; };
    for (int outerX = startImageX, baseX = startGridX; outerX < mask.width*2; outerX += 33, baseX += 33) {
        for (int y = field.config.fragmentImageY, x = outerX, gx = baseX, gy = anchor.row*33;
            y > 15; y -= 33, x -= 16, gx -= 16, gy -= 33) {
            if (y >= mask.height-15 || x <= 10 || x >= mask.width-10) { continue; }
            const int hits = opaque(x,y)+opaque(x+10,y)+opaque(x-10,y)+opaque(x,y+15)+opaque(x,y-15);
            if (hits <= 3) { continue; }
            const auto cell = tile(gx,gy);
            if (cell.column < 0 || cell.column >= StompedGrid::columns || cell.row < 0 || cell.row >= StompedGrid::rows) {
                throw std::invalid_argument("Fossil footprint exceeds the supported grid");
            }
            footprint.push_back(cell);
        }
    }
    for (const auto cell : footprint) {
        field.dynamites.take(cell); // 0x413BB2..0x413BFD removes the attachment without effects or RNG.
        auto& word = field.grid.cells[std::size_t(cell.column*StompedGrid::rows+cell.row)];
        word = (word&~255u)|51u; // Native byte write preserves baby, bonus and higher bits.
        auto& attachments = field.grid.attachments;
        attachments.erase(std::remove_if(attachments.begin(),attachments.end(),[&](EggCellPosition p) {
            return p.column == cell.column && p.row == cell.row;
        }),attachments.end());
    }
    auto& word = field.grid.cells[std::size_t(anchor.column*StompedGrid::rows+anchor.row)];
    word = (word&~255u)|50u; // 0x413C6F: anchor write alone does not remove its attachment.
}
FossilField makeFossilRound(const FossilRoundConfig& config, const FossilFragmentMask& mask,
    const GridDynamites::NextRandom& next)
{
    validateMask(mask);
    auto field = generateFossilPipe(config,next);
    placeFossilFragment(field,mask);
    return field;
}
