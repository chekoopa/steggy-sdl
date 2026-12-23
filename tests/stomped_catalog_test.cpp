#include "stomped_catalog.h"

#include <chrono>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace {
void expect(bool condition, const char* message)
{
    if (!condition) { throw std::runtime_error(message); }
}
void u32(std::vector<std::uint8_t>& bytes, std::uint32_t value)
{
    for (unsigned shift = 0; shift < 32; shift += 8) { bytes.push_back(std::uint8_t(value >> shift)); }
}
std::vector<std::uint8_t> header(std::uint8_t mask)
{
    std::vector<std::uint8_t> bytes;
    u32(bytes, 5);
    for (const auto c : {'T','E','S','T','\0'}) { bytes.push_back(std::uint8_t(c)); }
    for (unsigned i = 0; i < 3; ++i) { u32(bytes, mask & (1u << i) ? i * 9 : 0xffffffffu); }
    if (mask) {
        for (int i = 0; i < 108 * 106; ++i) { u32(bytes, i == 0 ? 0xff112233u : 0x80445566u); }
    }
    return bytes;
}
void testParser()
{
    const auto bytes = header(5);
    const auto set = StompedSet::parse(bytes, "default.egg");
    expect(set.name == "TEST" && set.resource == "default.egg" && set.difficultyMask == 5,
        "EGG header identity or difficulty mask differs");
    expect(set.difficultyEntries == std::array<std::int32_t, 3>{0,-1,18}, "Signed entries differ");
    expect(set.thumbnail.width == 108 && set.thumbnail.height == 106 &&
        set.thumbnail.pixels.front() == 0xff112233u && set.thumbnail.pixels.back() == 0x80445566u,
        "Raw thumbnail dimensions, byte order or alpha differs");
    for (const auto size : {std::size_t(0), std::size_t(3), std::size_t(4), std::size_t(8),
        std::size_t(12), std::size_t(20), bytes.size() - 1}) {
        auto truncated = bytes;
        truncated.resize(size);
        bool rejected = false;
        try { StompedSet::parse(truncated, "bad.egg"); } catch (const std::runtime_error&) { rejected = true; }
        expect(rejected, "Truncated EGG header accepted");
    }
    const auto excluded = StompedSet::parse(header(0), "empty.egg");
    expect(excluded.difficultyMask == 0 && excluded.thumbnail.pixels.empty(),
        "Excluded set unexpectedly requires a thumbnail");
    for (int kind = 0; kind < 3; ++kind) {
        auto invalid = bytes;
        if (kind == 0) { invalid[0] = 1; invalid[1] = 1; } // 257-byte name.
        if (kind == 1) { invalid[8] = 'X'; } // No terminator.
        if (kind == 2) { invalid[9] = 0xfe; invalid[10] = invalid[11] = invalid[12] = 0xff; }
        bool rejected = false;
        try { StompedSet::parse(invalid, "bad.egg"); } catch (const std::runtime_error&) { rejected = true; }
        expect(rejected, "Malformed EGG header accepted");
    }
}

class TestDirectory {
public:
    explicit TestDirectory(const std::filesystem::path& parent)
    {
        path = std::filesystem::absolute(parent) / ("stomped-test-" +
            std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        expect(std::filesystem::create_directory(path), "Cannot create catalog fixtures");
    }
    ~TestDirectory() { std::error_code error; std::filesystem::remove_all(path, error); }
    std::filesystem::path path;
};
void write(const std::filesystem::path& file, const std::vector<std::uint8_t>& bytes)
{
    std::ofstream output(file, std::ios::binary);
    output.write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
    expect(bool(output), "Could not write EGG fixture");
}
void testCatalog(const std::filesystem::path& parent)
{
    TestDirectory directory(parent);
    std::filesystem::create_directory(directory.path / "StOmPeD");
    write(directory.path / "DEFAULT.EGG", header(7));
    write(directory.path / "StOmPeD" / "BETA.EGG", header(4));
    write(directory.path / "StOmPeD" / "alpha.egg", header(1));
    write(directory.path / "StOmPeD" / "empty.egg", header(0));
    write(directory.path / "StOmPeD" / "bad.egg", {0,0});
    write(directory.path / "unrelated.egg", header(7));
    const ImageLoader resources(directory.path);
    const auto catalog = StompedCatalog::load(resources);
    expect(catalog.sets.size() == 3 && catalog.errors.size() == 1, "Catalog includes invalid or unrelated sets");
    expect(catalog.sets[0].resource == "default.egg" && catalog.sets[1].resource == "stomped/alpha.egg" &&
        catalog.sets[2].resource == "stomped/beta.egg", "Catalog order or case normalization differs");
    expect(resources.readPrefix("DEFAULT.EGG", 4).size() == 4, "Prefix read did not obey the limit");
    expect(resources.readPrefix("DEFAULT.EGG", StompedSet::maxHeaderBytes).size() == header(7).size(),
        "Prefix read did not stop at EOF");
    expect(resources.readBinary("DEFAULT.EGG", header(7).size()) == header(7),
        "Complete binary read changed data or rejected the exact limit");
    bool limited = false;
    try { resources.readBinary("DEFAULT.EGG", header(7).size() - 1); }
    catch (const std::exception&) { limited = true; }
    expect(limited, "Complete binary read ignored its size limit");
}
}

int main(int argc, char** argv)
{
    try {
        expect(argc == 2, "Expected a temporary parent directory");
        testParser(); testCatalog(std::filesystem::u8path(argv[1]));
        std::cout << "Stomped header, thumbnail and catalog checks passed\n";
        return 0;
    } catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
}
