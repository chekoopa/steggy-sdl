#pragma once
#include "native_stomped_save.h"
#include <cstring>

// Test-only encoder for controlled edits of supplied SAVs. No production SAV writer.
namespace native_fixture {
inline void number(NativeSaveFields& fields, unsigned offset, float value) {
    std::uint32_t raw; std::memcpy(&raw,&value,4); fields.words[offset] = raw;
}
struct Writer {
    std::vector<std::uint8_t> bytes;
    void word(std::uint32_t value) { for (unsigned i = 0; i < 4; ++i) { bytes.push_back(std::uint8_t(value>>(i*8))); } }
    void flag(bool value) { bytes.push_back(value); }
    void real(float value) { std::uint32_t raw; std::memcpy(&raw,&value,4); word(raw); }
    void fixed(const std::string& value) { const auto start = bytes.size(); bytes.insert(bytes.end(),value.begin(),value.end()); bytes.resize(start+20,0); }
    void text(const std::string& value) { word(std::uint32_t(value.size()+1)); bytes.insert(bytes.end(),value.begin(),value.end()); bytes.push_back(0); }
    void words(const NativeSaveFields& f, std::initializer_list<unsigned> offsets) { for (auto offset : offsets) { word(f.words.at(offset)); } }
    void flags(const NativeSaveFields& f, std::initializer_list<unsigned> offsets) { for (auto offset : offsets) { flag(f.flag(offset)); } }
    void block(const NativeSaveFields& f, unsigned offset, unsigned size) { for (unsigned i = 0; i < size; i += 4) { word(f.words.at(offset+i)); } }
    template<class T> void raw(const T& value) { bytes.insert(bytes.end(),value.begin(),value.end()); }
    void egg(const std::optional<NativeSavedEgg>& egg) {
        flag(bool(egg)); if (!egg) { return; }
        word(egg->type); word(egg->bonus); real(egg->spark); real(egg->x); real(egg->y);
    }
};
inline std::vector<std::uint8_t> encode(const NativeStompedSave& s)
{
    if (s.flash || !s.scene.empty() || !s.popups.empty() || !s.effects.empty()) { throw std::runtime_error("Unsupported fixture scene"); }
    Writer w; w.fixed(s.mode); w.fixed(s.description); for (auto pixel : s.thumbnail.pixels) { w.word(pixel); }
    w.word(s.selectionSeed); w.flag(s.globalFlag); const auto& g = s.game;
    w.words(g,{576,568,120,124,100,104,108,112,116}); w.flags(g,{176,177});
    w.words(g,{260,264,292,296,300}); w.flags(g,{304,305,306}); w.words(g,{308}); w.block(g,312,8);
    w.words(g,{320,332,344,348,352,456,460,464,468}); w.text(g.strings.at(476));
    w.flags(g,{364,256}); w.words(g,{448}); w.flags(g,{452,128});
    w.real(s.grid.originY); for (auto cell : s.grid.cells) { w.word(cell); }
    w.real(s.grid.lastRow); w.raw(s.grid.serializedTail);
    for (auto cell : s.grid.attachments) { w.word(cell.column); w.word(cell.row); } w.word(0xffffffffu); w.word(0xffffffffu);
    for (const auto& f : s.marks) { w.flag(true); w.block(f,4,8); w.words(f,{12}); } w.flag(false);
    w.words(s.sling,{20,24,28}); w.block(s.sling,32,8); w.block(s.sling,40,8); w.block(s.sling,48,8);
    w.block(s.sling,56,80); w.block(s.sling,2636,8); w.block(s.sling,2644,8); w.words(s.sling,{2652,2656,2660,2664,2668,2672});
    w.flags(s.sling,{2724}); w.words(s.sling,{2732}); w.egg(s.loaded); w.egg(s.replacing);
    w.words(s.feeder,{12,16,20}); w.block(s.feeder,24,8); w.flags(s.feeder,{40}); w.words(s.feeder,{44}); w.flags(s.feeder,{48});
    w.words(s.feeder,{52}); w.flags(s.feeder,{56,57,58}); w.egg(s.held); w.egg(s.thrown);
    w.words(s.caption,{12,16}); w.flags(s.caption,{28}); w.words(s.caption,{20,24}); w.flag(false); // Flash.
    for (const auto& f : s.flights) {
        w.flag(true); w.words(f,{4,8,12}); w.block(f,24,8); w.block(f,36,8); w.block(f,48,8); w.flags(f,{32,44});
    }
    w.flag(false); w.flag(false); w.flag(false); w.flag(false); // End flights, effects, scene, popups.
    w.words(g,{888,892}); w.flags(g,{896}); w.words(g,{900,904,908}); w.flags(g,{912,913,914}); w.words(g,{916,920});
    w.raw(s.sequence); w.words(g,{1436,1440,1444,1448,1452,1456,1460,1464,1468,1472});
    w.text(g.strings.at(1476)); w.text(g.strings.at(1497)); w.words(g,{1548,1552}); w.flags(g,{1568}); w.words(g,{1572,1576});
    w.word(std::uint32_t(s.embedded.size())); w.word(s.nextRoundOffset); w.word(s.restartOffset); w.raw(s.embedded);
    return std::move(w.bytes);
}
inline NativeSaveFields flight(unsigned type, unsigned bonus, float x, float y, float vx, float vy, bool foreground = true) {
    NativeSaveFields f; f.words = {{4,type},{8,bonus},{32,foreground},{44,0},{48,12345},{52,0xfffffc25u}};
    number(f,12,type ? 0.f : 1.7f); number(f,24,x); number(f,28,y); number(f,36,vx); number(f,40,vy); return f;
}
}
