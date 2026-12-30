#pragma once
#include "stomped_levels.h"
#include <map>
#include <optional>
#include <filesystem>

// Common SLOTn.SAV header, also readable for modes not implemented by the port.
struct NativeSaveHeader {
    static constexpr std::size_t byteSize = 40+60*60*4;
    std::string mode, description;
    Image thumbnail;
    static NativeSaveHeader parse(const std::vector<std::uint8_t>& bytes);
};

// Original x86 member offsets label fields whose on-disk order differs from layout.
// No pointer values are dereferenced and no raw C++ object images are loaded.
struct NativeSaveFields {
    std::map<unsigned,std::uint32_t> words;
    std::map<unsigned,std::string> strings;
    std::int32_t integer(unsigned offset) const;
    float number(unsigned offset) const;
    bool flag(unsigned offset) const { return integer(offset) != 0; }
};
struct NativeSavedEgg {
    unsigned type = 0, bonus = 0;
    float spark = 0, x = 0, y = 0;
};
struct NativeSavedObject {
    unsigned kind = 0;
    NativeSaveFields fields;
};
struct NativeStompedSave {
    std::string mode, description;
    Image thumbnail;
    std::uint32_t selectionSeed = 0;
    bool globalFlag = false; // Original global byte 0x5304A0, not grid state.
    NativeSaveFields game, sling, feeder, caption;
    StompedGrid grid;
    std::vector<NativeSaveFields> marks, flights, effects;
    std::vector<NativeSavedObject> scene, popups;
    std::optional<NativeSaveFields> flash;
    std::optional<NativeSavedEgg> loaded, replacing, held, thrown;
    std::array<std::uint8_t,256> sequence{};
    std::vector<std::uint8_t> embedded;
    StompedLevels levels;
    std::uint32_t nextRoundOffset = 0, restartOffset = 0;
    std::size_t roundIndex = 0;
    static NativeStompedSave parse(const std::vector<std::uint8_t>& bytes);
    std::vector<std::uint8_t> encode() const;
};
// 0x405140 / 0x405590 common prefix. Returns the first mode-specific byte;
// no mode tail or embedded EGG is consumed by this reader.
NativeStompedSave readNativeSaveCommon(const std::vector<std::uint8_t>& bytes,
    const std::string& expectedMode,std::size_t& tailOffset);
// Creates a new file only. Never replaces an existing SAV or DSV.
// Rejects open results: original 2.71 does not restore its Replay button.
void writeNewNativeStomped(const std::filesystem::path& path, const NativeStompedSave& save);
