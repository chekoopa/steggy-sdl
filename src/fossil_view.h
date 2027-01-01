#pragma once
#include "common_field_view.h"
#include "fossil_fragment.h"
#include "fossil_runtime.h"
#include "properties.h"

Image makeFossilFragmentOutline(const Image& selected,SDL_Color color,unsigned radius=8);

class FossilView {
public:
    FossilView(SDL_Renderer*,const ImageLoader&,const FossilRoundConfig& = initialFossilRound(FossilMode::Strategic));
    void update(bool lightbulb) { common_.update(lightbulb); }
    void reset() { common_.reset(); }
    void configureScore(FossilRuntime&);
    void draw(FossilRuntime&,int pointerX,int pointerY,
        const std::function<void(SdlUiGraphics&,SDL_Point)>& afterCommon = {});
    void setMuseumButtonPose(bool hover,bool pressed) { museumHover_=hover; museumPressed_=pressed; }
    std::optional<EggCellPosition> aimHint(const FossilRuntime&,int pointerY) const;
private:
    void syncRound(const FossilRoundConfig&);
    void fragment(SdlUiGraphics&,const FossilRuntime&);
    void captions(SdlUiGraphics&,const FossilRuntime&);
    SDL_Renderer* renderer_;
    const ImageLoader& resources_;
    CommonFieldView common_;
    FossilRoundConfig config_;
    FossilFragmentImages images_;
    UiImage selected_,outline_,cleared_,buttons_,bolt_;
    SdlUiFont font_;
    Properties properties_;
    bool museumHover_=false,museumPressed_=false;
};
