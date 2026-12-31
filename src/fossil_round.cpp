#include "fossil_round.h"
#include "fossil_round_data.h"
#include <cmath>
#include <algorithm>
#include <stdexcept>

namespace {
void validate(const FossilRoundConfig& c)
{
    if ((c.mode != FossilMode::Strategic && c.mode != FossilMode::Panic) || c.fossil < 1 || c.fossil > fossilCampaignFossils ||
        c.part < 1 || c.part > fossilPartsPerFossil || c.width < 57 || c.width > 490 || c.colors < 1 || c.colors > 20 ||
        c.rows < 1 || c.rows >= StompedGrid::rows || unsigned(c.setup) > unsigned(FossilSetup::InvertedTriangle) ||
        (c.setup != FossilSetup::Fill && (c.eggWidth < 1 || c.eggWidth > 15)) ||
        c.fragmentCell.column < 0 || c.fragmentCell.column >= StompedGrid::columns || c.fragmentCell.row < 0 || c.fragmentCell.row >= StompedGrid::rows ||
        c.fragmentImageX < 0 || c.fragmentImageX > 1024 || c.fragmentImageY < 0 || c.fragmentImageY > 1024 ||
        c.fragmentMask < 1 || c.fragmentMask > 7 || !c.fragmentResource || !*c.fragmentResource || c.pendingBonus > 10 ||
        !std::isfinite(c.kroneySeconds) || c.kroneySeconds <= 0 || !std::isfinite(c.fallSpeed) || c.fallSpeed < 0 ||
        !std::isfinite(c.fallSpeedUp) || c.fallSpeedUp < 0 || c.outlineRgb > 0xffffff) {
        throw std::invalid_argument("Unsupported Fossil round configuration");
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

FossilRoundConfig fossilRound(FossilMode mode, int fossil, int part)
{
    if ((mode != FossilMode::Strategic && mode != FossilMode::Panic) || fossil < 1 || fossil > fossilCampaignFossils ||
        part < 1 || part > fossilPartsPerFossil) { throw std::invalid_argument("Fossil campaign index outside native tables"); }
    const auto index=(fossil-1)*fossilPartsPerFossil+part-1;
    const auto& rule=(mode == FossilMode::Strategic ? fossil_round_data::strategic : fossil_round_data::panic)[index];
    FossilRoundConfig c;c.mode=mode;c.fossil=fossil;c.part=part;c.width=rule.width;c.colors=rule.colors;
    c.eggWidth=rule.eggWidth;c.rows=rule.rows;c.pendingBonus=rule.bonus;c.kroneySeconds=float(rule.kroney);
    c.fragmentCell={rule.x,rule.y};c.fragmentMask=1u<<unsigned(part-1);
    c.fragmentImageX=fossil_round_data::imageOffsets[fossil-1][part-1][0];
    c.fragmentImageY=fossil_round_data::imageOffsets[fossil-1][part-1][1];
    c.fragmentResource=fossil_round_data::resources[fossil-1];c.fallSpeed=rule.speed;c.fallSpeedUp=rule.speedUp;c.setup=rule.setup;
    // 0x4094B0: first, third and fourth fossils have distinct outlines.
    c.outlineRgb=fossil == 1 ? 0xffc0c0u : fossil == 3 ? 0xc0ffc0u : fossil == 4 ? 0xffc0ffu : 0xc0c0ffu;
    validate(c);return c;
}
FossilRoundConfig initialFossilRound(FossilMode mode) { return fossilRound(mode,1,1); }
FossilField generateFossilField(const FossilRoundConfig& config, const GridDynamites::NextRandom& next, float retainedLastRow)
{
    validate(config);
    if (!next) { throw std::invalid_argument("Missing Fossil shared random source"); }
    if (!std::isfinite(retainedLastRow) || retainedLastRow < -1 || retainedLastRow >= StompedGrid::rows) { throw std::invalid_argument("Invalid retained Fossil last row"); }
    FossilField field;field.config=config;field.grid.lastRow=retainedLastRow;field.grid.setEggTypeLimit(config.colors);
    field.grid.serializedTail[23]=1; // 0x415770 temporary baby marks.
    field.grid.serializedTail[28]=0; // 0x40B310 ceiling placement disabled.
    field.hatchPeriodTicks=200u*unsigned(std::max(1,8-int(config.colors)));
    const int columns=config.width/33;
    const auto placeRow=[&](int row,int first,int count) {
        for(int column=first;column<first+count;++column) {
            if(column<0 || column>=columns) { continue; }
            const unsigned color=next()%config.colors+1;
            placeGeneratedEgg(field.grid,field.dynamites,{column,row},color,0,next);
        }
    };
    switch(config.setup) {
    case FossilSetup::Pipe: {
        // 0x4086D0 maps (center+16,100); row3 stagger cancels +16.
        const int first=(config.width/2)/33-config.eggWidth/2;
        for(int row=0;row<config.rows;++row) { placeRow(row,first,config.eggWidth); }
        break;
    }
    case FossilSetup::Fill:
        // 0x408680 delegates each row to 0x416B00, with its odd-row margin.
        for(int row=0;row<config.rows;++row) { generateEggRow(field.grid,field.dynamites,row,config.width,next); }
        break;
    case FossilSetup::Triangle: {
        int first=(config.width/2)/33-config.eggWidth/2;
        for(int row=0;row<config.rows;++row) {
            placeRow(row,first,config.eggWidth+row);
            if(row%2 == 0) { --first; }
        }
        break;
    }
    case FossilSetup::InvertedTriangle: {
        int first=(config.width/2-16)/33-config.eggWidth/2;
        for(int row=config.rows-1,count=config.eggWidth;row>=0;--row,++count) {
            placeRow(row,first,count);
            if(row%2 == 0) { --first; }
        }
        break;
    }
    }
    // 0x4159F0 uses lastRow without a second scan, including the final round call.
    field.grid.originY=float(-((double(field.grid.lastRow)+1.0)*33.0+16.0));
    return field;
}
FossilField generateFossilPipe(const FossilRoundConfig& config,const GridDynamites::NextRandom& next)
{
    if(config.setup != FossilSetup::Pipe) { throw std::invalid_argument("Fossil PIPE entry requires PIPE setup"); }
    return generateFossilField(config,next);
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
    const GridDynamites::NextRandom& next, float retainedLastRow)
{
    validateMask(mask);
    auto field = generateFossilField(config,next,retainedLastRow);
    placeFossilFragment(field,mask);
    return field;
}
