#include "high_scores.h"
#include <chrono>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace {
void expect(bool value, const char* message) { if (!value) { throw std::runtime_error(message); } }
struct Directory {
    std::filesystem::path path;
    explicit Directory(const std::filesystem::path& parent)
        : path(parent/("hs-test-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())))
        { expect(std::filesystem::create_directory(path),"Could not create score fixture directory"); }
    ~Directory() { std::error_code error; std::filesystem::remove_all(path,error); }
};
void put(std::vector<std::uint8_t>& bytes, std::size_t offset, std::uint32_t value)
{
    for (unsigned i = 0; i < 4; ++i) { bytes.at(offset+i) = std::uint8_t(value>>(i*8)); }
}
void write(const std::filesystem::path& path, const std::vector<std::uint8_t>& bytes)
{
    std::ofstream out(path,std::ios::binary);
    out.write(reinterpret_cast<const char*>(bytes.data()),std::streamsize(bytes.size()));
    expect(bool(out),"Could not write score fixture");
}
}
int main(int argc, char** argv)
{
    try {
        expect(argc == 2,"Expected build directory");
        Directory directory(std::filesystem::u8path(argv[1]));
        auto defaults = HighScores::load(ImageLoader(directory.path));
        expect(defaults.errors.empty() && defaults.tables[0].entries[0].name == "Tank" &&
            defaults.tables[0].entries[4].name == "Inchy","Missing files did not use native names");
        expect(defaults.tables[0].valueText(0) == "50000" && defaults.tables[0].valueText(4) == "5000" &&
            defaults.tables[1].valueText(0) == "70000" && defaults.tables[2].valueText(0) == "80000" &&
            defaults.tables[3].valueText(0) == "7:00" && defaults.tables[3].valueText(4) == "28:00",
            "Native default scores or negative hundredths differ");
        // An independent raw x86 fixture with non-sorted scores and arbitrary tag words.
        std::vector<std::uint8_t> bytes(140,0x7f);
        for (std::size_t row = 0; row < 5; ++row) {
            put(bytes,row*28,0x80000000u+std::uint32_t(row));
            bytes[row*28+4] = std::uint8_t('A'+row); bytes[row*28+5] = 0;
            put(bytes,row*28+24,12345+std::uint32_t(row));
        }
        put(bytes,24,0x80000000u); // Signed score and tag decoding must be portable.
        const auto parsed = HighScoreTable::parse(HighScoreMode::Stomped,bytes);
        expect(parsed.entries[0].tag == -2147483647-1 && parsed.entries[0].score == -2147483647-1 &&
            parsed.entries[0].name == "A" && parsed.entries[4].name == "E" && parsed.entries[4].score == 12349,
            "Raw record layout, bounded NUL name or row order differs");
        auto times = HighScoreTable::parse(HighScoreMode::TimeTrial,bytes);
        expect(times.valueText(0) == "357913:56","Minimum signed time overflowed");
        times.entries[0].score = -6099; expect(times.valueText(0) == "1:00","Time rounding differs from integer division");
        times.entries[0].score = 5999; expect(times.valueText(0) == "0:59","Positive time compatibility differs");
        for (const auto size : {0,139,141}) {
            bool failed = false;
            try { HighScoreTable::parse(HighScoreMode::Stomped,std::vector<std::uint8_t>(size)); }
            catch (const std::runtime_error&) { failed = true; }
            expect(failed,"Malformed record count was accepted");
        }
        auto malformed = bytes;
        std::fill(malformed.begin()+4,malformed.begin()+24,'X');
        bool failed = false;
        try { HighScoreTable::parse(HighScoreMode::Fossil,malformed); }
        catch (const std::runtime_error&) { failed = true; }
        expect(failed,"Unterminated fixed-width name was accepted");
        write(directory.path/"STOMPED.HS",bytes);
        write(directory.path/"FOSSIL.HS",malformed);
        const ImageLoader resources(directory.path);
        const auto loaded = HighScores::load(resources);
        expect(loaded.errors.size() == 1 && loaded.errors.front().find("fossil.hs") != std::string::npos &&
            loaded.tables[0].entries[4].name == "E" && loaded.tables[2].entries[0].name == "Tank" &&
            loaded.tables[1].valueText(0) == "70000","One bad file discarded valid tables or case-insensitive lookup failed");
        expect(resources.readBinary("stomped.hs",140) == bytes && resources.readBinary("fossil.hs",140) == malformed,
            "Viewing high scores changed the source files");
        std::cout << "Native high score records, defaults, time formatting and isolated fallback passed\n";
        return 0;
    } catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
