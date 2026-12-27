#pragma once
#include "native_stomped_save.h"
#include <filesystem>

struct SaveGameEntry {
    enum class Source { Native, Port, PortSlot };
    Source source = Source::Native;
    std::string resource, mode, description, error;
    std::optional<Image> thumbnail;
    std::filesystem::path path;
    bool occupied = false;
};
struct SaveGameCatalog {
    std::vector<SaveGameEntry> entries;
    static SaveGameCatalog load(const ImageLoader& resources, const std::filesystem::path& portSave);
    static std::array<SaveGameEntry,8> slots(const std::filesystem::path& portSave);
    static std::filesystem::path slotPath(const std::filesystem::path& portSave, unsigned slot);
    int preferredSelection() const;
};
