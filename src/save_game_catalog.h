#pragma once
#include "native_stomped_save.h"
#include <filesystem>

struct SaveGameEntry {
    enum class Source { Native, Port };
    Source source = Source::Native;
    std::string resource, mode, description, error;
    std::optional<Image> thumbnail;
};
struct SaveGameCatalog {
    std::vector<SaveGameEntry> entries;
    static SaveGameCatalog load(const ImageLoader& resources, const std::filesystem::path& portSave);
    int preferredSelection() const;
};
