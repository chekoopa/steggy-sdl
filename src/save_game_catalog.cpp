#include "save_game_catalog.h"
#include "stomped_snapshot.h"
#include "time_trial_snapshot.h"
#include "endless_snapshot.h"
#include "fossil_snapshot.h"
#include "port_save.h"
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
    for (auto& entry : slots(portSave)) { if (entry.occupied) { result.entries.push_back(std::move(entry)); } }
    // The independent F5 file remains available alongside numbered port slots.
    std::error_code error;
    if (!portSave.empty() && (std::filesystem::exists(portSave,error) || error)) {
        SaveGameEntry entry; entry.source = SaveGameEntry::Source::Port;
        entry.resource = "F5"; entry.mode = "Stomped Puzzle"; entry.description = "Port save (F5)";
        try {
            if(readPortSaveMode(portSave)==PortSaveMode::TimeTrial) { entry.mode="Time Trial"; }
            else if(readPortSaveMode(portSave)==PortSaveMode::Endless) { entry.mode="Endless Puzzle"; }
            else if(readPortSaveMode(portSave)==PortSaveMode::Fossil) { entry.mode="Fossil Puzzle"; }
        } catch(const std::exception& e) { entry.mode="Unreadable save";entry.error=e.what(); }
        result.entries.push_back(std::move(entry));
    }
    return result;
}
std::filesystem::path SaveGameCatalog::slotPath(const std::filesystem::path& portSave, unsigned slot)
{
    if (portSave.empty() || slot >= 8) { throw std::runtime_error("Invalid port save slot"); }
    return portSave.parent_path()/("slot"+std::to_string(slot)+".dsv");
}
std::array<SaveGameEntry,8> SaveGameCatalog::slots(const std::filesystem::path& portSave)
{
    std::array<SaveGameEntry,8> result;
    for (unsigned slot = 0; slot < result.size(); ++slot) {
        auto& entry = result[slot]; entry.source = SaveGameEntry::Source::PortSlot;
        entry.resource = "Slot "+std::to_string(slot+1); entry.mode = "Stomped Puzzle";
        if (portSave.empty()) { continue; }
        entry.path = slotPath(portSave,slot);
        std::error_code error; entry.occupied = std::filesystem::exists(entry.path,error) || error;
        if (!entry.occupied) { continue; }
        try {
            if(readPortSaveMode(entry.path)==PortSaveMode::Fossil) {
                auto snapshot=readFossil(entry.path);entry.mode="Fossil Puzzle";
                entry.description=std::move(snapshot.description);entry.thumbnail=std::move(snapshot.thumbnail);
            } else if(readPortSaveMode(entry.path)==PortSaveMode::Endless) {
                auto snapshot=readEndless(entry.path);entry.mode="Endless Puzzle";
                entry.description=std::move(snapshot.description);entry.thumbnail=std::move(snapshot.thumbnail);
            } else if(readPortSaveMode(entry.path)==PortSaveMode::TimeTrial) {
                auto snapshot=readTimeTrial(entry.path);entry.mode="Time Trial";
                entry.description=std::move(snapshot.description);entry.thumbnail=std::move(snapshot.thumbnail);
            } else {
                auto snapshot = readStomped(entry.path);
                entry.description = std::move(snapshot.description); entry.thumbnail = std::move(snapshot.thumbnail);
            }
        } catch (const std::exception& e) { entry.mode = "Unreadable save"; entry.error = e.what(); }
    }
    return result;
}
int SaveGameCatalog::preferredSelection() const
{
    for (std::size_t i = 0; i < entries.size(); ++i) {
        if (entries[i].source == SaveGameEntry::Source::Port) { return int(i); }
    }
    for (std::size_t i = 0; i < entries.size(); ++i) {
        if (entries[i].source == SaveGameEntry::Source::PortSlot) { return int(i); }
    }
    return -1;
}
