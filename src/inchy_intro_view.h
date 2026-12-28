#pragma once
#include "ui_bridge.h"
#include "inchy_intro_state.h"
#include <stdexcept>

class InchyIntroView {
public:
    InchyIntroView(SDL_Renderer* renderer, const ImageLoader& resources)
        : body_(renderer,resources.load("images/inchy-large")),
          mouth_(renderer,resources.load("images/inchy-large-mouth",false))
    {
        if (body_.bounds().w != 324 || body_.bounds().h != 158 || mouth_.bounds().w != 92 || mouth_.bounds().h != 22) {
            throw std::runtime_error("Unsupported Inchy intro atlas");
        }
    }
    void draw(Sexy::Graphics& graphics, int x, int y, InchyIntroKind kind, unsigned ticks) const {
        const auto pose = inchyIntroPose(kind,ticks);
        graphics.DrawImage(body_.texture(),{int(pose.body)*162,0,162,158},x,y);
        if (pose.mouth >= 0) { graphics.DrawImage(mouth_.texture(),{pose.mouth*23,0,23,22},x+72,y+88); }
    }
private:
    UiImage body_, mouth_;
};
