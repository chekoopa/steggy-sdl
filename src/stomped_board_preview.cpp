#include "stomped_board_preview.h"

#include <cmath>
#include <utility>
#include <stdexcept>

StompedBoardPreview::StompedBoardPreview(SDL_Renderer* renderer, Uint32 windowId,
    const ImageLoader& resources, StompedLevels levels, int difficulty)
    : renderer_(renderer), levels_(std::move(levels)), roundIndex_(levels_.startingRound(difficulty)),
      sidebar_(renderer, resources.load("images/sidebar")), background_(renderer, resources.load("images/jungleback")),
      eggs_(renderer, resources.load("images/eggsheet")), buttons_(renderer, resources.load("images/sidebarbuttons")),
      score_(renderer, resources.load("images/scorefont")), leftWall_(renderer, resources.load("images/leftwall")),
      rightWall_(renderer, resources.load("images/rightwall")), overlap_(renderer, resources.load("images/menuoverlap")),
      newGame_(0, *this, buttons_, {0,0,102,52}, {103,0,102,52}),
      host_(windowId)
{
    if (eggs_.bounds().w != 700 || eggs_.bounds().h != 39 || background_.bounds().w != 490 ||
        background_.bounds().h != 480 || round().targetWidth <= 0 || round().targetWidth > 490 ||
        std::abs(round().grid.originY) > 10000) {
        throw std::runtime_error("Unsupported Stomped snapshot geometry or egg atlas");
    }
    newGame_.Resize(24, 148, 104, 54);
    host_.add(newGame_);
}

void StompedBoardPreview::handleEvent(const SDL_Event& event, bool focused)
{
    host_.setFocused(focused);
    if (!returnRequested_) { host_.handleEvent(event); }
}

std::size_t StompedBoardPreview::visibleEggs() const
{
    std::size_t count = 0;
    for (const auto cell : round().grid.cells) {
        const auto type = cell & 255;
        if (type >= 1 && type <= 19) { ++count; }
    }
    return count;
}

void StompedBoardPreview::draw()
{
    SdlUiGraphics screen(renderer_);
    sidebar_.draw(screen, 0, 0);
    screen.DrawImage(score_.texture(), {0,0,17,39}, 109, 62);
    screen.DrawImage(buttons_.texture(), {207,0,89,32}, 31, 243);
    screen.DrawImage(buttons_.texture(), {0,53,97,29}, 26, 414);
    {
        SdlUiGraphics field(renderer_, 150, 0);
        field.ClipRect(0, 0, 490, 480);
        background_.draw(field, 0, 0);
        const auto& grid = round().grid;
        const int centerX = 250 - round().targetWidth / 2 + 16;
        const int y = int(grid.originY);
        // Grid Draw 0x417760, image index type-1 at app +5056+4*type.
        for (int row = 0; row <= int(grid.lastRow); ++row) {
            for (int column = 0; column < StompedGrid::columns; ++column) {
                const auto type = grid.cell(column, row) & 255;
                if (type >= 1 && type <= 19) {
                    field.DrawImage(eggs_.texture(), {int(type - 1) * 35,0,35,39},
                        centerX + column * 33 + (row % 2 ? 16 : 0) - 17, y + row * 33 - 19);
                }
            }
        }
        // Stomped Draw 0x40FFC0, after the base grid drawing.
        leftWall_.draw(field, 250 - round().targetWidth / 2 - 56, 0);
        rightWall_.draw(field, 250 + round().targetWidth / 2 - 30, 0);
        overlap_.draw(field, 0, 0);
    }
    host_.draw(renderer_);
}
