#include "high_scores_dialog.h"
#include <algorithm>
#include <iostream>
#include <stdexcept>

HighScoresDialog::HighScoresDialog(SDL_Renderer* renderer, Uint32 windowId, const ImageLoader& resources, const Properties& properties)
    : HighScoresDialog(renderer,windowId,resources,properties,HighScores::load(resources)) {}
HighScoresDialog::HighScoresDialog(SDL_Renderer* renderer, Uint32 windowId, const ImageLoader& resources, const Properties& properties, HighScores scores)
    : renderer_(renderer), windowId_(windowId), properties_(properties), scores_(std::move(scores)),
      background_(renderer,resources.load("images/dialog")), button_(renderer,resources.load("images/dbutton")),
      headerFont_(renderer,BitmapFont::load(resources,"data/whitefont.txt")),
      bodyFont_(renderer,BitmapFont::load(resources,"data/whitefontsmall.txt")),
      done_(2004,*this,button_,bodyFont_,properties.string("HSDLG_DONE")), host_(windowId)
{
    if (background_.bounds().w != 144 || background_.bounds().h != 144 || button_.bounds().w != 96 || button_.bounds().h != 32) {
        throw std::runtime_error("Unsupported High Scores dialog atlas");
    }
    for (const auto& error : scores_.errors) { std::cerr << "Could not load high scores: " << error << '\n'; }
    host_.add(done_); layout();
}
void HighScoresDialog::layout() { done_.Resize(bounds_.x+38,bounds_.y+bounds_.h-38-32,bounds_.w-76,32); }
void HighScoresDialog::ButtonDepress(int id) { if (id == 2004) { close_ = true; } }
void HighScoresDialog::handleEvent(const SDL_Event& event, bool focused)
{
    host_.setFocused(focused);
    if (!focused) { dragging_ = false; return; }
    if (close_) { return; }
    if (event.type == SDL_KEYDOWN && event.key.windowID == windowId_ && !event.key.repeat &&
        (event.key.keysym.sym == SDLK_ESCAPE || event.key.keysym.sym == SDLK_RETURN || event.key.keysym.sym == SDLK_KP_ENTER)) {
        close_ = true; return;
    }
    if (event.type == SDL_MOUSEBUTTONDOWN && event.button.windowID == windowId_ && event.button.button == SDL_BUTTON_LEFT) {
        const int x = event.button.x, y = event.button.y;
        if (!done_.Contains(x,y) &&
            x >= bounds_.x && x < bounds_.x+bounds_.w && y >= bounds_.y && y < bounds_.y+bounds_.h) {
            dragging_ = true; dragX_ = x; dragY_ = y; return;
        }
    }
    if (dragging_ && event.type == SDL_MOUSEMOTION && event.motion.windowID == windowId_) {
        bounds_.x = std::clamp(bounds_.x+event.motion.x-dragX_,-8,640-bounds_.w+8);
        bounds_.y = std::clamp(bounds_.y+event.motion.y-dragY_,-8,480-bounds_.h+8);
        dragX_ = event.motion.x; dragY_ = event.motion.y; layout(); return;
    }
    if (dragging_ && event.type == SDL_MOUSEBUTTONUP && event.button.windowID == windowId_ && event.button.button == SDL_BUTTON_LEFT) {
        dragging_ = false; return;
    }
    host_.handleEvent(event);
}
void HighScoresDialog::drawTable(SdlUiGraphics& g, const HighScoreTable& table, int x, int y)
{
    // HighScoreMgr::Draw 0x422900, fixed 165x90 table and 18-pixel row spacing.
    g.SetColor({0,0,0,100}); g.FillRect(x-2,y-2,169,94);
    for (std::size_t row = 0; row < table.entries.size(); ++row) {
        const auto& name = table.entries[row].name;
        const auto value = table.valueText(row);
        const int right = x+165-bodyFont_.StringWidth(value), baseline = y+12+int(row)*(bodyFont_.height()-2);
        g.SetColor({0,0,0,255}); g.DrawString(name,x+4,baseline+2); g.DrawString(value,right-2,baseline+2);
        g.SetColor({255,255,255,255}); g.DrawString(name,x+2,baseline); g.DrawString(value,right-4,baseline);
    }
}
void HighScoresDialog::draw()
{
    SdlUiGraphics g(renderer_,bounds_.x,bounds_.y);
    g.drawImageBox(background_.texture(),background_.bounds(),{0,0,bounds_.w,bounds_.h});
    g.SetColor({255,255,255,255}); g.SetFont(&headerFont_);
    const auto& title = properties_.string("HSDLG_HIGH_SCORES");
    g.DrawString(title,(bounds_.w-headerFont_.StringWidth(title))/2,38+headerFont_.GetAscent());
    g.SetFont(&bodyFont_);
    const std::array<const char*,4> labels{"STOMPED","ENDLESS","FOSSIL","HSDLG_TIME_TRIAL"};
    for (std::size_t i = 0; i < labels.size(); ++i) {
        const int x = i%2 ? 220 : 45, y = i/2 ? 220 : 100;
        const auto& label = properties_.string(labels[i]);
        g.SetColor({255,255,200,255}); g.DrawString(label,x+82-bodyFont_.StringWidth(label)/2,y-8);
        drawTable(g,scores_.tables[i],x,y);
    }
    host_.draw(renderer_);
}
