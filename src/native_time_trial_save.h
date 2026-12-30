#pragma once
#include "native_stomped_save.h"

// Time Trial virtual save/load 0x4126B0 / 0x4126F0. The final three words
// retain native game offsets 584 (broken), 588 (dropped), 592 (max rows).
struct NativeTimeTrialSave {
    NativeStompedSave common;
    static NativeTimeTrialSave parse(const std::vector<std::uint8_t>& bytes);
};
