#include "fossil_field_view.h"
#include <cmath>
#include <optional>
#include <stdexcept>
#include <string>

FossilFieldView::FossilFieldView(SDL_Renderer* renderer, const ImageLoader& resources, const FossilRoundConfig& config)
    : renderer_(renderer), config_(config), fragment_(loadFossilFragmentImages(resources,config)),
      background_(renderer,resources.load("images/jungleback")), eggs_(renderer,resources.load("images/eggsheet")),
      dynamites_(renderer,resources.load("images/dynamitesheet")), sparks_(renderer,resources.load("images/sparksheet")),
      bonuses_(renderer,resources.load("images/bonus(egg)sheet")), selected_(renderer,fragment_.selected)
{
    if (background_.bounds().w != 490 || background_.bounds().h != 480 ||
        eggs_.bounds().w != 700 || eggs_.bounds().h != 39 || dynamites_.bounds().w != 144 || dynamites_.bounds().h != 48 ||
        sparks_.bounds().w != 33 || sparks_.bounds().h != 11 || bonuses_.bounds().w != 260 || bonuses_.bounds().h != 29) {
        throw std::invalid_argument("Unsupported fossil field atlas geometry");
    }
}
void FossilFieldView::draw(const FossilField& field, int translationX, int translationY) const
{
    if (field.config.width != config_.width || field.config.fragmentMask != config_.fragmentMask ||
        !field.config.fragmentResource || std::string(field.config.fragmentResource) != config_.fragmentResource ||
        field.config.fragmentImageX != config_.fragmentImageX || field.config.fragmentImageY != config_.fragmentImageY ||
        field.config.width < 57 || field.config.width > 490 || !std::isfinite(field.grid.originY) ||
        std::abs(field.grid.originY) > 10000 || !std::isfinite(field.grid.lastRow) ||
        field.grid.lastRow < -1 || field.grid.lastRow >= StompedGrid::rows ||
        translationX < -10000 || translationX > 10000 || translationY < -10000 || translationY > 10000) {
        throw std::invalid_argument("Unsupported fossil field presentation");
    }
    SdlUiGraphics graphics(renderer_,translationX,translationY);
    graphics.ClipRect(0,0,490,480);
    background_.draw(graphics,0,0);
    std::optional<std::pair<int,int>> fragmentAnchor;
    const auto& grid=field.grid;
    for (int row=0; row<=int(grid.lastRow); ++row) {
        for (int column=0; column<field.config.width/33+1; ++column) {
            const EggCellPosition cell{column,row};
            const auto word=grid.cell(column,row), type=word&255;
            if (type==50) { fragmentAnchor=fossilFragmentGridAnchor(grid,cell,field.config.width); }
            if (type<1 || type>19) { continue; } // Includes the invisible type51 footprint.
            // This first-field layer has no hatch animation model. Its native
            // initial rounds contain no bit8 shake flags; do not draw random
            // offsets or silently advance a separate draw RNG here.
            if (word&0x100) { throw std::invalid_argument("Fossil hatch jitter requires a prepared presentation pose"); }
            if (const auto* d=field.dynamites.at(cell)) {
                const auto xy=GridDynamites::world(*d,grid,field.config.width);
                graphics.DrawImage(dynamites_.texture(),{int(d->frame)*48,0,48,48},xy.first-24,xy.second-24);
                graphics.DrawImage(sparks_.texture(),{int(d->spark)*11,0,11,11},
                    int(double(xy.first)+double(d->vx)*29.0)-5,int(double(xy.second)+double(d->vy)*29.0)-5);
            }
            const auto xy=fossilFragmentGridAnchor(grid,cell,field.config.width);
            graphics.DrawImage(eggs_.texture(),{int(type-1)*35,0,35,39},xy.first-17,xy.second-19);
            const auto bonus=(word>>9)&15;
            if (bonus>=1 && bonus<=10) { graphics.DrawImage(bonuses_.texture(),{int(bonus-1)*26,0,26,29},xy.first-13,xy.second-14); }
        }
    }
    if (fragmentAnchor) {
        const auto xy=fragment_.topLeft(fragmentAnchor->first,fragmentAnchor->second);
        selected_.draw(graphics,xy.first,xy.second);
    }
}
