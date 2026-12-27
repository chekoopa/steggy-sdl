#include "stomped_levels.h"

#include <cstring>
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
void f32(std::vector<std::uint8_t>& bytes, float value)
{
    std::uint32_t bits;
    std::memcpy(&bits, &value, 4);
    u32(bytes, bits);
}
void text(std::vector<std::uint8_t>& bytes, const std::string& value)
{
    u32(bytes, std::uint32_t(value.size() + 1));
    bytes.insert(bytes.end(), value.begin(), value.end());
    bytes.push_back(0);
}
struct Fixture {
    std::vector<std::uint8_t> bytes;
    std::size_t body, origin, attachment;
};
Fixture fixture()
{
    Fixture result;
    auto& bytes = result.bytes;
    text(bytes, "TEST");
    u32(bytes, 0); u32(bytes, 1); u32(bytes, 2);
    for (unsigned i = 0; i < 108 * 106; ++i) { u32(bytes, 0xff102030u); }
    result.body = bytes.size();
    for (unsigned round = 0; round < 3; ++round) {
        bytes.push_back(1);
        u32(bytes, 304); u32(bytes, std::uint32_t(-32)); u32(bytes, 10);
        f32(bytes, 0.5f);
        text(bytes, "Round " + std::to_string(round));
        for (unsigned i = 0; i < 512; ++i) { bytes.push_back(std::uint8_t(i)); }
        if (round == 0) { result.origin = bytes.size(); }
        f32(bytes, 25.0f + round);
        for (unsigned i = 0; i < 1500; ++i) { u32(bytes, i == 304 ? 0x00000802u : 0); }
        f32(bytes, 4.0f);
        for (unsigned i = 0; i < 43; ++i) { bytes.push_back(std::uint8_t(i + 10)); }
        if (round == 0) { result.attachment = bytes.size(); }
        u32(bytes, 3); u32(bytes, 4);
        u32(bytes, 0xffffffffu); u32(bytes, 0xffffffffu);
    }
    bytes.push_back(0);
    return result;
}
template<class Operation> void rejected(Operation operation, const char* message)
{
    try { operation(); } catch (const std::exception&) { return; }
    throw std::runtime_error(message);
}
void testParser()
{
    const auto source = fixture();
    const auto levels = StompedLevels::parse(source.bytes, "test.egg");
    expect(levels.header.bodyOffset == source.body && levels.rounds.size() == 3, "EGG round boundaries differ");
    expect(levels.rounds[0].gridFileOffset == source.origin,"EGG grid-body offset differs from the native reload position");
    for (int difficulty = 1; difficulty <= 3; ++difficulty) {
        const auto index = levels.startingRound(difficulty);
        expect(index == std::size_t(difficulty - 1) && levels.rounds[index].title == "Round " + std::to_string(index),
            "Difficulty does not select its indexed record");
    }
    const auto& round = levels.rounds[0];
    expect(round.targetWidth == 304 && round.horizontalOffset == -32 && round.intervalParameter == 10 &&
        round.parameter == 0.5f, "Round scalar decoding differs");
    expect(round.eggSequence[255] == 255 && round.extraSequence[3] == 3, "Egg sequences differ");
    expect(round.grid.originY == 25 && round.grid.lastRow == 4 && round.grid.cell(3,4) == 0x00000802u &&
        round.grid.cell(4,3) == 0, "Grid order, cell flags or floats differ");
    expect(round.grid.serializedTail[42] == 52 && round.grid.attachments.size() == 1 &&
        round.grid.attachments[0].column == 3 && round.grid.attachments[0].row == 4,
        "Serialized tail or attachment list differs");
    rejected([&] { levels.startingRound(0); }, "Invalid difficulty accepted");
    rejected([&] { round.grid.cell(15,0); }, "Invalid grid column accepted");
    for (const auto size : {source.body, source.body + 1, source.origin + 200, source.attachment + 3,
        source.bytes.size() - 1}) {
        auto bytes = source.bytes; bytes.resize(size);
        rejected([&] { StompedLevels::parse(bytes, "short.egg"); }, "Truncated EGG body accepted");
    }
    for (unsigned error = 0; error < 5; ++error) {
        auto bytes = source.bytes;
        if (error == 0) { bytes[source.body] = 2; }
        if (error == 1) { bytes[source.attachment] = 15; }
        if (error == 2) { bytes[9] = 99; } // First difficulty index.
        if (error == 3) { bytes.push_back(1); }
        if (error == 4) {
            bytes[source.origin] = 0; bytes[source.origin+1] = 0;
            bytes[source.origin+2] = 0xc0; bytes[source.origin+3] = 0x7f; // NaN.
        }
        rejected([&] { StompedLevels::parse(bytes, "bad.egg"); }, "Malformed EGG body accepted");
    }
}
void testOriginal(const std::filesystem::path& data)
{
    const ImageLoader resources(data);
    const auto levels = StompedLevels::load(resources, "default.egg");
    expect(levels.rounds.size() == 30 && levels.header.bodyOffset == 45816, "DEFAULT.EGG boundary/count differs");
    const std::array<const char*, 3> titles{{"Easy as pie", "Pretty easy!", "Not so Easy"}};
    const std::array<unsigned, 3> counts{{10,27,40}};
    for (int difficulty = 1; difficulty <= 3; ++difficulty) {
        const auto index = levels.startingRound(difficulty);
        expect(index == std::size_t((difficulty - 1) * 9), "DEFAULT.EGG difficulty index differs");
        const auto& round = levels.rounds[index];
        expect(round.title == titles[std::size_t(difficulty - 1)], "DEFAULT.EGG round title differs");
        unsigned eggs = 0;
        for (const auto cell : round.grid.cells) { if ((cell & 255) != 0) { ++eggs; } }
        expect(eggs == counts[std::size_t(difficulty - 1)], "DEFAULT.EGG starting egg count differs");
    }
    std::cout << "DEFAULT.EGG: 30 rounds, start indices 0/9/18 verified\n";
}
}
int main(int argc, char** argv)
{
    try {
        expect(argc == 1 || argc == 2, "Expected optional original data directory");
        testParser();
        if (argc == 2) { testOriginal(std::filesystem::u8path(argv[1])); }
        std::cout << "Stomped record and grid checks passed\n";
        return 0;
    } catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
}
