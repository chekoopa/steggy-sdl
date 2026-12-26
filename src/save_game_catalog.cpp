#include "save_game_catalog.h"
#include <algorithm>

SaveGameCatalog SaveGameCatalog::load(const ImageLoader& resources, const std::filesystem::path& portSave)
{
    SaveGameCatalog result;
    const auto names = resources.namesWithExtension(".sav");
    // As in 0x424A20, compact occupied original slots, retaining their file names.
    for (unsigned slot = 0; slot < 8; ++slot) {
        const auto name = "slot"+std::to_string(slot)+".sav";
        if (std::find(names.begin(),names.end(),name) == names.end()) { continue; }
        SaveGameEntry entry; entry.resource = name;
        try {
            auto header = NativeSaveHeader::parse(resources.readPrefix(name,NativeSaveHeader::byteSize));
            entry.mode = std::move(header.mode); entry.description = std::move(header.description);
            entry.thumbnail = std::move(header.thumbnail);
        } catch (const std::exception& e) {
            entry.mode = "Unreadable save"; entry.error = e.what();
        }
        result.entries.push_back(std::move(entry));
    }
    // The port's independent F5 file is a ninth possible entry, never a SAV replacement.
    std::error_code error;
    if (!portSave.empty() && (std::filesystem::exists(portSave,error) || error)) {
        SaveGameEntry entry; entry.source = SaveGameEntry::Source::Port;
        entry.resource = "F5"; entry.mode = "Stomped Puzzle"; entry.description = "Port save (F5)";
        result.entries.push_back(std::move(entry));
    }
    return result;
}
int SaveGameCatalog::preferredSelection() const
{
    for (std::size_t i = 0; i < entries.size(); ++i) {
        if (entries[i].source == SaveGameEntry::Source::Port) { return int(i); }
    }
    return -1;
}
