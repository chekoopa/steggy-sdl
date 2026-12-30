#include "fossil_fragment.h"
#include <cmath>
#include <limits>
#include <stdexcept>

namespace {
int coordinate(std::int64_t value)
{
    if (value < std::numeric_limits<int>::min() || value > std::numeric_limits<int>::max()) {
        throw std::invalid_argument("Fossil fragment coordinate outside supported integer range");
    }
    return int(value);
}
unsigned alpha(std::uint32_t pixel, unsigned channels)
{
    unsigned result=0;
    if (channels&1) { result|=(pixel>>16)&255; }
    if (channels&2) { result|=(pixel>>8)&255; }
    if (channels&4) { result|=pixel&255; }
    return result;
}
}
std::pair<int,int> FossilFragmentImages::topLeft(int anchorX, int anchorY) const
{
    return {coordinate(std::int64_t(anchorX)-offsetX),coordinate(std::int64_t(anchorY)-offsetY)};
}
FossilFragmentImages makeFossilFragmentImages(const Image& color, const Image& channelMask,
    unsigned channelBits, int offsetX, int offsetY)
{
    if (color.width <= 0 || color.height <= 0 || channelMask.width != color.width || channelMask.height != color.height || channelBits > 7) {
        throw std::invalid_argument("Unsupported fossil fragment image geometry or channel selection");
    }
    const auto count=std::uint64_t(color.width)*unsigned(color.height);
    if (count != color.pixels.size() || count != channelMask.pixels.size()) {
        throw std::invalid_argument("Fossil fragment pixels do not match image geometry");
    }
    FossilFragmentImages result{color,color,{color.width,color.height,{}},offsetX,offsetY};
    result.footprint.alpha.resize(color.pixels.size());
    for (std::size_t i=0; i<color.pixels.size(); ++i) {
        const auto selected=alpha(channelMask.pixels[i],channelBits);
        result.selected.pixels[i]=(color.pixels[i]&0x00ffffffu)|(selected<<24);
        result.allParts.pixels[i]=(color.pixels[i]&0x00ffffffu)|(alpha(channelMask.pixels[i],7)<<24);
        result.footprint.alpha[i]=std::uint8_t(selected);
    }
    return result;
}
FossilFragmentImages loadFossilFragmentImages(const ImageLoader& resources, const FossilRoundConfig& config)
{
    if (!config.fragmentResource || !*config.fragmentResource) { throw std::invalid_argument("Missing fossil fragment resource"); }
    const std::string name=config.fragmentResource;
    const auto color=resources.load(name,false);
    const auto channels=resources.load(name+"_",false);
    return makeFossilFragmentImages(color,channels,config.fragmentMask,config.fragmentImageX,config.fragmentImageY);
}
std::pair<int,int> fossilFragmentGridAnchor(const StompedGrid& grid, EggCellPosition cell, int width, int center)
{
    if (cell.column < 0 || cell.column >= StompedGrid::columns || cell.row < 0 || cell.row >= StompedGrid::rows ||
        width < 57 || width > 490 || !std::isfinite(grid.originY) || std::abs(double(grid.originY)) > 10000) {
        throw std::invalid_argument("Unsupported fossil fragment grid anchor");
    }
    return {coordinate(std::int64_t(center)-width/2+16+cell.column*33+(cell.row%2 ? 16 : 0)),int(grid.originY)+cell.row*33};
}
