#include "stomped_board_preview.h"

#include <cmath>
#include <utility>
#include <stdexcept>
#include <iostream>
#include <algorithm>

StompedBoardPreview::StompedBoardPreview(SDL_Renderer* renderer, Uint32 windowId,
    const ImageLoader& resources, StompedLevels levels, int difficulty, std::uint32_t randomSeed)
    : renderer_(renderer), windowId_(windowId), levels_(std::move(levels)),
      roundIndex_(levels_.startingRound(difficulty)), grid_(round().grid),
      queue_(round()), random_(randomSeed >> 1,randomSeed),
      sidebar_(renderer, resources.load("images/sidebar")), background_(renderer, resources.load("images/jungleback")),
      eggs_(renderer, resources.load("images/eggsheet")), buttons_(renderer, resources.load("images/sidebarbuttons")),
      score_(renderer, resources.load("images/scorefont")), leftWall_(renderer, resources.load("images/leftwall")),
      rightWall_(renderer, resources.load("images/rightwall")), overlap_(renderer, resources.load("images/menuoverlap")),
      sling_(renderer, resources.load("images/slingshot")),
      newGame_(0, *this, buttons_, {0,0,102,52}, {103,0,102,52}),
      host_(windowId)
{
    if (eggs_.bounds().w != 700 || eggs_.bounds().h != 39 || background_.bounds().w != 490 ||
        background_.bounds().h != 480 || round().targetWidth < 57 || round().targetWidth > 490 ||
        round().horizontalOffset < -490 || round().horizontalOffset > 490 ||
        std::abs(round().grid.originY) > 10000) {
        throw std::runtime_error("Unsupported Stomped snapshot geometry or egg atlas");
    }
    newGame_.Resize(24, 148, 104, 54);
    host_.add(newGame_);
    loadNextEgg();
}

void StompedBoardPreview::handleEvent(const SDL_Event& event, bool focused)
{
    host_.setFocused(focused);
    if (!returnRequested_) { host_.handleEvent(event); }
    if (!focused || returnRequested_) { return; }
    if (event.type == SDL_MOUSEMOTION && event.motion.windowID == windowId_ &&
        event.motion.x >= 150 && event.motion.x < 640 && event.motion.y >= 0 && event.motion.y < 480) {
        angle_ = EggFlight::aimAngle(250 + round().horizontalOffset,event.motion.x-150,event.motion.y);
        if (loaded_) { loaded_ = EggFlight::launch(250 + round().horizontalOffset,angle_,loaded_->type()); }
    }
    if (event.type == SDL_MOUSEBUTTONDOWN && event.button.windowID == windowId_ &&
        event.button.button == SDL_BUTTON_LEFT && event.button.x >= 150 && event.button.x < 640 &&
        event.button.y >= 0 && event.button.y < 480 && loaded_ && !flight_) {
        flight_ = loaded_;
        queue_.fired(loaded_->type());
        loaded_.reset();
    }
}

void StompedBoardPreview::loadNextEgg()
{
    const auto egg = queue_.next(grid_,random_);
    if (egg.type < 1 || egg.type > 19 || egg.bonus != 0) {
        std::cerr << "Stomped shot preview stopped at queue position " << queue_.position()
            << ": unsupported egg type " << egg.type << " or bonus " << egg.bonus << '\n';
        return;
    }
    loaded_ = EggFlight::launch(250 + round().horizontalOffset,angle_,egg.type);
}

void StompedBoardPreview::update()
{
    host_.update();
    if (returnRequested_) { return; }
    falling_.erase(std::remove_if(falling_.begin(),falling_.end(),
        [](FallingEgg& egg) { return !egg.update(); }),falling_.end());
    if (!flight_) { return; }
    flight_->update(grid_,round().targetWidth);
    if (flight_->state() != EggFlight::State::Flying) {
        if (flight_->state() == EggFlight::State::Stopped) {
            std::cerr << "Stomped shot stopped outside supported flight geometry\n";
            flight_.reset();
            return;
        }
        resolution_ = resolveEggMatch(grid_,flight_->landing(),flight_->type());
        for (const auto& egg : resolution_.detached) { falling_.emplace_back(egg,grid_,round().targetWidth); }
        flight_.reset();
        // Diagnostic re-arm; original character/refill animation is still pending.
        loadNextEgg();
    }
}

std::size_t StompedBoardPreview::visibleEggs() const
{
    std::size_t count = 0;
    for (const auto cell : grid_.cells) {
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
        const auto& grid = grid_;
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
        const auto drawEgg = [&](const EggFlight& egg) {
            field.DrawImage(eggs_.texture(), {int(egg.type()-1)*35,0,35,39},int(egg.x())-17,int(egg.y())-19);
        };
        if (flight_) { drawEgg(*flight_); }
        for (const auto& egg : falling_) {
            if (egg.type() >= 1 && egg.type() <= 19) {
                field.DrawImage(eggs_.texture(), {int(egg.type()-1)*35,0,35,39},int(egg.x())-17,int(egg.y())-19);
            }
        }
        sling_.draw(field,250 + round().horizontalOffset - sling_.bounds().w/2,432-sling_.bounds().h/2);
        if (loaded_) { drawEgg(*loaded_); }
        // Stomped Draw 0x40FFC0, after the base grid drawing.
        leftWall_.draw(field, 250 - round().targetWidth / 2 - 56, 0);
        rightWall_.draw(field, 250 + round().targetWidth / 2 - 30, 0);
        overlap_.draw(field, 0, 0);
    }
    host_.draw(renderer_);
}
