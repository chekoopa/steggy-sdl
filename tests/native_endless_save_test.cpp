#include "native_endless_fixture.h"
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
}
int main(int argc,char** argv)
{
    try {
        expect(argc==2,"Expected provided data directory");const ImageLoader resources(std::filesystem::u8path(argv[1]));
        const auto supplied=resources.readBinary("SLOT4.SAV",32*1024*1024);
        auto fixture=native_endless_fixture::make(resources);
        const auto fixed=native_endless_fixture::encode(fixture);const auto original=fixed;
        const auto save=NativeEndlessSave::parse(fixed);const auto& c=save.common;
        expect(c.mode=="Endless Puzzle" && c.description=="Saved Game" && c.game.integer(124)==1 && c.game.integer(120)==2,
            "Synthetic Endless mode/difficulty did not match the native class");
        expect(c.game.integer(568)==1250 && c.game.integer(460)==12345 && c.game.integer(612)==1 && c.game.integer(624)==3 && c.game.number(620)==0,
            "Endless tail game words did not preserve their native member offsets");
        expect(c.game.flag(176)&&c.game.flag(177)&&c.game.flag(256)&&c.game.flag(364)&&
            !c.game.flag(304)&&!c.game.flag(305)&&!c.game.flag(306)&&c.grid.cells==fixture.common.grid.cells,
            "Endless parser changed the verified shared gameplay prefix");
        expect(c.embedded.empty()&&c.levels.rounds.empty()&&!c.game.words.count(888)&&!c.game.words.count(584),
            "Endless parser invented an EGG, Stomped or Time Trial tail");
        expect(save.kroney.words==fixture.kroney.words && save.descent.words==fixture.descent.words && save.whirleys.empty(),
            "Kroney/descent fields were omitted, reordered or normalized as another type");
        std::size_t tail=0;const auto common=readNativeSaveCommon(fixed,"Endless Puzzle",tail);
        expect(tail+69==fixed.size() && !common.game.words.count(620) && common.grid.cells==c.grid.cells,
            "Empty-bird Endless tail is not exactly 69 bytes after the common reader");
        for(unsigned removed=1;removed<=69;++removed) {
            auto truncated=fixed;truncated.resize(truncated.size()-removed);
            rejected([&] { NativeEndlessSave::parse(truncated); },"Truncated Endless tail was accepted");
        }
        auto changed=fixed;changed.push_back(0);rejected([&] { NativeEndlessSave::parse(changed); },"Trailing Endless tail data was accepted");
        // Native ReadBool normalizes Kroney flags; unrelated raw blocks retain
        // their exact bytes. This is separate from importer validation.
        changed=fixed;changed.at(tail+12+28)=0xff;changed.at(tail+12+29)=0x74;
        const auto flags=NativeEndlessSave::parse(changed).kroney;
        expect(flags.integer(40)==1&&flags.integer(41)==1,"Kroney native ReadBool did not normalize nonzero bytes");
        changed=fixed;put(changed,tail+4,0xffffffffu);put(changed,tail+8,0x87654321u);
        const auto raw=NativeEndlessSave::parse(changed).common.game;
        expect(raw.integer(624)==-1&&raw.words.at(612)==0x87654321u,"Endless parser discarded signed/wrapped native tail words");
        constexpr auto fields=NativeSaveHeader::byteSize+5;
        for(unsigned mode:{0u,2u,3u}) { changed=fixed;put(changed,fields+12,mode);
            rejected([&] { NativeEndlessSave::parse(changed); },"Another native game kind was accepted as Endless"); }
        for(unsigned difficulty:{0u,4u}) { changed=fixed;put(changed,fields+8,difficulty);
            rejected([&] { NativeEndlessSave::parse(changed); },"Unsupported Endless difficulty was accepted"); }
        fixture.whirleys={native_endless_fixture::whirley(),native_endless_fixture::whirley(6)};
        fixture.whirleys[0].words[76]=0x9abcde00u;fixture.whirleys[1].words[76]=0xfedcba01u;
        native_fixture::number(fixture.whirleys[1],52,11.75f);fixture.whirleys[1].words[48]=2;
        const auto birds=native_endless_fixture::encode(fixture);const auto parsed=NativeEndlessSave::parse(birds);
        expect(birds.size()==fixed.size()+130 && parsed.whirleys.size()==2 &&
            parsed.whirleys[0].words==fixture.whirleys[0].words && parsed.whirleys[1].words==fixture.whirleys[1].words,
            "Whirley native 64-byte records did not preserve order or raw member words");
        expect((parsed.whirleys[0].words.at(76)&255)==0 && (parsed.whirleys[1].words.at(76)&255)==1 &&
            parsed.whirleys[1].number(52)==11.75f && parsed.whirleys[1].integer(48)==2,
            "Whirley pending low byte was confused with its padding or animation fields");
        changed=birds;changed.at(tail+68)=0x80;
        expect(NativeEndlessSave::parse(changed).whirleys.size()==2,"Whirley list ReadBool rejected a noncanonical true byte");
        for(unsigned removed=1;removed<=130;++removed) { auto truncated=birds;truncated.resize(truncated.size()-removed);
            rejected([&] { NativeEndlessSave::parse(truncated); },"Truncated Whirley record/list was accepted"); }
        unsigned actualEndless=0;
        for(const auto& name:resources.namesWithExtension(".sav")) {
            const auto bytes=resources.readBinary(name,32*1024*1024);
            if(NativeSaveHeader::parse(bytes).mode=="Endless Puzzle") {
                const auto actual=NativeEndlessSave::parse(bytes);
                expect(actual.common.mode=="Endless Puzzle" && actual.common.game.integer(124)==1,
                    "Supplied Endless SAV did not retain its native identity");++actualEndless;
            } else { rejected([&] { NativeEndlessSave::parse(bytes); },"Supplied other-mode SAV was accepted as Endless"); }
        }
        expect(fixed==original && resources.readBinary("SLOT4.SAV",32*1024*1024)==supplied,"Native parsing/fixture construction changed its source asset");
        std::cout<<"Native Endless shared prefix, exact 69-byte tail, raw Whirley records and synthetic fixture passed; actual supplied Endless saves: "
            <<actualEndless<<'\n';
        return 0;
    }catch(const std::exception& e) { std::cerr<<e.what()<<'\n';return 1; }
}
