#include "stomped_catalog.h"
#include "binary_reader.h"

#include <algorithm>
#include <stdexcept>
#include <utility>

StompedSet StompedSet::parse(const std::vector<std::uint8_t>& bytes, std::string resource)
{
    BinaryReader reader(bytes);
    StompedSet result;
    result.resource = std::move(resource);
    result.name = reader.nulString(256);
    for (unsigned i = 0; i < result.difficultyEntries.size(); ++i) {
        const auto entry = reader.i32();
        if (entry < -1) { throw std::runtime_error("Invalid EGG difficulty entry"); }
        result.difficultyEntries[i] = entry;
        if (entry != -1) { result.difficultyMask |= std::uint8_t(1u << i); }
    }
    // The EXE discards an all-absent set before reading its thumbnail.
    if (!result.difficultyMask) { return result; }
    result.thumbnail.width = 108;
    result.thumbnail.height = 106;
    result.thumbnail.pixels.resize(108 * 106);
    for (auto& pixel : result.thumbnail.pixels) { pixel = reader.u32(); }
    result.bodyOffset = reader.position();
    return result;
}

StompedCatalog StompedCatalog::load(const ImageLoader& resources)
{
    auto names = resources.namesWithExtension(".egg");
    std::stable_sort(names.begin(), names.end(), [](const auto& left, const auto& right) {
        return left == "default.egg" && right != "default.egg";
    });
    StompedCatalog result;
    for (const auto& name : names) {
        const auto path = std::filesystem::u8path(name);
        if (name != "default.egg" && path.parent_path().generic_u8string() != "stomped") { continue; }
        try {
            auto set = StompedSet::parse(resources.readPrefix(name, StompedSet::maxHeaderBytes), name);
            if (set.difficultyMask) { result.sets.push_back(std::move(set)); }
        } catch (const std::exception& error) {
            result.errors.push_back(name + ": " + error.what());
        }
    }
    return result;
}
