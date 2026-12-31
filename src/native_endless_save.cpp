#include "native_endless_save.h"
#include "binary_reader.h"

NativeEndlessSave NativeEndlessSave::parse(const std::vector<std::uint8_t>& bytes)
{
    std::size_t offset=0;
    NativeEndlessSave result;
    result.common=readNativeSaveCommon(bytes,"Endless Puzzle",offset);
    BinaryReader reader(bytes,offset);
    const auto words=[&](NativeSaveFields& fields,std::initializer_list<unsigned> members) {
        for(const auto member:members) { fields.words[member]=reader.u32(); }
    };
    // 0x40D0C0: impulse, accumulated Whirleys, then future Whirley speed.
    words(result.common.game,{620,624,612});
    // 0x42B630 / 0x42B6C0. ReadBool normalizes any nonzero byte.
    words(result.kroney,{12,16,20,24,28,32,36});
    for(unsigned member:{40u,41u,42u,43u}) { result.kroney.words[member]=reader.u8()!=0; }
    // 0x435DD0 / 0x435E20: upper/lower threshold, cooldown/interval, rate/min.
    words(result.descent,{12,16,20,24,28,32});
    // 0x4420E0 / 0x442150: the final 24 bytes are copied raw, including
    // the pending-hit byte at+76 AND its three native padding bytes.
    while(reader.u8()!=0) {
        if(result.whirleys.size()>=200000) { throw std::runtime_error("Invalid native Endless Whirley count"); }
        NativeSaveFields bird;
        for(unsigned member=16;member<80;member+=4) { bird.words[member]=reader.u32(); }
        result.whirleys.push_back(std::move(bird));
    }
    if(reader.remaining()!=0) { throw std::runtime_error("Invalid native Endless tail size"); }
    const auto& game=result.common.game;
    if(game.integer(120)<1 || game.integer(120)>3 || game.integer(124)!=1) {
        throw std::runtime_error("Invalid native Endless mode or difficulty");
    }
    return result;
}
