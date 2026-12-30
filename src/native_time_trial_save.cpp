#include "native_time_trial_save.h"
#include "binary_reader.h"

NativeTimeTrialSave NativeTimeTrialSave::parse(const std::vector<std::uint8_t>& bytes)
{
    std::size_t offset=0;
    NativeTimeTrialSave result{readNativeSaveCommon(bytes,"Time Trial",offset)};
    BinaryReader reader(bytes,offset);
    for(unsigned member:{584u,588u,592u}) { result.common.game.words[member]=reader.u32(); }
    if(reader.remaining()!=0) { throw std::runtime_error("Invalid native Time Trial tail size"); }
    const auto& game=result.common.game;
    if(game.integer(120)<1 || game.integer(120)>3 || game.integer(124)!=3) {
        throw std::runtime_error("Invalid native Time Trial mode or difficulty");
    }
    return result;
}
