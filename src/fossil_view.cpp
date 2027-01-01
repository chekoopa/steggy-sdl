#include "fossil_view.h"
#include <algorithm>
#include <stdexcept>
#include <string>

// 0x436260(selected,color,8), the pulsing outline used by 0x409DF0.
Image makeFossilFragmentOutline(const Image& source,SDL_Color color,unsigned radius)
{
    if (source.width<1 || source.height<1 || source.pixels.size()!=std::size_t(source.width)*unsigned(source.height) ||
        radius<1 || radius>255) { throw std::invalid_argument("Unsupported fossil outline image"); }
    Image result{source.width,source.height,std::vector<std::uint32_t>(source.pixels.size(),0)};
    const auto grow=[&](const Image& previous,unsigned alpha) {
        for (int y=0;y<source.height;++y) { for (int x=0;x<source.width;++x) {
            const auto i=std::size_t(y*source.width+x);
            if ((previous.pixels[i]>>24)>=25) { continue; }
            const auto opaque=[&](int px,int py) {
                return px>=0 && px<source.width && py>=0 && py<source.height &&
                    (previous.pixels[std::size_t(py*source.width+px)]>>24)>25;
            };
            if (opaque(x-1,y)||opaque(x+1,y)||opaque(x,y-1)||opaque(x,y+1)) {
                result.pixels[i]=(alpha<<24)|(unsigned(color.r)<<16)|(unsigned(color.g)<<8)|color.b;
            }
        } }
    };
    grow(source,255);
    unsigned alpha=255;
    for (unsigned pass=0;pass<radius;++pass) {
        alpha-=255/radius;
        const auto previous=result; grow(previous,alpha);
    }
    return result;
}
FossilView::FossilView(SDL_Renderer* renderer,const ImageLoader& resources,const FossilRoundConfig& config)
    : renderer_(renderer),resources_(resources),common_(renderer,resources),config_(config),images_(loadFossilFragmentImages(resources,config)),
      selected_(renderer,images_.selected),outline_(renderer,makeFossilFragmentOutline(images_.selected,
          {Uint8(config.outlineRgb>>16),Uint8(config.outlineRgb>>8),Uint8(config.outlineRgb),255})),
      cleared_(renderer,resources.load("images/cleared")),buttons_(renderer,resources.load("images/pausebuttons",false)),
      bolt_(renderer,resources.load("images/bolt")),
      font_(renderer,BitmapFont::load(resources,"data/AnnounceFont.txt")),
      properties_(Properties::parse(resources.readText("properties/default.xml")))
{
}
void FossilView::syncRound(const FossilRoundConfig& config)
{
    auto images=loadFossilFragmentImages(resources_,config);
    UiImage selected(renderer_,images.selected);
    UiImage outline(renderer_,makeFossilFragmentOutline(images.selected,
        {Uint8(config.outlineRgb>>16),Uint8(config.outlineRgb>>8),Uint8(config.outlineRgb),255}));
    images_=std::move(images);selected_=std::move(selected);outline_=std::move(outline);config_=config;
}
void FossilView::fragment(SdlUiGraphics& graphics,const FossilRuntime& runtime)
{
    const auto anchor=runtime.fragmentDrawAnchor(); if (!anchor) { return; }
    const auto xy=images_.topLeft(anchor->first,anchor->second);
    selected_.draw(graphics,xy.first,xy.second);
    outline_.drawRegion(graphics,outline_.bounds(),xy.first,xy.second,{255,255,255,Uint8(runtime.fragmentPulseAlpha())});
}
void FossilView::captions(SdlUiGraphics& graphics,const FossilRuntime& runtime)
{
    graphics.SetFont(&font_);
    const auto title=[&](const std::string& value,int y,unsigned alpha) {
        const int x=250-font_.StringWidth(value)/2;
        graphics.SetColor({0,0,0,Uint8(alpha)}); graphics.DrawString(value,x+3,y+3+font_.GetAscent());
        graphics.SetColor({255,255,255,Uint8(alpha)}); graphics.DrawString(value,x,y+font_.GetAscent());
    };
    if (runtime.collectionAlpha()) {
        const auto alpha=Uint8(runtime.collectionAlpha());
        const int x=250-cleared_.bounds().w/2,y=175-cleared_.bounds().h/2;
        cleared_.drawRegion(graphics,cleared_.bounds(),x+3,y+3,{0,0,0,alpha});
        cleared_.drawRegion(graphics,cleared_.bounds(),x,y,{255,255,255,alpha});
        if (runtime.collectionTicks()>=50) {
            const char* key=runtime.collectionTicks()>=130 ? "FALLEN_FOSSIL_BONUS" :
                runtime.collectionTicks()>=90 ? "FALLEN_FOSSIL" : "FALLEN";
            const auto& text=properties_.string(key); const int x=250-font_.StringWidth(text)/2+4;
            graphics.SetColor({0,0,0,255}); graphics.DrawString(text,x,219+font_.GetAscent());
            graphics.SetColor({255,255,0,255}); graphics.DrawString(text,x,215+font_.GetAscent());
        }
    }
    if (!runtime.isTutorial() && runtime.titleAlpha()) {
        const auto round=runtime.titleRound();
        title(properties_.stringArray("gFossilRoundNames").at(std::size_t(round.fossil)),110,runtime.titleAlpha());
        title(properties_.string("FRAGMENT_NUM_"+std::to_string(round.part)),135,runtime.titleAlpha());
    }
}
void FossilView::configureScore(FossilRuntime& runtime)
{
    runtime.setScoreMeasure([this](const std::string& text) { return common_.measureScoreText(text); });
}
void FossilView::draw(FossilRuntime& runtime,int pointerX,int pointerY,
    const std::function<void(SdlUiGraphics&,SDL_Point)>& afterCommon)
{
    const auto& config=runtime.field().config;
    if (config.fossil!=config_.fossil || config.part!=config_.part || config.fragmentMask!=config_.fragmentMask ||
        !config.fragmentResource || std::string(config.fragmentResource)!=config_.fragmentResource) {
        syncRound(config);
    }
    auto frame=makeCommonFieldFrame(runtime,config.width,250,runtime.lost(),runtime.gameOverAlpha());
    frame.genericScore=runtime.score();frame.scorePopups=&runtime.scorePopups();
    frame.chargeSwap=runtime.activeChargeSwap();
    frame.whiteBackground=runtime.bombFlash()&&runtime.bombFlash()->bomb();
    frame.beforeMenuOverlap=[&](SdlUiGraphics& g) {
        if(runtime.bombFlash()&&runtime.bombFlash()->visible()) {
            const auto size=bolt_.bounds();bolt_.draw(g,255-size.w/2,350-size.h/2);
        }
    };
    frame.menuOverlapAfterClock=true;
    frame.hideTutorialGameOver=false;
    SDL_Point recoil{};
    frame.drawOffset=[&] { const auto xy=runtime.takeDrawOffset();recoil={xy.first,xy.second};return xy; };
    if(afterCommon) { frame.gameOverAlpha=0;frame.afterCommon=[&](SdlUiGraphics& g) { afterCommon(g,recoil); }; }
    frame.sidebar=[&](SdlUiGraphics& screen) {
        // 0x4351ED: Museum control (98,390,25,24). Its third pair in
        // Pausebuttons is normal/over; 0x437670 shifts the pressed image.
        screen.DrawImage(buttons_.texture(),{museumHover_||museumPressed_ ? 175 : 150,0,25,24},
            98+(museumPressed_?1:0),390+(museumPressed_?1:0));
    };
    frame.beforeWalls=[&](SdlUiGraphics& graphics) { fragment(graphics,runtime); };
    frame.afterClock=[&](SdlUiGraphics& graphics) { captions(graphics,runtime); };
    // SideBar is a separate native root sibling. Only the game field delegates
    // to Museum in 0x408BF0; retain its Sidebar while the host draws Museum.
    if (runtime.museumActive()) { common_.drawSidebar(frame); return; }
    common_.draw(frame,pointerX,pointerY);
}
std::optional<EggCellPosition> FossilView::aimHint(const FossilRuntime& runtime,int pointerY) const
{
    auto frame=makeCommonFieldFrame(const_cast<FossilRuntime&>(runtime),runtime.field().config.width,250,
        runtime.lost(),runtime.gameOverAlpha());
    return common_.aimHint(frame,pointerY);
}
