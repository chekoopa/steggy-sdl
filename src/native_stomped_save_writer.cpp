#include "native_stomped_save.h"
#include <cstring>
#include <filesystem>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

// Explicit little-endian writes: 0x405140 / 0x40F440; no x64 object layouts.
struct NativeWriter {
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
    void object(const NativeSavedObject& object) {
        word(object.kind); const auto& f = object.fields; block(f,4,8);
        switch (object.kind) {
        case 0: break;
        case 1: words(f,{28,32,20,24}); break;
        case 2: words(f,{28,32}); flags(f,{20}); words(f,{24}); break;
        case 3: block(f,20,8); break;
        case 4: words(f,{20,24}); flags(f,{28}); break;
        case 5: words(f,{20,24,36}); block(f,28,8); break;
        case 6: words(f,{20}); text(f.strings.at(16)); flags(f,{24}); words(f,{28,32,36}); break;
        case 7: words(f,{20,28,32,24}); break;
        case 8: block(f,16,8); block(f,24,8); words(f,{32,40}); break;
        case 9: words(f,{20}); block(f,24,8); break;
        default: throw std::runtime_error("Unsupported native scene object");
        }
    }
};
std::vector<std::uint8_t> NativeStompedSave::encode() const
{
    const auto& s = *this;
    if (s.mode != "Stomped Puzzle" || s.description.size() > 19 || s.description.find(char(0)) != std::string::npos ||
        s.thumbnail.width != 60 || s.thumbnail.height != 60 || s.thumbnail.pixels.size() != 3600 || s.embedded.size() > 16*1024*1024) {
        throw std::runtime_error("Unsupported native SAV metadata");
    }
    NativeWriter w; w.fixed(s.mode); w.fixed(s.description); for (auto pixel : s.thumbnail.pixels) { w.word(pixel); }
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
    w.words(s.caption,{12,16}); w.flags(s.caption,{28}); w.words(s.caption,{20,24});
    w.flag(bool(s.flash));
    if (s.flash) { w.words(*s.flash,{12}); w.flags(*s.flash,{16}); w.words(*s.flash,{20,24}); }
    for (const auto& f : s.flights) {
        w.flag(true); w.words(f,{4,8,12}); w.block(f,24,8); w.block(f,36,8); w.block(f,48,8); w.flags(f,{32,44});
    }
    w.flag(false);
    for (const auto& f : s.effects) { w.flag(true); w.words(f,{8,12,16,20,24,28}); w.flags(f,{32}); w.words(f,{36,40}); } w.flag(false);
    for (const auto& o : s.scene) { w.flag(true); w.object(o); } w.flag(false);
    for (const auto& o : s.popups) { w.flag(true); w.object(o); } w.flag(false);
    w.words(g,{888,892}); w.flags(g,{896}); w.words(g,{900,904,908}); w.flags(g,{912,913,914}); w.words(g,{916,920});
    w.raw(s.sequence); w.words(g,{1436,1440,1444,1448,1452,1456,1460,1464,1468,1472});
    w.text(g.strings.at(1476)); w.text(g.strings.at(1497)); w.words(g,{1548,1552}); w.flags(g,{1568}); w.words(g,{1572,1576});
    w.word(std::uint32_t(s.embedded.size())); w.word(s.nextRoundOffset); w.word(s.restartOffset); w.raw(s.embedded);
    NativeStompedSave::parse(w.bytes);
    return std::move(w.bytes);
}

void writeNewNativeStomped(const std::filesystem::path& path, const NativeStompedSave& save)
{
    // 2.71 restores +306 but never constructs the Replay button (+516).
    // Its next result-panel update dereferences null at 0x405091. Keep the
    // wire codec usable for SDL import/analysis, but never publish that SAV.
    if (save.game.flag(306)) { throw std::runtime_error("Cannot export open results: original 2.71 loader leaves Replay null and crashes; export before results open"); }
    const auto bytes = save.encode();
    if (path.empty()) { throw std::runtime_error("Missing SAV export path"); }
    if (!path.parent_path().empty()) { std::filesystem::create_directories(path.parent_path()); }
#ifdef _WIN32
    HANDLE file = CreateFileW(path.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if (file == INVALID_HANDLE_VALUE) { throw std::runtime_error("Cannot create a new SAV; an existing file is never replaced"); }
    DWORD written = 0;
    const bool success = WriteFile(file,bytes.data(),DWORD(bytes.size()),&written,nullptr) && written == bytes.size() && FlushFileBuffers(file);
    CloseHandle(file);
#else
    const int file = open(path.c_str(),O_WRONLY|O_CREAT|O_EXCL,0600);
    if (file < 0) { throw std::runtime_error("Cannot create a new SAV; an existing file is never replaced"); }
    std::size_t written = 0;
    while (written < bytes.size()) { const auto n = write(file,bytes.data()+written,bytes.size()-written); if (n <= 0) { break; } written += std::size_t(n); }
    const bool success = written == bytes.size() && fsync(file) == 0; close(file);
#endif
    if (!success) { std::error_code error; std::filesystem::remove(path,error); throw std::runtime_error("SAV export write failed"); }
}
