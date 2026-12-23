#pragma once

#include "image_loader.h"

#include <array>

struct StompedSet {
    static constexpr std::size_t maxHeaderBytes = 4 + 256 + 12 + 108 * 106 * 4;
    std::string resource, name;
    std::array<std::int32_t, 3> difficultyEntries{};
    std::uint8_t difficultyMask = 0;
    Image thumbnail;
    std::size_t bodyOffset = 0;
    static StompedSet parse(const std::vector<std::uint8_t>& bytes, std::string resource);
};

struct StompedCatalog {
    std::vector<StompedSet> sets;
    std::vector<std::string> errors;
    static StompedCatalog load(const ImageLoader& resources);
};
