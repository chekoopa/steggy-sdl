#pragma once
#include "native_stomped_save.h"

// Endless virtual save/load 0x40D0C0 / 0x40D160. Common game offsets
// 620 (impulse),624 (Whirleys shot),612 (speed rank) precede these objects.
// Member offsets in each NativeSaveFields belong to that native object.
struct NativeEndlessSave {
    NativeStompedSave common;
    NativeSaveFields kroney,descent;
    std::vector<NativeSaveFields> whirleys;
    static NativeEndlessSave parse(const std::vector<std::uint8_t>& bytes);
};
