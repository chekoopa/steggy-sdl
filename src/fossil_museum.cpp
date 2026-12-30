#include "fossil_museum.h"
#include "fossil_fragment.h"
#include "properties.h"
#include <algorithm>
#include <limits>
#include <stdexcept>

namespace {
// 0x52B320, index0 unused. X is the gallery coordinate, not a page number.
constexpr SDL_Point positions[]={{1,0},{70,40},{220,186},{457,40},{703,19},{1012,92},{1299,56},{1610,21},
    {1852,36},{2222,18},{2670,16},{3050,20},{3447,21},{3915,21},{4345,19},{4833,19}};
constexpr const char* fossils[]={"","trilobyte","brachiopod","ammonite","crinoid","coelacanth","dimetrodon",
    "plateosaurus","archaeopteryx","parasaurolophus","brontosaurus","ankylosaurus","pteranodon","stegosaurus","triceratops","tyrannosaurus"};
SDL_Rect bounds(const Sexy::Widget& w) { return {w.mX,w.mY,w.mWidth,w.mHeight}; }
Image outline(const Image& selected, int fossil)
{
    // 0x436260 called by 0x413C80: a colored alpha border, then eight
    // four-neighbour dilations. Preserve strict <25 and >25 thresholds.
    Image out{selected.width,selected.height,std::vector<std::uint32_t>(selected.pixels.size())};
    const unsigned color=fossil==1 ? 0xffc0c0u : fossil==3 ? 0xc0ffc0u : fossil==4 ? 0xffc0ffu : 0xc0c0ffu;
    const auto near=[&](const Image& image,int x,int y) {
        return (x+1<image.width && (image.pixels[std::size_t(y*image.width+x+1)]>>24)>25) ||
            (x>0 && (image.pixels[std::size_t(y*image.width+x-1)]>>24)>25) ||
            (y>0 && (image.pixels[std::size_t((y-1)*image.width+x)]>>24)>25) ||
            (y+1<image.height && (image.pixels[std::size_t((y+1)*image.width+x)]>>24)>25);
    };
    for (int x=0;x<selected.width;++x) { for(int y=0;y<selected.height;++y) {
        const auto i=std::size_t(y*selected.width+x);
        if ((selected.pixels[i]>>24)<25 && near(selected,x,y)) { out.pixels[i]=0xff000000u|color; }
    } }
    int alpha=255;
    for(int pass=0;pass<8;++pass) {
        alpha-=255/8; const auto old=out;
        for(int x=0;x<out.width;++x) { for(int y=0;y<out.height;++y) {
            const auto i=std::size_t(y*out.width+x);
            if ((old.pixels[i]>>24)<25 && near(old,x,y)) { out.pixels[i]=(unsigned(alpha)<<24)|color; }
        } }
    }
    return out;
}
}
struct FossilMuseum::Impl : Sexy::ButtonListener {
    SDL_Renderer* renderer;
    FossilMuseumCollection collection;
    Properties properties;
    SdlUiFont font, heading;
    UiImage buttonImage, arrows, trim;
    DialogButton close;
    AtlasButton left, right;
    WidgetHost host;
    struct Specimen {
        int width,height;
        UiImage all, collected;
        Specimen(SDL_Renderer* r,const FossilFragmentImages& images)
            : width(images.selected.width),height(images.selected.height),all(r,images.allParts),collected(r,images.selected) {}
    };
    std::vector<std::unique_ptr<Specimen>> specimens;
    std::unique_ptr<UiImage> selected, glow;
    int scroll=0, y=0, alpha=0, glowAlpha=0, wait=0;
    bool reveal=false, request=false, capture=false;
    std::uint64_t clock=0;
    Impl(SDL_Renderer* r,Uint32 window,const ImageLoader& resources,FossilMuseumCollection c)
        : renderer(r),collection(c),properties(Properties::parse(resources.readText("properties/default.xml"))),
          font(r,BitmapFont::load(resources,"data/whitefont.txt")), heading(r,BitmapFont::load(resources,"data/WhiteFont2.txt")),
          buttonImage(r,resources.load("images/largedbutton",false)), arrows(r,resources.load("images/scrollbuttons")),
          trim(r,resources.load("images/minidialog",false)),
          close(1,*this,buttonImage,font,properties.string("CLOSE_MUSEUM")),
          left(2,*this,arrows,{0,0,49,49},{0,0,49,49}), right(2,*this,arrows,{49,0,49,49},{49,0,49,49}),host(window)
    {
        if(c.firstFossil<1 || c.currentFossil<c.firstFossil || c.currentFossil>15 || c.currentPart<1 || c.currentPart>3 ||
            std::any_of(c.collectedMasks.begin(),c.collectedMasks.end(),[](unsigned mask) { return mask>7; }) ||
            properties.stringArray("gFossilRoundNames").size()<16 || properties.stringArray("gFossilNames").size()<16 ||
            buttonImage.bounds().w!=382 || buttonImage.bounds().h!=65 || arrows.bounds().w!=98 || arrows.bounds().h!=49 ||
            trim.bounds().w!=30 || trim.bounds().h!=30) { throw std::invalid_argument("Unsupported native Museum collection or assets"); }
        close.Resize(209,410,382,65); left.Resize(160,417,49,49); right.Resize(591,417,49,49);
        host.add(close);host.add(left);host.add(right);
        scroll=std::max(0,c.page);
        specimens.resize(16);
        for(int id=1;id<=15;++id) {
            const std::string name=std::string("images/fossils/")+fossils[id];
            const auto color=resources.load(name,false), mask=resources.load(name+"_",false);
            const auto images=makeFossilFragmentImages(color,mask,c.collectedMasks[std::size_t(id)],0,0);
            specimens[std::size_t(id)]=std::make_unique<Specimen>(r,images);
            if(id==c.currentFossil) {
                const auto part=makeFossilFragmentImages(color,mask,1u<<(c.currentPart-1),0,0);
                selected=std::make_unique<UiImage>(r,part.selected);
                glow=std::make_unique<UiImage>(r,outline(part.selected,id));
            }
        }
    }
    void ButtonDepress(int id) override { if(id==1) { request=true; } }
    void draw()
    {
        SdlUiGraphics field(renderer,150,0); field.ClipRect(0,0,490,480);
        float red=90,green=66,blue=49;
        for(int line=0;line<475;line+=5) {
            field.SetColor({Uint8(red),Uint8(green),Uint8(blue),255}); field.FillRect(0,y+line+10,490,5);
            red=float(double(red)*double(0.99f)); green=float(double(green)*double(0.99f)); blue=float(double(blue)*double(0.99f));
        }
        for(int x=0;x<490;x+=10) {
            field.DrawImage(trim.texture(),{10,0,10,10},x,y); field.DrawImage(trim.texture(),{10,0,10,10},x,y+6);
            field.DrawImage(trim.texture(),{10,20,10,10},x,y+470); field.DrawImage(trim.texture(),{10,20,10,10},x,y+464);
        }
        for(int id=1;id<=15;++id) {
            const auto& specimen=*specimens[std::size_t(id)];
            const auto wideX=std::int64_t(positions[id].x)-scroll;
            if(wideX+specimen.width<0 || wideX>490) { continue; }
            const int x=int(wideX), top=positions[id].y+y+20;
            const bool inRange=id>=collection.firstFossil && id<=collection.currentFossil;
            if(id>=collection.currentFossil || id<collection.firstFossil) {
                specimen.all.drawRegion(field,specimen.all.bounds(),x,top,{0,0,0,255});
                if(reveal && id==collection.currentFossil) { selected->drawRegion(field,selected->bounds(),x,top,{255,255,255,Uint8(alpha)}); }
            }
            if(inRange) { specimen.collected.draw(field,x,top); }
            const auto& title=properties.stringArray("gFossilRoundNames")[std::size_t(id)];
            const int titleX=x+specimen.width/2-heading.StringWidth(title)/2+2;
            field.SetFont(&heading); field.SetColor({0,0,0,255}); field.DrawString(title,titleX,top+2);
            field.SetColor({225,225,255,255}); field.DrawString(title,titleX,top+2);
            if((id>=collection.firstFossil && id<collection.currentFossil) ||
                (reveal && id==collection.currentFossil && collection.currentPart==3 && alpha>=252)) {
                const auto& name=properties.stringArray("gFossilNames")[std::size_t(id)];
                const int nameX=x+specimen.width/2-font.StringWidth(name)/2;
                const int baseline=std::min(400,font.GetAscent()+top+specimen.height-3);
                field.SetFont(&font);field.SetColor({0,0,0,255});field.DrawString(name,nameX+2,baseline+2);
                field.SetColor({255,255,255,255});field.DrawString(name,nameX,baseline);
            }
            if(reveal && id==collection.currentFossil) { glow->drawRegion(field,glow->bounds(),x,top,{255,255,255,Uint8(glowAlpha)}); }
        }
        host.draw(renderer);
    }
};
FossilMuseum::FossilMuseum(SDL_Renderer* r,Uint32 window,const ImageLoader& resources,FossilMuseumCollection c)
    : impl_(std::make_unique<Impl>(r,window,resources,c)) {}
