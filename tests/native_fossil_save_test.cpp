#include "native_fossil_save.h"
#include <iostream>
#include <stdexcept>

namespace {
void expect(bool value,const char* message) { if(!value) { throw std::runtime_error(message); } }
template<class F> void rejected(F action,const char* message) {
    bool failed=false;try { action(); }catch(const std::exception&) { failed=true; }expect(failed,message);
}
void put(std::vector<std::uint8_t>& bytes,std::size_t offset,std::uint32_t value) {
    for(unsigned i=0;i<4;++i) { bytes.at(offset+i)=std::uint8_t(value>>(i*8)); }
}
void word(std::vector<std::uint8_t>& bytes,std::uint32_t value) {
    for(unsigned i=0;i<4;++i) { bytes.push_back(std::uint8_t(value>>(i*8))); }
}
void text(std::vector<std::uint8_t>& bytes,const std::string& value) {
    word(bytes,std::uint32_t(value.size()+1));bytes.insert(bytes.end(),value.begin(),value.end());bytes.push_back(0);
}
}
int main(int argc,char** argv)
{
    try {
        expect(argc==2,"Expected provided data directory");const ImageLoader resources(std::filesystem::u8path(argv[1]));
        for(const auto name:{"SLOT1.SAV","SLOT3.SAV"}) {
            const bool second=std::string(name)=="SLOT3.SAV";
            const auto bytes=resources.readBinary(name,32*1024*1024);const auto original=bytes;
            const auto save=NativeFossilSave::parse(bytes);const auto& c=save.common;const auto& g=c.game;
            expect(c.mode=="Fossil Puzzle"&&c.description=="Saved Game"&&g.integer(124)==2&&g.integer(120)==2,
                "Supplied Fossil identity or difficulty changed");
            expect(bytes.size()==(second?21096u:21108u)&&c.selectionSeed==(second?99594203u:23789890u)&&c.globalFlag,
                "Supplied Fossil header, selection token or first-music flag changed");
            expect(g.integer(568)==(second?7940:3760)&&g.integer(460)==(second?8392:3101)&&g.integer(468)==(second?2:1),
                "Supplied Fossil score, game time or baby count changed");
            expect(g.integer(588)==1&&g.integer(592)==1&&g.integer(596)==(second?3:2)&&g.integer(792)==0&&
                g.integer(600)==1&&g.integer(604)==(second?7:3)&&g.integer(700)==(second?3:2),
                "Campaign cursor, source mask, completed counter or fragment ordinal was reordered");
            expect(g.integer(104)==(second?256:288)&&g.integer(108)==(second?128:144)&&g.integer(668)==g.integer(104)&&
                g.integer(260)==0&&g.flag(256)&&g.flag(176)&&g.flag(364),"Loaded Fossil width or entrance flags changed");
            expect(!g.flag(304)&&!g.flag(305)&&!g.flag(306)&&g.flag(624)&&g.integer(628)==255&&g.integer(632)==400&&
                !g.flag(664)&&!g.flag(796)&&g.number(584)==0&&g.number(800)==.02f&&g.number(804)==.01f,
                "Supplied Strategic collection, transition or float fields changed");
            expect(save.firstCounters[0]==0&&save.firstCounters[1]==unsigned(second?3:2)&&g.integer(616)==0&&
                g.integer(612)==0&&g.integer(788)==0,"Duplicated counters or prompt/page were not read");
            expect(save.museum.has_value(),"Supplied automatic Museum was dropped");const auto& m=*save.museum;
            expect(m.fields.integer(12)==0&&m.fields.flag(28)&&m.fields.integer(32)==(second?255:39)&&
                m.fields.integer(36)==(second?0:216)&&m.fields.integer(40)==0&&m.fields.integer(44)==0&&
                !m.closeButton.flag(29)&&!m.rex&&m.closeButton.strings.at(92)==
                    (second?"Continue to Next Fossil!":"Continue to Next Fragment!"),
                "Supplied Museum reveal, button or controller fields were reordered");
            expect(c.embedded.empty()&&c.levels.rounds.empty()&&!g.words.count(888)&&!g.words.count(768)&&!g.words.count(764),
                "Fossil parser invented an EGG, image pulse or title-delay wire field");
            std::size_t tail=0;const auto common=readNativeSaveCommon(bytes,"Fossil Puzzle",tail);
            expect(tail==(second?20936u:20946u)&&common.grid.cells==c.grid.cells&&!common.game.words.count(584),
                "Common reader consumed or interpreted the Fossil tail");
            for(std::size_t remaining=0;remaining<bytes.size()-tail;++remaining) {
                auto truncated=bytes;truncated.resize(tail+remaining);
                rejected([&] { NativeFossilSave::parse(truncated); },"Truncated Fossil tail or Museum was accepted");
            }
            auto changed=bytes;changed.push_back(0);
            rejected([&] { NativeFossilSave::parse(changed); },"Trailing Fossil data was accepted");
            changed=bytes;put(changed,tail+64,0x87654321u);put(changed,tail+68,0x12345678u);
            put(changed,tail+72,111);put(changed,tail+76,222);
            const auto duplicate=NativeFossilSave::parse(changed);
            expect(duplicate.firstCounters[0]==0x87654321u&&duplicate.firstCounters[1]==0x12345678u&&
                duplicate.common.game.integer(616)==111&&duplicate.common.game.integer(700)==222,
                "Native duplicate counter last-write-wins semantics or raw first pair was lost");
            // Explicit synthetic no-Museum record, derived from an immutable
            // supplied prefix. It is not represented as an original SAV.
            changed=bytes;changed.resize(tail+108);changed.at(tail+107)=0;
            expect(!NativeFossilSave::parse(changed).museum,"Synthetic 108-byte closed-Museum tail was misread");
            changed.at(tail+80)=0x74;changed.at(tail+89)=0x80;changed.at(tail+98)=0xff;
            const auto flags=NativeFossilSave::parse(changed).common.game;
            expect(flags.integer(624)==1&&flags.integer(664)==1&&flags.integer(796)==1,
                "Fossil native ReadBool did not normalize nonzero bytes");
            // Synthetic terminal Museum + Rex record covers the optional
            // pointer-presence markers without treating any bytes as pointers.
            changed.at(tail+107)=0x80;
            word(changed,4873);changed.push_back(1);word(changed,255);word(changed,17);word(changed,0);word(changed,0);
            changed.push_back(0);text(changed,"BEWARE!");changed.push_back(1);
            word(changed,0);word(changed,798);word(changed,0);word(changed,0x41160000u);changed.push_back(0x74);
            const auto terminal=NativeFossilSave::parse(changed);
            expect(terminal.museum&&terminal.museum->rex&&terminal.museum->fields.integer(12)==4873&&
                terminal.museum->closeButton.strings.at(92)=="BEWARE!"&&terminal.museum->rex->integer(104)==798&&
                terminal.museum->rex->number(112)==9.375f&&terminal.museum->rex->integer(116)==1,
                "Synthetic terminal Museum or Rex wire fields were reordered");
            auto badString=changed;put(badString,tail+130,0xffffffffu);
            rejected([&] { NativeFossilSave::parse(badString); },"Unbounded Museum label was accepted");
            for(unsigned removed=1;removed<=17;++removed) { auto truncated=changed;truncated.resize(truncated.size()-removed);
                rejected([&] { NativeFossilSave::parse(truncated); },"Truncated optional Rex was accepted"); }
            constexpr auto fields=NativeSaveHeader::byteSize+5;
            for(unsigned mode:{0u,1u,3u}) { changed=bytes;put(changed,fields+12,mode);
                rejected([&] { NativeFossilSave::parse(changed); },"Another native game identity was accepted as Fossil"); }
            for(unsigned difficulty:{0u,4u}) { changed=bytes;put(changed,fields+8,difficulty);
                rejected([&] { NativeFossilSave::parse(changed); },"Unsupported native difficulty was accepted"); }
            expect(bytes==original&&resources.readBinary(name,32*1024*1024)==original,"Parser changed supplied SAV bytes");
        }
        for(const auto name:{"SLOT0.SAV","SLOT2.SAV","SLOT4.SAV"}) {
            const auto other=resources.readBinary(name,32*1024*1024);
            rejected([&] { NativeFossilSave::parse(other); },"Another supplied mode was accepted as Fossil");
        }
        std::cout<<"Native Fossil supplied SLOT1/SLOT3, 108-byte tail, automatic Museum, duplicate counters and synthetic Rex passed\n";
        return 0;
    }catch(const std::exception& e) { std::cerr<<e.what()<<'\n';return 1; }
}
