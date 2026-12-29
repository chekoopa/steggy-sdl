#include "stomped_snapshot.h"
#include <chrono>
#include <fstream>
#include <iostream>

namespace {
void expect(bool value, const char* message) { if (!value) { throw std::runtime_error(message); } }
struct Directory {
    std::filesystem::path path;
    explicit Directory(const std::filesystem::path& parent)
        : path(parent/("snapshot-test-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())))
        { expect(std::filesystem::create_directory(path),"Could not create snapshot test directory"); }
    ~Directory() { std::error_code error; std::filesystem::remove_all(path,error); }
};
std::vector<std::uint8_t> read(const std::filesystem::path& path)
{
    std::ifstream input(path,std::ios::binary);
    return {std::istreambuf_iterator<char>(input),{}};
}
void write(const std::filesystem::path& path, const std::vector<std::uint8_t>& bytes)
{
    std::ofstream output(path,std::ios::binary); output.write(reinterpret_cast<const char*>(bytes.data()),std::streamsize(bytes.size()));
}
}
int main(int argc, char** argv)
{
    try {
        expect(argc == 2,"Expected build directory"); Directory directory(std::filesystem::u8path(argv[1]));
        const auto path = directory.path/"slot.dsv";
        // Envelope tests have no assets. The SDL scenario separately validates simulation payloads.
        StompedSnapshot snapshot{"default.egg",3,1234567,{0,1,2,255}};
        saveStomped(path,snapshot);
        const auto loaded = readStomped(path);
        expect(loaded.resource == snapshot.resource && loaded.difficulty == 3 && loaded.resourceStamp == 1234567 &&
            loaded.state == snapshot.state,"Portable snapshot envelope did not round-trip");
        for (unsigned version : {1u,2u,3u,4u,5u,6u,7u,8u,9u,10u,11u}) {
            snapshot.stateVersion = version; saveStomped(path,snapshot);
            expect(readStomped(path).stateVersion == version && readStomped(path).state == snapshot.state,
                "Legacy/current envelope version did not round-trip");
        }
        const auto valid = read(path);
        for (unsigned kind = 0; kind < 3; ++kind) {
            auto damaged = valid;
            if (kind == 0) { damaged.resize(10); }
            else if (kind == 1) { damaged[20] ^= 1; }
            else {
                damaged[8] = 12; // Valid integrity stamp, unsupported schema version.
                std::uint64_t stamp = 14695981039346656037ull;
                for (std::size_t i = 0; i < damaged.size()-8; ++i) { stamp = (stamp^damaged[i])*1099511628211ull; }
                for (unsigned i = 0; i < 8; ++i) { damaged[damaged.size()-8+i] = std::uint8_t(stamp>>(i*8)); }
            }
            write(path,damaged); bool failed = false;
            try { readStomped(path); } catch (const std::exception& e) {
                failed = true;
                if (kind == 2) { expect(std::string(e.what()).find("version") != std::string::npos,"Version was not checked after integrity"); }
            }
            expect(failed,"Malformed snapshot envelope was accepted");
        }
        write(path,valid); std::filesystem::create_directory(path.u8string()+".tmp");
        bool failed = false;
        try { snapshot.state.push_back(4); saveStomped(path,snapshot); } catch (const std::exception&) { failed = true; }
        expect(failed && read(path) == valid,"A failed write damaged the previous snapshot");
        snapshot.resource.clear(); failed = false;
        try { saveStomped(path,snapshot); } catch (const std::exception&) { failed = true; }
        expect(failed && read(path) == valid,"Invalid metadata overwrote a valid save");
        std::cout << "Snapshot envelope, versioning, integrity and failed replacement passed\n";
        return 0;
    } catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
}
