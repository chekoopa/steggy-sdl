#include "tutorial_overlay.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

TutorialOverlay::TutorialOverlay(SDL_Renderer* renderer, Uint32 windowId, const ImageLoader& resources)
    : renderer_(renderer), properties_(Properties::parse(resources.readText("properties/default.xml"))),
      font_(BitmapFont::load(resources,"data/whitefontsmall.txt")), text_(renderer,font_), linkFont_(renderer,font_),
      inchy_(renderer,resources.load("images/TutorInchy")), button_(renderer,resources.load("images/continuebuttonsheet")),
      continue_(100,*this,button_,{0,0,77,17},{77,0,77,17}), host_(windowId)
{
    if (inchy_.bounds().w != 88 || inchy_.bounds().h != 90 || button_.bounds().w != 154 || button_.bounds().h != 17) {
        throw std::runtime_error("Unsupported Tutorial image layout");
    }
    host_.add(continue_); continue_.mVisible = false;
    int id = 1000;
    for (const auto* key : {"ENDLESS_PUZZLE","STOMPED_PUZZLE","FOSSIL_CHALLENGE","TIME_TRIAL"}) {
        const int buttonId = id++;
        auto link = std::make_unique<Sexy::HyperlinkWidget>(buttonId,static_cast<Sexy::ButtonListener&>(*this));
        link->mFont = &linkFont_; link->mLabel = properties_.string(key);
        const bool available = buttonId == 1000; // Backends are enabled during sync.
        link->mColor = available ? SDL_Color{0,255,0,255} : SDL_Color{100,128,100,255};
        link->mOverColor = link->mColor;
        link->mDisabled = !available; link->mVisible = false;
        host_.add(*link); links_.push_back(std::move(link));
    }
}
TextLayout TutorialOverlay::wrap(const std::string& value, int width) const
{
    // 0x47B250: ASCII CharWidthKern scanning, last-space wrap, 15-pixel
    // baseline spacing. Tutorial strings contain no inline color escapes.
    TextLayout result;
    std::size_t start = 0, index = 0, space = std::string::npos;
    int advance = 0; unsigned char previous = 0;
    const auto append = [&](std::size_t end) {
        auto line = font_.layout(std::string_view(value).substr(start,end-start));
        for (auto glyph : line.glyphs) { glyph.destination.y += result.lines*15; glyph.line = std::size_t(result.lines); result.glyphs.push_back(glyph); }
        result.lineWidths.push_back(line.width); result.width = std::max(result.width,line.width); ++result.lines;
    };
    while (index < value.size()) {
        const auto c = static_cast<unsigned char>(value[index]);
        if (c == ' ') { space = index; }
        if (c == '\n') { space = index; advance = width+1; }
        advance += font_.charAdvance(c,previous); previous = c;
        if (advance > width) {
            if (space == std::string::npos) { if (index == start) { ++index; } append(index); }
            else { append(space); index = space+1; }
            start = index; advance = 0; previous = 0; space = std::string::npos;
        } else { ++index; }
    }
    if (start < value.size()) { append(value.size()); }
    result.height = result.lines ? font_.height()+(result.lines-1)*15 : 0;
    return result;
}
void TutorialOverlay::sync(const TutorialSession& session)
{
    const bool showing = session.step().has_value() && session.flow().state() == session.flow().enteredState();
    const int nextState = showing ? session.step()->state : -1;
    if (nextState == state_ && showing == visible_ && !session.unsupportedEntry()) { return; }
    host_.setFocused(false); capturing_ = false; state_ = nextState; visible_ = showing; step_ = session.step();
    continue_.mVisible = false; for (auto& link : links_) { link->mVisible = false; }
    if (!visible_ || !step_) { return; }
    const auto& s = *step_;
    layout_ = wrap(properties_.string(s.messageKey),s.width-200);
    continue_.Resize(s.x+s.width+s.insetX-200,s.y+s.insetY-layout_.height/2+layout_.height+53,77,17);
    continue_.mVisible = !s.waitForGame && !session.unsupportedEntry();
    for (unsigned i = 0; i < links_.size(); ++i) {
        const bool available = i == 0 || (i == 1 && session.supportsStomped()) || (i == 2 && session.supportsFossil()) ||
            (i == 3 && session.supportsTimeTrial());
        links_[i]->mDisabled = !available;
        links_[i]->mColor = available ? SDL_Color{0,255,0,255} : SDL_Color{100,128,100,255};
        links_[i]->mOverColor = links_[i]->mColor;
        links_[i]->mVisible = s.modeLinks;
        links_[i]->Resize(s.x+10,s.y+120+19*int(i),140,18);
    }
}
bool TutorialOverlay::handleEvent(const SDL_Event& event, bool focused)
{
    host_.setFocused(focused);
    if (!focused) { capturing_ = false; return false; }
    if (!visible_ || pending_ >= 0) { return pending_ >= 0; }
    bool hit = false;
    if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) {
        hit = continue_.mVisible && continue_.Contains(event.button.x,event.button.y);
        for (const auto& link : links_) { hit = hit || (link->mVisible && !link->mDisabled && link->Contains(event.button.x,event.button.y)); }
        capturing_ = hit;
    }
    const bool held = capturing_;
    host_.handleEvent(event);
    if (event.type == SDL_MOUSEBUTTONUP) { capturing_ = false; }
    return hit || held;
}
void TutorialOverlay::arrow(SdlUiGraphics& graphics, const TutorialStep& s)
{
    if (!s.target) { return; }
    const double dx = double(s.x+s.insetX+50-s.target->x), dy = double(s.y+s.insetY+50-s.target->y);
    int angle;
    if (dy == 0) { angle = dx > 0 ? 90 : 270; }
    else {
        const double a = std::abs(std::atan2(dx/dy,1.0)/double(3.1415925f)*180.0);
        angle = dx >= 0 && dy < 0 ? int(a) : dx < 0 && dy < 0 ? int(360.0-a) : dx >= 0 && dy > 0 ? int(180.0-a) : int(a+180.0);
    }
    const double radians = double(3.1415925f)*angle/180.0;
    const double sx = float(std::sin(radians)), sy = float(-std::cos(radians));
    const SDL_Point from{s.insetX+50,s.insetY+50}, tip{int(double(from.x)-sx*75.0),int(double(from.y)-sy*75.0)};
    const double x = from.x-tip.x, y = from.y-tip.y, length = std::sqrt(x*x+y*y);
    if (length == 0) { return; }
    const double ux = x/length, uy = y/length, bx = tip.x+ux*25, by = tip.y+uy*25;
    std::vector<SDL_Point> polygon{tip,{int(bx+uy*20),int(by-ux*20)},{int(bx+uy*15),int(by-ux*15)},
        {int(from.x+uy*15),int(from.y-ux*15)},{int(from.x-uy*15),int(from.y+ux*15)},
        {int(bx-uy*15),int(by+ux*15)},{int(bx-uy*20),int(by+ux*20)}};
    auto shadow = polygon; for (auto& p : shadow) { p.x += 5; p.y += 5; }
    graphics.fillPolygon(shadow,{0,0,0,200}); graphics.fillPolygon(polygon,{255,0,0,255});
}
void TutorialOverlay::draw()
{
    if (!visible_ || !step_) { return; }
    const auto& s = *step_; SdlUiGraphics graphics(renderer_,s.x,s.y);
    const int textY = s.insetY-layout_.height/2+50;
    graphics.SetColor({0,0,0,255}); graphics.FillRect(s.insetX,textY-5,s.width-100,layout_.height+10);
    if (s.modeLinks) { graphics.FillRect(5,115,150,95); }
    arrow(graphics,s); inchy_.draw(graphics,s.insetX+6,s.insetY+5);
    text_.draw(layout_,s.x+s.insetX+102,s.y+textY+2,{0,0,0,255});
    text_.draw(layout_,s.x+s.insetX+100,s.y+textY,{255,255,255,255});
    host_.draw(renderer_);
}
