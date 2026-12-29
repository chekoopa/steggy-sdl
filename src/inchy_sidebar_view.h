#pragma once
#include "ui_bridge.h"
#include "inchy_announcer_state.h"
#include <stdexcept>

class InchySidebarView {
public:
    InchySidebarView(SDL_Renderer* renderer, const ImageLoader& resources)
        : body_(renderer,resources.load("images/inchysmallsheet")),
          mouth_(renderer,resources.load("images/inchysmallmouthsheet")),
          blink_(renderer,resources.load("images/inchysmallblink")),
          captions_(renderer,resources.load("images/combotext")),
          balloons_(renderer,resources.load("images/textballoons"))
    {
        if (body_.bounds().w != 219 || body_.bounds().h != 73 || mouth_.bounds().w != 40 || mouth_.bounds().h != 14 ||
            captions_.bounds().w != 568 || captions_.bounds().h != 24 || balloons_.bounds().w != 360 || balloons_.bounds().h != 71 ||
            blink_.bounds().w != 15 || blink_.bounds().h != 7) { throw std::runtime_error("Unsupported sidebar Inchy atlas"); }
    }
    void draw(Sexy::Graphics& screen, const ComboAnnouncements& actor) const {
        if (const int body = actor.body(); body >= 0) {
            screen.DrawImage(body_.texture(),{body*73,0,73,73},40,313);
            if (const int mouth = actor.mouth(); mouth >= 0) { screen.DrawImage(mouth_.texture(),{mouth*10,0,10,14},74,355); }
            if (actor.blinking()) { blink_.draw(screen,69,342); }
        }
        if (const auto rank = actor.caption()) {
            screen.DrawImage(balloons_.texture(),{240,0,120,71},36,266);
            screen.DrawImage(captions_.texture(),{int(rank-1)*71,0,71,24},62,285);
        }
    }
private:
    UiImage body_, mouth_, blink_, captions_, balloons_;
};
