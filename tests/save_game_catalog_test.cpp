#include "save_game_catalog.h"
#include "stomped_snapshot.h"
#include "time_trial_snapshot.h"
#include "port_save.h"
#include <chrono>
#include <fstream>
#include <iostream>

namespace {
void expect(bool value, const char* message) { if (!value) { throw std::runtime_error(message); } }
struct Directory {
    std::filesystem::path path;
    explicit Directory(const std::filesystem::path& parent)
        : path(parent/("save-catalog-test-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())))
        { expect(std::filesystem::create_directory(path),"Could not create test directory"); }
    ~Directory() { std::error_code e; std::filesystem::remove_all(path,e); }
};
std::vector<std::uint8_t> header(const std::string& mode, const std::string& description)
{
    std::vector<std::uint8_t> bytes(NativeSaveHeader::byteSize,0);
    std::copy(mode.begin(),mode.end(),bytes.begin()); std::copy(description.begin(),description.end(),bytes.begin()+20);
    bytes[40] = 0x33; bytes[41] = 0x22; bytes[42] = 0x11; bytes[43] = 0x01;
    return bytes;
}
void write(const std::filesystem::path& path, const std::vector<std::uint8_t>& bytes)
{
    std::ofstream out(path,std::ios::binary); out.write(reinterpret_cast<const char*>(bytes.data()),std::streamsize(bytes.size()));
    expect(bool(out),"Fixture write failed");
}
}
int main(int argc, char** argv)
{
    try {
        expect(argc == 2,"Expected build directory"); Directory directory(std::filesystem::u8path(argv[1]));
        const auto port = directory.path/"quick.dsv";
        expect(SaveGameCatalog::load(ImageLoader(directory.path),port).entries.empty(),"Missing saves are listed");
        write(directory.path/"SLOT0.SAV",header("Time Trial","First"));
        write(directory.path/"slot2.sav",header("Stomped Puzzle","Second"));
        write(directory.path/"SLOT4.SAV",{1,2,3});
        write(directory.path/"SLOT8.SAV",header("Fossil Puzzle","Ignored"));
        std::filesystem::create_directory(directory.path/"nested");
        write(directory.path/"nested"/"SLOT1.SAV",header("Stomped Puzzle","Ignored"));
        const ImageLoader resources(directory.path);
        auto catalog = SaveGameCatalog::load(resources,port);
        expect(catalog.entries.size() == 3 && catalog.preferredSelection() == -1,"Slot gaps, path filtering or preference differ");
        expect(catalog.entries[0].resource == "slot0.sav" && catalog.entries[1].resource == "slot2.sav" &&
            catalog.entries[2].resource == "slot4.sav","Compacting slots lost original file numbers");
        expect(catalog.entries[0].mode == "Time Trial" && catalog.entries[0].description == "First" &&
            catalog.entries[0].thumbnail->pixels[0] == 0x01112233u,"Generic header or numeric ARGB decode differs");
        expect(!catalog.entries[2].error.empty() && !catalog.entries[2].thumbnail,"Truncated header has a fake thumbnail");
        write(directory.path/"SLOT0.SAV",header("Unknown mode","Changed"));
        catalog = SaveGameCatalog::load(resources,port);
        expect(catalog.entries[0].description == "Changed" && catalog.entries[0].mode == "Unknown mode","Headers are stale or unknown modes cannot be listed");
        write(port,{0}); // List the F5 file without interpreting its simulation payload.
        catalog = SaveGameCatalog::load(resources,port);
        expect(catalog.entries.size() == 4 && catalog.preferredSelection() == 3 &&
            catalog.entries[3].source == SaveGameEntry::Source::Port,"Independent port save is missing or replaces an original slot");
        for (unsigned i = 0; i < 8; ++i) {
            const auto name = i == 2 ? "slot2.sav" : "SLOT"+std::to_string(i)+".SAV";
            write(directory.path/name,header("Stomped Puzzle","Full"));
        }
        catalog = SaveGameCatalog::load(ImageLoader(directory.path),port);
        expect(catalog.entries.size() == 9 && catalog.preferredSelection() == 8,"Eight native saves plus F5 do not fit");
        StompedSnapshot slot{"default.egg",1,42,{1,2,3},11,{}, {}};
        slot.description = "Checkpoint"; slot.thumbnail = Image{60,60,std::vector<std::uint32_t>(3600,0xff123456)};
        for (unsigned i = 0; i < 8; ++i) { saveStomped(SaveGameCatalog::slotPath(port,i),slot); }
        catalog = SaveGameCatalog::load(ImageLoader(directory.path),port);
        expect(catalog.entries.size() == 17 && catalog.preferredSelection() == 16 &&
            catalog.entries[8].source == SaveGameEntry::Source::PortSlot && catalog.entries[8].description == "Checkpoint" &&
            catalog.entries[8].thumbnail->pixels[0] == 0xff123456,"Port slots lost their metadata or replaced originals/F5");
        write(SaveGameCatalog::slotPath(port,4),{0});
        const auto slots = SaveGameCatalog::slots(port);
        expect(slots[4].occupied && !slots[4].error.empty() && slots[7].description == "Checkpoint",
            "Corrupt port slot hid an occupied slot or damaged its neighbors");
        TimeTrialRuntime timeTrial(2,12345);auto actor=std::make_shared<ComboAnnouncements>();actor->enableBlink();actor->show(100);
        auto timeSnapshot=captureTimeTrial(timeTrial,actor,42);timeSnapshot.description="Timed checkpoint";
        timeSnapshot.thumbnail=Image{60,60,std::vector<std::uint32_t>(3600,0xff556677)};
        const auto timedSlot=SaveGameCatalog::slotPath(port,4);saveTimeTrial(timedSlot,timeSnapshot);saveTimeTrial(port,timeSnapshot);
        const auto mixedSlots=SaveGameCatalog::slots(port);catalog=SaveGameCatalog::load(resources,port);
        expect(readPortSaveMode(timedSlot)==PortSaveMode::TimeTrial && readPortSaveMode(SaveGameCatalog::slotPath(port,0))==PortSaveMode::Stomped &&
            mixedSlots[4].mode=="Time Trial" && mixedSlots[4].description=="Timed checkpoint" && mixedSlots[4].thumbnail->pixels[0]==0xff556677 &&
            mixedSlots[0].mode=="Stomped Puzzle" && mixedSlots[0].description=="Checkpoint" && catalog.entries.back().mode=="Time Trial",
            "Mixed-mode port slots or quicksave were routed to the wrong codec");
        auto invalid = header("Stomped Puzzle","Test"); std::fill_n(invalid.begin(),20,'X');
        bool failed = false;
        try { NativeSaveHeader::parse(invalid); } catch (const std::exception&) { failed = true; }
        expect(failed,"Unterminated fixed header string accepted");
        invalid = header("Stomped Puzzle","Test"); invalid.pop_back(); failed = false;
        try { NativeSaveHeader::parse(invalid); } catch (const std::exception&) { failed = true; }
        expect(failed,"Truncated thumbnail accepted");
        std::cout << "Save catalog headers, slots, refresh, corruption and port entry passed\n";
        return 0;
    } catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
