#include "fossil_fragment.h"
#include "egg_resolution.h"
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
void expect(bool value, const char* message) { if (!value) { throw std::runtime_error(message); } }
template<class F> void rejected(const F& call)
{
    bool caught=false; try { call(); } catch (const std::invalid_argument&) { caught=true; }
    expect(caught,"Malformed fossil fragment image/anchor was accepted");
}
void channels()
{
    const Image color{3,1,{0x00112233,0x80123456,0xffabcdef}};
    const Image mask{3,1,{0x00010204,0xff102040,0x00ff0000}};
    const auto original=color.pixels, originalMask=mask.pixels;
    for (unsigned bits=0; bits<=7; ++bits) {
        const auto fragment=makeFossilFragmentImages(color,mask,bits,104,112);
        for (std::size_t i=0; i<color.pixels.size(); ++i) {
            unsigned expected=0;
            if (bits&1) { expected|=(mask.pixels[i]>>16)&255; }
            if (bits&2) { expected|=(mask.pixels[i]>>8)&255; }
            if (bits&4) { expected|=mask.pixels[i]&255; }
            expect(fragment.footprint.alpha[i]==expected && fragment.selected.pixels[i]==((color.pixels[i]&0xffffffu)|(expected<<24)),
                "Selected fossil alpha did not preserve RGB and OR the native channel flags");
            const auto all=((mask.pixels[i]>>16)|(mask.pixels[i]>>8)|mask.pixels[i])&255;
            expect(fragment.allParts.pixels[i]==((color.pixels[i]&0xffffffu)|(all<<24)),"All-parts fossil copy did not use independent mask7");
        }
        expect(fragment.topLeft(221,132)==std::pair<int,int>{117,20},"Fossil image anchor offset changed");
    }
    expect(color.pixels==original && mask.pixels==originalMask,"Fossil image conversion modified user-supplied pixels");
    expect(makeFossilFragmentImages(color,mask,1,0,0).footprint.alpha[0]==1 &&
        makeFossilFragmentImages(color,mask,2,0,0).footprint.alpha[0]==2 &&
        makeFossilFragmentImages(color,mask,4,0,0).footprint.alpha[0]==4,"Native red/green/blue flag order was swapped");
    rejected([&] { makeFossilFragmentImages(color,mask,8,0,0); });
    rejected([&] { makeFossilFragmentImages(color,Image{2,1,{0,0}},1,0,0); });
    rejected([&] { makeFossilFragmentImages(Image{3,1,{0}},mask,1,0,0); });
    rejected([&] { makeFossilFragmentImages(Image{},Image{},1,0,0); });
    auto overflow=makeFossilFragmentImages(color,mask,1,-1,0);
    rejected([&] { overflow.topLeft(std::numeric_limits<int>::max(),0); });
}
void coordinatesAndSharedFall()
{
    StompedGrid grid; grid.originY=-11.75f; grid.lastRow=5;
    expect(fossilFragmentGridAnchor(grid,{3,4},288)==std::pair<int,int>{221,121},"Static fossil anchor changed native originY truncation or field translation");
    expect(fossilFragmentGridAnchor(grid,{3,5},288)==std::pair<int,int>{237,154},"Odd-row fossil anchor lost its 16-pixel stagger");
    rejected([&] { fossilFragmentGridAnchor(grid,{-1,4},288); });
    rejected([&] { fossilFragmentGridAnchor(grid,{3,4},56); });
    // The existing common match/detach model accepts the reserved footprint:
    // it does not match type50/51 as ordinary colored eggs.
    grid.originY=0; grid.lastRow=2;
    grid.cells[3*100]=1; grid.cells[3*100+1]=1; grid.cells[3*100+2]=50; grid.cells[4*100+2]=51;
    const auto detached=resolveEggMatch(grid,{3,1},1);
    expect(detached.matched.empty() && grid.cell(3,2)==50,"Fossil anchor became a colored-egg match");
    grid.cells[3*100]=0; grid.cells[3*100+1]=0;
    const auto pieces=detachUnanchoredEggs(grid);
    expect(pieces.size()==2 && (pieces[0].cell&255)==50 && (pieces[1].cell&255)==51,"Shared detachment did not preserve anchor and invisible footprint types");
    FallingEgg anchor(pieces[0],grid,288); unsigned ticks=0;
    const float startY=anchor.y();
    while (anchor.update() && ++ticks<1000) {}
    expect(ticks<1000 && anchor.y()>650 && anchor.y()>startY && anchor.type()==50,"Fossil anchor did not follow existing native FallingEgg motion to its collection boundary");
}
void realAssets(const char* directory)
{
    const ImageLoader resources(std::filesystem::u8path(directory));
    const auto config=initialFossilRound(FossilMode::Strategic);
    const auto fragment=loadFossilFragmentImages(resources,config);
    const auto raw=resources.load(std::string(config.fragmentResource)+"_",false);
    expect(fragment.selected.width==188 && fragment.selected.height==152 && fragment.allParts.width==188 && fragment.footprint.alpha.size()==188*152,
        "Original Trilobyte fossil image dimensions changed");
    unsigned selected=0, all=0, distinct=0;
    for (std::size_t i=0; i<raw.pixels.size(); ++i) {
        expect(fragment.footprint.alpha[i]==((raw.pixels[i]>>16)&255),"Real part1 alpha did not come from the raw suffix GIF red channel");
        selected+=fragment.footprint.alpha[i]>10; all+=(fragment.allParts.pixels[i]>>24)>10;
        distinct+=(fragment.selected.pixels[i]>>24)!=(fragment.allParts.pixels[i]>>24);
    }
    expect(selected>0 && all>selected && distinct>0,"Original three-channel fossil mask lost its separate fragments");
}
}
int main(int argc, char** argv)
{
    try {
        expect(argc==1 || argc==2,"Expected optional original data directory"); channels(); coordinatesAndSharedFall();
        if (argc==2) { realAssets(argv[1]); }
        std::cout << "Fossil fragment native channel masks, independent image copies, draw anchors and shared fall passed\n"; return 0;
    } catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