FossilMuseum::~FossilMuseum()=default;
bool FossilMuseum::handleEvent(const SDL_Event& event,bool focused)
{
    auto& p=*impl_;p.host.setFocused(focused);
    if(!focused) { p.capture=false;return false; }
    if(event.type==SDL_MOUSEBUTTONDOWN && event.button.button==SDL_BUTTON_LEFT) {
        p.capture=(!p.close.mDisabled && p.close.Contains(event.button.x,event.button.y)) ||
            p.left.Contains(event.button.x,event.button.y) || p.right.Contains(event.button.x,event.button.y);
    }
    const bool captured=p.capture;
    p.host.handleEvent(event);
    if(event.type==SDL_MOUSEBUTTONUP) { p.capture=false; }
    return captured;
}
void FossilMuseum::update(bool freeze336)
{
    auto& p=*impl_;++p.clock;
    p.host.update();
    if(!freeze336) {
        p.y=int(double(p.y)*0.9);
        if(p.reveal) {
            if(p.wait>0) { p.glowAlpha=std::min(255,p.glowAlpha+4); }
            else { p.alpha=std::min(255,p.alpha+3);p.glowAlpha=std::max(0,p.glowAlpha-3); }
        }
        if(p.y==0) { p.wait=std::max(0,p.wait-1); }
    }
    // Native 42E460 reads the held capture byte, even when the pointer has
    // moved off the arrow; the arrows remain live during game+336 freeze.
    const std::int64_t value=std::int64_t(p.scroll)+(p.left.mIsDown ? -4 : 0)+(p.right.mIsDown ? 4 : 0);
    p.scroll=int(std::clamp<std::int64_t>(value,0,4924));
}
void FossilMuseum::draw() { impl_->draw(); }
bool FossilMuseum::takeCloseRequest() { const bool value=impl_->request;impl_->request=false;return value; }
int FossilMuseum::page() const { return impl_->scroll; }
void FossilMuseum::setPage(int value) { impl_->scroll=std::max(0,value); }
void FossilMuseum::revealCollectedFragment()
{
    auto& p=*impl_;
    if(p.collection.currentFossil==15 && p.collection.currentPart==3) {
        throw std::invalid_argument("Final Museum Rex/BEWARE animation is not implemented");
    }
    p.scroll=std::max(0,positions[p.collection.currentFossil].x-245+p.specimens[std::size_t(p.collection.currentFossil)]->width/2);
    p.y=480;p.reveal=true;p.alpha=0;p.glowAlpha=0;p.wait=64;
    p.close.mLabel=p.properties.string(p.collection.currentPart<3 ? "CONTINUE_TO_NEXT_FRAGMENT" : "CONTINUE_TO_NEXT_FOSSIL");
}
bool FossilMuseum::revealing() const { return impl_->reveal; }
int FossilMuseum::entranceY() const { return impl_->y; }
int FossilMuseum::revealAlpha() const { return impl_->alpha; }
int FossilMuseum::outlineAlpha() const { return impl_->glowAlpha; }
int FossilMuseum::revealWait() const { return impl_->wait; }
std::uint64_t FossilMuseum::ticks() const { return impl_->clock; }
bool FossilMuseum::capturing() const { return impl_->capture; }
SDL_Rect FossilMuseum::closeBounds() const { return bounds(impl_->close); }
SDL_Rect FossilMuseum::leftBounds() const { return bounds(impl_->left); }
SDL_Rect FossilMuseum::rightBounds() const { return bounds(impl_->right); }
