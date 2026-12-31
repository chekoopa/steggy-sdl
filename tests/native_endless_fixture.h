#pragma once
#include "native_endless_save.h"
#include "native_save_fixture.h"

// Test-only synthetic wire fixture. Its common object starts from supplied
// Stomped SLOT4, then receives the explicit documented Endless scene below.
// This is NOT a supplied/original Endless SAV and never overwrites an asset.
namespace native_endless_fixture {
inline std::vector<std::uint8_t> encode(const NativeEndlessSave& s)
{
    native_fixture::Writer w;const auto& c=s.common;const auto& g=c.game;
    w.fixed(c.mode);w.fixed(c.description);for(auto pixel:c.thumbnail.pixels) { w.word(pixel); }
    w.word(c.selectionSeed);w.flag(c.globalFlag);
    w.words(g,{576,568,120,124,100,104,108,112,116});w.flags(g,{176,177});
    w.words(g,{260,264,292,296,300});w.flags(g,{304,305,306});w.words(g,{308});w.block(g,312,8);
    w.words(g,{320,332,344,348,352,456,460,464,468});w.text(g.strings.at(476));
    w.flags(g,{364,256});w.words(g,{448});w.flags(g,{452,128});
    w.real(c.grid.originY);for(auto cell:c.grid.cells) { w.word(cell); }w.real(c.grid.lastRow);w.raw(c.grid.serializedTail);
    for(auto cell:c.grid.attachments) { w.word(cell.column);w.word(cell.row); }w.word(0xffffffffu);w.word(0xffffffffu);
    for(const auto& f:c.marks) { w.flag(true);w.block(f,4,8);w.words(f,{12}); }w.flag(false);
    w.words(c.sling,{20,24,28});w.block(c.sling,32,8);w.block(c.sling,40,8);w.block(c.sling,48,8);
    w.block(c.sling,56,80);w.block(c.sling,2636,8);w.block(c.sling,2644,8);w.words(c.sling,{2652,2656,2660,2664,2668,2672});
    w.flags(c.sling,{2724});w.words(c.sling,{2732});w.egg(c.loaded);w.egg(c.replacing);
    w.words(c.feeder,{12,16,20});w.block(c.feeder,24,8);w.flags(c.feeder,{40});w.words(c.feeder,{44});w.flags(c.feeder,{48});
    w.words(c.feeder,{52});w.flags(c.feeder,{56,57,58});w.egg(c.held);w.egg(c.thrown);
    w.words(c.caption,{12,16});w.flags(c.caption,{28});w.words(c.caption,{20,24});
    w.flag(bool(c.flash));if(c.flash) { w.words(*c.flash,{12});w.flags(*c.flash,{16});w.words(*c.flash,{20,24}); }
    for(const auto& f:c.flights) { w.flag(true);w.words(f,{4,8,12});w.block(f,24,8);w.block(f,36,8);w.block(f,48,8);w.flags(f,{32,44}); }w.flag(false);
    for(const auto& f:c.effects) { w.flag(true);w.words(f,{8,12,16,20,24,28});w.flags(f,{32});w.words(f,{36,40}); }w.flag(false);
    for(const auto& o:c.scene) { w.flag(true);w.object(o); }w.flag(false);
    for(const auto& o:c.popups) { w.flag(true);w.object(o); }w.flag(false);
    w.words(g,{620,624,612});w.words(s.kroney,{12,16,20,24,28,32,36});w.flags(s.kroney,{40,41,42,43});
    w.words(s.descent,{12,16,20,24,28,32});
    for(const auto& bird:s.whirleys) { w.flag(true);w.block(bird,16,64); }w.flag(false);
    return std::move(w.bytes);
}
inline void gridWord(StompedGrid& grid,unsigned offset,std::uint32_t value)
{
    for(unsigned i=0;i<4;++i) { grid.serializedTail.at(offset+i)=std::uint8_t(value>>(i*8)); }
}
inline NativeEndlessSave make(const ImageLoader& resources)
{
    NativeEndlessSave result;auto& c=result.common;
    c=NativeStompedSave::parse(resources.readBinary("SLOT4.SAV",32*1024*1024));
    c.mode="Endless Puzzle";c.description="Saved Game";c.globalFlag=true;
    auto& g=c.game;g.words={{576,1234567},{568,1250},{120,2},{124,1},{100,480},{104,306},{108,153},{112,250},{116,352},
        {176,1},{177,1},{260,std::uint32_t(-10)},{264,0},{292,0},{296,45},{300,0},{304,0},{305,0},{306,0},{308,350},
        {312,0},{316,0},{320,0},{332,0},{344,0},{348,0xffffffffu},{352,0xffffffffu},{456,std::uint32_t(-480)},
        {460,12345},{464,3},{468,2},{364,1},{256,1},{448,0},{452,0},{128,0},{624,3},{612,1}};
    g.strings={{476,"ENDLESS PUZZLE HIGH SCORES"}};native_fixture::number(g,620,0);
    c.grid={};c.grid.originY=-10;c.grid.lastRow=5;c.grid.setEggTypeLimit(4);
    for(int row=0;row<=5;++row) { for(int col=0;col<10;++col) { c.grid.cells[std::size_t(col*100+row)]=unsigned(1+(col+row)%4); } }
    gridWord(c.grid,0,139);gridWord(c.grid,4,60);gridWord(c.grid,24,1000);c.grid.serializedTail[23]=1;
    c.grid.attachments.clear();c.marks.clear();c.flights.clear();c.effects.clear();c.scene.clear();c.popups.clear();c.flash.reset();
    c.sling={};for(unsigned p=20;p<=132;p+=4) { c.sling.words[p]=0; }for(unsigned p=2636;p<=2672;p+=4) { c.sling.words[p]=0; }
    c.sling.words[32]=250;c.sling.words[36]=507;c.sling.words[2636]=250;c.sling.words[2640]=40;
    c.sling.words[2644]=250;c.sling.words[2648]=432;c.sling.words[2668]=255;
    c.sling.words[2724]=0;c.sling.words[2732]=0;
    c.loaded=NativeSavedEgg{2,0,0,250,432};c.held=NativeSavedEgg{3,0,0,153,419};c.replacing.reset();c.thrown.reset();
    c.feeder.words={{20,0},{40,1},{44,1000},{48,0},{52,5},{56,0},{57,0},{58,0}};
    native_fixture::number(c.feeder,12,-5);native_fixture::number(c.feeder,16,0);native_fixture::number(c.feeder,24,4);native_fixture::number(c.feeder,28,-8);
    c.caption.words={{12,0},{16,0},{28,0},{20,0},{24,1}};
    c.embedded.clear();c.levels={};c.nextRoundOffset=c.restartOffset=0;
    auto& k=result.kroney;for(const auto p:std::initializer_list<std::pair<unsigned,float>>{{12,2.5f},{16,120},{20,.25f},{24,45},{28,43},{32,60}}) { native_fixture::number(k,p.first,p.second); }
    k.words[36]=0;k.words[40]=0;k.words[41]=0;k.words[42]=1;k.words[43]=0;
    auto& d=result.descent;d.words={{12,210},{16,100},{20,25},{24,100}};native_fixture::number(d,28,.08f);native_fixture::number(d,32,.06f);
    return result;
}
inline NativeSaveFields whirley(unsigned type=5)
{
    NativeSaveFields f;for(unsigned p=16;p<80;p+=4) { f.words[p]=0; }
    for(const auto p:std::initializer_list<std::pair<unsigned,float>>{{16,250},{20,200},{24,1.2f},{28,-1.35f},{32,1.2f},{36,1.35f},{52,3.5f}}) { native_fixture::number(f,p.first,p.second); }
    f.words[40]=1;f.words[44]=type;f.words[48]=1;f.words[56]=8;f.words[60]=217;f.words[64]=226;f.words[68]=261;f.words[72]=270;
    return f;
}
}
