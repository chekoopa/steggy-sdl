#pragma once
#include "native_stomped_save.h"

// Member offsets are relative to the Museum, its close button, and its Rex
// controller respectively. No serialized value is interpreted as a pointer.
struct NativeFossilMuseumSave {
    NativeSaveFields fields,closeButton;
    std::optional<NativeSaveFields> rex;
};

// Fossil virtual Save 0x408330 / Load 0x40AAE0. The native writer repeats
// game +616/+700: firstCounters retains the first wire pair, while common.game
// contains the final pair, matching native Load's last-write-wins behavior.
struct NativeFossilSave {
    NativeStompedSave common;
    NativeSaveFields kroney;
    std::array<std::uint32_t,2> firstCounters{};
    std::optional<NativeFossilMuseumSave> museum;
    static NativeFossilSave parse(const std::vector<std::uint8_t>& bytes);
};
