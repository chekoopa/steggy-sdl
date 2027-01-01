#include "native_fossil_save.h"
#include "binary_reader.h"

NativeFossilSave NativeFossilSave::parse(const std::vector<std::uint8_t>& bytes)
{
    std::size_t offset=0;
    NativeFossilSave result;
    result.common=readNativeSaveCommon(bytes,"Fossil Puzzle",offset);
    BinaryReader reader(bytes,offset);
    auto word=[&](NativeSaveFields& fields,unsigned member) { fields.words[member]=reader.u32(); };
    // Native ReadBool 0x414B70 normalizes any nonzero byte.
    auto flag=[&](NativeSaveFields& fields,unsigned member) { fields.words[member]=reader.u8()!=0; };
    auto& game=result.common.game;
    for(unsigned member:{584u,588u,592u,596u,792u,600u,604u}) { word(game,member); }
    for(unsigned member:{12u,16u,20u,24u,28u,32u,36u}) { word(result.kroney,member); }
    for(unsigned member:{40u,41u,42u,43u}) { flag(result.kroney,member); }
    word(game,612);
    result.firstCounters={reader.u32(),reader.u32()};
    word(game,616);word(game,700);flag(game,624);
    word(game,628);word(game,632);flag(game,664);
    word(game,668);word(game,788);flag(game,796);
    word(game,800);word(game,804);
    if(reader.u8()!=0) {
        result.museum.emplace();auto& museum=*result.museum;
        word(museum.fields,12);flag(museum.fields,28);
        for(unsigned member:{32u,36u,40u,44u}) { word(museum.fields,member); }
        flag(museum.closeButton,29);
        museum.closeButton.strings[92]=reader.nulString(256);
        if(reader.u8()!=0) {
            museum.rex.emplace();
            for(unsigned member:{4u,104u,108u,112u}) { word(*museum.rex,member); }
            flag(*museum.rex,116);
        }
    }
    if(reader.remaining()!=0) { throw std::runtime_error("Invalid native Fossil tail size"); }
    if(game.integer(120)<1 || game.integer(120)>3 || game.integer(124)!=2) {
        throw std::runtime_error("Invalid native Fossil mode or difficulty");
    }
    return result;
}
