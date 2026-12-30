#include "native_time_trial_save.h"
#include <iostream>
#include <stdexcept>

namespace {
void expect(bool value,const char* message) { if(!value) { throw std::runtime_error(message); } }
template<class F> void rejected(F action,const char* message)
{
    bool failed=false; try { action(); } catch(const std::exception&) { failed=true; } expect(failed,message);
}
void put(std::vector<std::uint8_t>& bytes,std::size_t offset,std::uint32_t value)
{
    for(unsigned i=0;i<4;++i) { bytes.at(offset+i)=std::uint8_t(value>>(i*8)); }
}
}
int main(int argc,char** argv)
{
    try {
        expect(argc==2,"Expected provided data directory"); ImageLoader resources(std::filesystem::u8path(argv[1]));
        const auto bytes=resources.readBinary("SLOT0.SAV",32*1024*1024); const auto original=bytes;
        const auto save=NativeTimeTrialSave::parse(bytes); const auto& s=save.common;
        expect(bytes.size()==21297&&s.mode=="Time Trial"&&s.description=="Saved Game","Supplied SLOT0 header changed");
        expect(s.selectionSeed==12072468&&s.globalFlag&&s.game.integer(120)==2&&s.game.integer(124)==3,
            "Time Trial seed/global/mode/skill was not read from the common prefix");
        expect(s.game.integer(568)==-24293&&s.game.integer(460)==24293&&s.game.integer(104)==416&&
            s.game.integer(108)==208&&s.game.integer(112)==250&&s.game.integer(116)==250&&s.game.integer(260)==-258,
            "Supplied Time Trial timer or movement geometry changed");
        expect(!s.game.flag(304)&&!s.game.flag(305)&&!s.game.flag(306)&&s.game.integer(308)==350&&s.game.integer(456)==-480,
            "Supplied unfinished Time Trial flags changed");
        expect(s.game.integer(320)==5254980,"Parser normalized an unused native field rather than preserving its raw word");
        expect(bytes.at(21271)==0x74&&s.caption.flag(28)&&s.caption.integer(28)==1,
            "Native ReadBool did not normalize the supplied unused caption byte");
        expect(s.game.integer(584)==269&&s.game.integer(588)==47&&s.game.integer(592)==30,
            "Time Trial tail was not three native counters in order");
        expect(s.embedded.empty()&&s.levels.rounds.empty()&&!s.game.words.count(888),"Time Trial invented a Stomped tail or EGG");
        std::size_t tail=0; const auto common=readNativeSaveCommon(bytes,"Time Trial",tail);
        expect(tail==21285&&tail+12==bytes.size()&&common.grid.cells==s.grid.cells&&common.scene.size()==s.scene.size()&&
            !common.game.words.count(584),"Common reader consumed or interpreted the mode-specific tail");
        auto changed=bytes; put(changed,tail,0x12345678); put(changed,tail+4,0x87654321); put(changed,tail+8,99);
        const auto words=NativeTimeTrialSave::parse(changed).common.game.words;
        expect(words.at(584)==0x12345678&&words.at(588)==0x87654321&&words.at(592)==99,"Tail words lost little-endian bit patterns");
        changed=bytes;changed.at(21271)=0;
        expect(!NativeTimeTrialSave::parse(changed).common.caption.flag(28),"Zero native caption flag became true");
        changed.at(21271)=255;
        expect(NativeTimeTrialSave::parse(changed).common.caption.integer(28)==1,"Nonzero native caption flag was rejected or kept unnormalized");
        for(unsigned removed=1;removed<=12;++removed) {
            auto shortFile=bytes; shortFile.resize(shortFile.size()-removed);
            rejected([&] { NativeTimeTrialSave::parse(shortFile); },"Truncated Time Trial tail was accepted");
        }
        changed=bytes; changed.push_back(0); rejected([&] { NativeTimeTrialSave::parse(changed); },"Trailing Time Trial data was accepted");
        for(const auto name:{"SLOT1.SAV","SLOT3.SAV"}) {
            const auto other=resources.readBinary(name,32*1024*1024);
            expect(NativeSaveHeader::parse(other).mode=="Fossil Puzzle","Provided Fossil fixture mode changed");
            rejected([&] { NativeTimeTrialSave::parse(other); },"Fossil save was accepted as Time Trial");
        }
        for(const auto name:{"SLOT2.SAV","SLOT4.SAV"}) {
            const auto stomped=resources.readBinary(name,32*1024*1024); const auto parsed=NativeStompedSave::parse(stomped);
            expect(parsed.mode=="Stomped Puzzle"&&!parsed.levels.rounds.empty()&&!parsed.embedded.empty(),
                "Common reader extraction broke provided Stomped embedded-level parsing");
        }
        expect(bytes==original,"Native parser modified caller-provided bytes");
        std::cout<<"Native Time Trial shared prefix, exact three-word tail, supplied modes and Stomped regression passed\n"; return 0;
    } catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
}
