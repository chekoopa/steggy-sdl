#include "native_stomped_save.h"
#include "binary_reader.h"
#include <algorithm>

namespace {
void require(bool valid, const char* message) { if (!valid) { throw std::runtime_error(std::string("Invalid native Stomped save: ")+message); } }
struct Reader {
    BinaryReader data;
    explicit Reader(const std::vector<std::uint8_t>& bytes, std::size_t offset = 0) : data(bytes,offset) {}
    void words(NativeSaveFields& fields, std::initializer_list<unsigned> offsets) { for (auto offset : offsets) { fields.words[offset] = data.u32(); } }
    bool flag() {
        const auto offset=data.position();const auto value=data.u8();
        if(value>1) { throw std::runtime_error("Invalid native Stomped save: Boolean at byte "+std::to_string(offset)+" (raw "+std::to_string(value)+")"); }
        return value != 0;
    }
    void flags(NativeSaveFields& fields, std::initializer_list<unsigned> offsets) { for (auto offset : offsets) { fields.words[offset] = flag(); } }
    void block(NativeSaveFields& fields, unsigned offset, unsigned size) {
        for (unsigned i = 0; i < size; i += 4) { fields.words[offset+i] = data.u32(); }
    }
    std::optional<NativeSavedEgg> egg() {
        if (!flag()) { return {}; }
        NativeSavedEgg egg; egg.type = data.u32(); egg.bonus = data.u32(); egg.spark = data.f32(); egg.x = data.f32(); egg.y = data.f32();
        require(egg.type <= 20 && egg.bonus <= 10 && egg.spark >= 0 && egg.spark < 3,"Egg type/bonus/spark"); return egg;
    }
    template<class T, class F> void list(std::vector<T>& list, F read) {
        while (flag()) { require(list.size() < 200000,"Object count"); T item{}; read(item); list.push_back(std::move(item)); }
    }
    void object(NativeSavedObject& object) {
        object.kind = data.u32(); auto& f = object.fields; block(f,4,8);
        switch (object.kind) {
        case 0: break;
        case 1: words(f,{28,32,20,24}); break;
        case 2: words(f,{28,32}); flags(f,{20}); words(f,{24}); break;
        case 3: block(f,20,8); break;
        case 4: words(f,{20,24}); flags(f,{28}); break;
        case 5: words(f,{20,24,36}); block(f,28,8); break;
        case 6: words(f,{20}); f.strings[16] = data.nulString(4096); flags(f,{24}); words(f,{28,32,36}); break;
        case 7: words(f,{20,28,32,24}); break;
        case 8: block(f,16,8); block(f,24,8); words(f,{32,40}); break;
        case 9: words(f,{20}); block(f,24,8); break;
        default: throw std::runtime_error("Unsupported native scene object "+std::to_string(object.kind));
        }
    }
};
std::string fixedString(const std::array<std::uint8_t,20>& bytes) {
    const auto end = std::find(bytes.begin(),bytes.end(),0); require(end != bytes.end(),"Header string terminator"); return {bytes.begin(),end};
}
}
std::int32_t NativeSaveFields::integer(unsigned offset) const {
    const auto value = words.at(offset);
    return std::int32_t(value <= 0x7fffffffu ? std::int64_t(value) : std::int64_t(value)-0x100000000ll);
}
float NativeSaveFields::number(unsigned offset) const {
    const auto value = words.at(offset); float result; std::memcpy(&result,&value,4);
    require(std::isfinite(result) && std::abs(result) <= 1e7f,"Float"); return result;
}
NativeSaveHeader NativeSaveHeader::parse(const std::vector<std::uint8_t>& bytes)
{
    Reader r(bytes); NativeSaveHeader s;
    s.mode = fixedString(r.data.bytes<20>()); s.description = fixedString(r.data.bytes<20>());
    s.thumbnail = {60,60,std::vector<std::uint32_t>(3600)};
    for (auto& pixel : s.thumbnail.pixels) { pixel = r.data.u32(); }
    return s;
}
NativeStompedSave readNativeSaveCommon(const std::vector<std::uint8_t>& bytes,const std::string& expectedMode,std::size_t& tailOffset)
{
    require(bytes.size() <= 32*1024*1024,"File size");
    auto header = NativeSaveHeader::parse(bytes); NativeStompedSave s;
    s.mode = std::move(header.mode); s.description = std::move(header.description); s.thumbnail = std::move(header.thumbnail);
    require(s.mode == expectedMode,expectedMode=="Stomped Puzzle" ? "Save mode is not Stomped" : "Unexpected save mode");
    Reader r(bytes,NativeSaveHeader::byteSize);
    s.selectionSeed = r.data.u32(); s.globalFlag = r.flag();
    auto& g = s.game;
    r.words(g,{576,568,120,124,100,104,108,112,116}); r.flags(g,{176,177});
    r.words(g,{260,264,292,296,300}); r.flags(g,{304,305,306}); r.words(g,{308}); r.block(g,312,8);
    r.words(g,{320,332,344,348,352,456,460,464,468}); g.strings[476] = r.data.nulString(256);
    r.flags(g,{364,256}); r.words(g,{448}); r.flags(g,{452,128});
    s.grid.originY = r.data.f32(); for (auto& cell : s.grid.cells) { cell = r.data.u32(); }
    s.grid.lastRow = r.data.f32(); s.grid.serializedTail = r.data.bytes<43>();
    require(s.grid.lastRow >= -1 && s.grid.lastRow < 100 && std::abs(s.grid.originY) <= 10000,"Grid geometry");
    while (true) {
        const auto col = r.data.i32(), row = r.data.i32(); if (col == -1 && row == -1) { break; }
        require(col >= 0 && col < 15 && row >= 0 && row < 100 && s.grid.attachments.size() < 1500,"Dynamite coordinate");
        s.grid.attachments.push_back({col,row});
    }
    r.list(s.marks,[&](auto& f) { r.block(f,4,8); r.words(f,{12}); });
    r.words(s.sling,{20,24,28}); r.block(s.sling,32,8); r.block(s.sling,40,8); r.block(s.sling,48,8);
    r.block(s.sling,56,80); r.block(s.sling,2636,8); r.block(s.sling,2644,8); r.words(s.sling,{2652,2656,2660,2664,2668,2672});
    r.flags(s.sling,{2724}); r.words(s.sling,{2732}); s.loaded = r.egg(); s.replacing = r.egg();
    r.words(s.feeder,{12,16,20}); r.block(s.feeder,24,8); r.flags(s.feeder,{40}); r.words(s.feeder,{44}); r.flags(s.feeder,{48});
    r.words(s.feeder,{52}); r.flags(s.feeder,{56,57,58}); s.held = r.egg(); s.thrown = r.egg();
    r.words(s.caption,{12,16});
    // 0x431F5E calls ReadBool (0x414B70): test/setne normalizes any
    // nonzero byte. The unused caption+28 in supplied Time Trial SLOT0
    // contains 0x74; rejecting that byte would reject a native-loadable SAV.
    s.caption.words[28]=r.data.u8()!=0;
    r.words(s.caption,{20,24});
    if (r.flag()) { NativeSaveFields f; r.words(f,{12}); r.flags(f,{16}); r.words(f,{20,24}); s.flash = std::move(f); }
    r.list(s.flights,[&](auto& f) { r.words(f,{4,8,12}); r.block(f,24,8); r.block(f,36,8); r.block(f,48,8); r.flags(f,{32,44}); });
    r.list(s.effects,[&](auto& f) { r.words(f,{8,12,16,20,24,28}); r.flags(f,{32}); r.words(f,{36,40}); });
    r.list(s.scene,[&](auto& o) { r.object(o); }); r.list(s.popups,[&](auto& o) { r.object(o); });
    tailOffset=r.data.position();
    return s;
}
NativeStompedSave NativeStompedSave::parse(const std::vector<std::uint8_t>& bytes)
{
    std::size_t prefixOffset=0;
    auto s=readNativeSaveCommon(bytes,"Stomped Puzzle",prefixOffset);
    Reader r(bytes,prefixOffset); auto& g=s.game;
    // Stomped-specific tail, 0x40F6B0. The bonus script at +1180 is not written by the original.
    r.words(g,{888,892}); r.flags(g,{896}); r.words(g,{900,904,908}); r.flags(g,{912,913,914}); r.words(g,{916,920});
    s.sequence = r.data.bytes<256>(); r.words(g,{1436,1440,1444,1448,1452,1456,1460,1464,1468,1472});
    g.strings[1476] = r.data.nulString(256); g.strings[1497] = r.data.nulString(256);
    r.words(g,{1548,1552}); r.flags(g,{1568}); r.words(g,{1572,1576});
    const auto size = r.data.u32(); s.nextRoundOffset = r.data.u32(); s.restartOffset = r.data.u32();
    require(size == r.data.remaining(),"Embedded level size or trailing data");
    const auto offset = r.data.position(); s.embedded.assign(bytes.begin()+offset,bytes.end());
    s.levels = StompedLevels::parse(s.embedded,"embedded.egg");
    const int difficulty = g.integer(120); require(difficulty >= 1 && difficulty <= 3,"Difficulty");
    bool found = false;
    const bool beforeReload = g.flag(912) && !g.flag(913);
    for (std::size_t i = 0; i < s.levels.rounds.size(); ++i) {
        const auto next = beforeReload ? s.levels.rounds[i].gridFileOffset :
            i+1 < s.levels.rounds.size() ? s.levels.rounds[i+1].fileOffset : s.embedded.size()-1;
        if (next == s.nextRoundOffset) { s.roundIndex = i; found = true; break; }
    }
    require(found,"Current round offset");
    return s;
}
