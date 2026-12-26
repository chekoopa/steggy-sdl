#include "high_scores.h"
#include "binary_reader.h"
#include <algorithm>
#include <cstdlib>
#include <stdexcept>

HighScoreTable HighScoreTable::defaults(HighScoreMode mode)
{
    const std::array<const char*,5> names{"Tank","Steggy","Kroney","Whirley","Inchy"};
    // 0x422410: these are defaults for missing files, not gameplay results.
    const std::array<std::array<std::int32_t,5>,4> scores{{
        {50000,25000,10000,8000,5000}, {70000,55000,30000,20000,10000},
        {80000,50000,45000,20000,15000}, {-42000,-60000,-72000,-120000,-168000}}};
    HighScoreTable result{mode,{}};
    for (std::size_t i = 0; i < names.size(); ++i) { result.entries[i] = {-1,names[i],scores.at(std::size_t(mode))[i]}; }
    return result;
}
HighScoreTable HighScoreTable::parse(HighScoreMode mode, const std::vector<std::uint8_t>& bytes)
{
    // Five raw 28-byte x86 records: i32 tag, char name[20], i32 score.
    if (bytes.size() != 140) { throw std::runtime_error("High score file must contain exactly five 28-byte records"); }
    BinaryReader reader(bytes);
    HighScoreTable result{mode,{}};
    for (auto& entry : result.entries) {
        entry.tag = reader.i32();
        const auto name = reader.bytes<20>();
        const auto end = std::find(name.begin(),name.end(),0);
        if (end == name.end()) { throw std::runtime_error("High score name is not NUL terminated"); }
        entry.name.assign(name.begin(),end);
        entry.score = reader.i32();
    }
    return result;
}
std::string HighScoreTable::valueText(std::size_t row) const
{
    const auto value = entries.at(row).score;
    if (mode != HighScoreMode::TimeTrial) { return std::to_string(value); }
    // 0x422900 divides before taking abs, discarding hundredths.
    const auto seconds = std::abs(std::int64_t(value)/100);
    return std::to_string(seconds/60)+":"+(seconds%60 < 10 ? "0" : "")+std::to_string(seconds%60);
}
HighScores HighScores::load(const ImageLoader& resources)
{
    HighScores result{{HighScoreTable::defaults(HighScoreMode::Stomped),HighScoreTable::defaults(HighScoreMode::Endless),
        HighScoreTable::defaults(HighScoreMode::Fossil),HighScoreTable::defaults(HighScoreMode::TimeTrial)},{}};
    const auto files = resources.namesWithExtension(".hs");
    const std::array<const char*,4> names{"stomped.hs","endless.hs","fossil.hs","timetrial.hs"};
    for (std::size_t i = 0; i < names.size(); ++i) {
        if (std::find(files.begin(),files.end(),names[i]) == files.end()) { continue; }
        try { result.tables[i] = HighScoreTable::parse(HighScoreMode(i),resources.readBinary(names[i],140)); }
        catch (const std::exception& e) { result.errors.push_back(std::string(names[i])+": "+e.what()); }
    }
    return result;
}
