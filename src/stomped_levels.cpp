#include "stomped_levels.h"
#include "binary_reader.h"

#include <stdexcept>
#include <utility>

std::uint32_t StompedGrid::cell(int column, int row) const
{
    if (column < 0 || column >= columns || row < 0 || row >= rows) {
        throw std::out_of_range("Egg cell position is outside the grid");
    }
    return cells[std::size_t(column * rows + row)];
}

std::uint32_t StompedGrid::eggTypeLimit() const
{
    std::uint32_t value = 0;
    for (unsigned i = 0; i < 4; ++i) { value |= std::uint32_t(serializedTail[8+i]) << (8*i); }
    return value;
}
void StompedGrid::setEggTypeLimit(std::uint32_t value)
{
    for (unsigned i = 0; i < 4; ++i) { serializedTail[8+i] = std::uint8_t(value >> (8*i)); }
}

StompedLevels StompedLevels::parse(const std::vector<std::uint8_t>& bytes, const std::string& resource)
{
    StompedLevels result;
    try {
        result.header = StompedSet::parse(bytes, resource);
        if (!result.header.difficultyMask) { throw std::runtime_error("No available Stomped difficulties"); }
        BinaryReader reader(bytes, result.header.bodyOffset);
        while (true) {
            const auto offset = reader.position();
            const auto marker = reader.u8();
            if (marker == 0) { break; }
            if (marker != 1) { throw std::runtime_error("Invalid EGG round marker at " + std::to_string(offset)); }
            StompedRound round;
            round.fileOffset = offset;
            round.targetWidth = reader.i32();
            round.horizontalOffset = reader.i32();
            round.intervalParameter = reader.i32();
            round.parameter = reader.f32();
            round.title = reader.nulString(256);
            round.eggSequence = reader.bytes<256>();
            round.extraSequence = reader.bytes<256>();
            round.gridFileOffset = reader.position();
            round.grid.originY = reader.f32();
            for (auto& cell : round.grid.cells) { cell = reader.u32(); }
            round.grid.lastRow = reader.f32();
            if (round.grid.lastRow < -1 || round.grid.lastRow >= StompedGrid::rows) {
                throw std::runtime_error("EGG last-row value is outside the grid");
            }
            round.grid.serializedTail = reader.bytes<43>();
            while (true) {
                const int column = reader.i32(), row = reader.i32();
                if (column == -1 && row == -1) { break; }
                if (column < 0 || column >= StompedGrid::columns || row < 0 || row >= StompedGrid::rows ||
                    round.grid.attachments.size() >= round.grid.cells.size()) {
                    throw std::runtime_error("Invalid EGG attachment list");
                }
                round.grid.attachments.push_back({column, row});
            }
            result.rounds.push_back(std::move(round));
        }
        if (reader.remaining() != 0) { throw std::runtime_error("Trailing data after EGG end marker"); }
        for (const auto index : result.header.difficultyEntries) {
            if (index >= 0 && std::uint64_t(index) >= result.rounds.size()) {
                throw std::runtime_error("EGG difficulty points outside the round list");
            }
        }
    } catch (const std::exception& error) {
        throw std::runtime_error(resource + ": " + error.what());
    }
    return result;
}

StompedLevels StompedLevels::load(const ImageLoader& resources, const std::string& resource)
{
    return parse(resources.readBinary(resource, 32 * 1024 * 1024), resource);
}

std::size_t StompedLevels::startingRound(int difficulty) const
{
    if (difficulty < 1 || difficulty > 3 || header.difficultyEntries[std::size_t(difficulty - 1)] < 0) {
        throw std::runtime_error("Requested Stomped difficulty is unavailable");
    }
    return std::size_t(header.difficultyEntries[std::size_t(difficulty - 1)]);
}
