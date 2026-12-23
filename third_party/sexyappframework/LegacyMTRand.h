#pragma once

#include <array>
#include <cstdint>

namespace Sexy {
// MTRand subset with the older seed recurrence found in Dynomite's EXE.
class LegacyMTRand {
public:
    explicit LegacyMTRand(std::uint32_t seed);
    std::uint32_t Next();
private:
    std::array<std::uint32_t,624> state_{};
    unsigned index_ = 624;
};
}
