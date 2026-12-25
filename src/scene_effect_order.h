#pragma once

#include <cstdint>

// Original game+208 list preserves insertion order across different particle types.
struct SceneEffectOrder { std::uint64_t drawOrder = 0; };
