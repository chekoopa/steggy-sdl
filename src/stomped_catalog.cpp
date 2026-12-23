#include "stomped_catalog.h"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace {
class Reader {
public:
    explicit Reader(const std::vector<std::uint8_t>& bytes) : bytes_(bytes) {}
    std::uint32_t u32()
    {
        require(4);
        std::uint32_t value = 0;
        for (unsigned shift = 0; shift < 32; shift += 8) { value |= std::uint32_t(bytes_[position_++]) << shift; }
        return value;
    }
    std::int32_t i32()
    {
        const auto value = u32();
        return static_cast<std::int32_t>(value <= 0x7fffffffu ? std::int64_t(value) :
            std::int64_t(value) - 0x100000000ll);
    }
    std::string name()
    {
        const auto length = u32();
        if (length == 0 || length > 256) { throw std::runtime_error("Invalid EGG name length"); }
        require(length);
        const auto first = bytes_.begin() + position_;
        const auto end = first + length;
        const auto zero = std::find(first, end, 0);
        if (zero == end) { throw std::runtime_error("EGG name is not NUL terminated"); }
        position_ += length;
        return std::string(first, zero);
    }
private:
    void require(std::size_t size) const
    {
        if (size > bytes_.size() - position_) { throw std::runtime_error("Truncated EGG header"); }
    }
    const std::vector<std::uint8_t>& bytes_;
    std::size_t position_ = 0;
};
}

StompedSet StompedSet::parse(const std::vector<std::uint8_t>& bytes, std::string resource)
{
    Reader reader(bytes);
    StompedSet result;
    result.resource = std::move(resource);
    result.name = reader.name();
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
