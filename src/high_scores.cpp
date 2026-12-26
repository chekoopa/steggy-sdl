#include "high_scores.h"
#include "binary_reader.h"
#include <algorithm>
#include <cstdlib>
#include <fstream>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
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
HighScores HighScores::load(const ImageLoader& resources, const std::filesystem::path& directory)
{
    HighScores result{{HighScoreTable::defaults(HighScoreMode::Stomped),HighScoreTable::defaults(HighScoreMode::Endless),
        HighScoreTable::defaults(HighScoreMode::Fossil),HighScoreTable::defaults(HighScoreMode::TimeTrial)},{}};
    const auto files = resources.namesWithExtension(".hs");
    const std::array<const char*,4> names{"stomped.hs","endless.hs","fossil.hs","timetrial.hs"};
    for (std::size_t i = 0; i < names.size(); ++i) {
        std::error_code statusError;
        const bool saved = !directory.empty() && std::filesystem::exists(directory/names[i],statusError);
        if (statusError) { result.errors.push_back(std::string("Saved ")+names[i]+": "+statusError.message()); }
        if (saved) {
            try {
                std::ifstream input(directory/names[i],std::ios::binary);
                std::vector<std::uint8_t> bytes(140);
                if (!input.read(reinterpret_cast<char*>(bytes.data()),140) || input.peek() != std::char_traits<char>::eof()) {
                    throw std::runtime_error("Invalid saved table size or read failure");
                }
                result.tables[i] = HighScoreTable::parse(HighScoreMode(i),bytes); continue;
            } catch (const std::exception& e) { result.errors.push_back(std::string("Saved ")+names[i]+": "+e.what()); }
        }
        if (std::find(files.begin(),files.end(),names[i]) == files.end()) { continue; }
        try { result.tables[i] = HighScoreTable::parse(HighScoreMode(i),resources.readBinary(names[i],140)); }
        catch (const std::exception& e) { result.errors.push_back(std::string(names[i])+": "+e.what()); }
    }
    return result;
}

bool HighScoreTable::qualifies(std::int32_t score, std::int32_t tag) const
{
    // 0x4226D0: an existing session is compared against its own best result first.
    for (const auto& entry : entries) { if (entry.tag == tag) { return score > entry.score; } }
    return std::any_of(entries.begin(),entries.end(),[&](const auto& entry) { return score > entry.score; });
}
bool HighScoreTable::insert(HighScoreEntry entry)
{
    if (!qualifies(entry.score,entry.tag)) { return false; }
    auto updated = entries;
    auto old = std::find_if(updated.begin(),updated.end(),[&](const auto& value) { return value.tag == entry.tag; });
    if (old != updated.end()) { std::move(old+1,updated.end(),old); updated.back() = {-1,"",0}; }
    const auto position = std::find_if(updated.begin(),updated.end(),[&](const auto& value) { return entry.score > value.score; });
    if (position == updated.end()) { return false; }
    std::move_backward(position,updated.end()-1,updated.end());
    // 0x422840 copies at most 15 name bytes, despite the 20-byte on-disk field.
    entry.name.resize(std::min({entry.name.size(),std::size_t(15),entry.name.find('\0')}));
    *position = std::move(entry); entries = std::move(updated); return true;
}
std::vector<std::uint8_t> HighScoreTable::serialize() const
{
    std::vector<std::uint8_t> bytes(140,0);
    const auto put = [&](std::size_t offset, std::uint32_t value) {
        for (unsigned i = 0; i < 4; ++i) { bytes[offset+i] = std::uint8_t(value>>(i*8)); }
    };
    for (std::size_t row = 0; row < entries.size(); ++row) {
        const auto& entry = entries[row];
        if (entry.name.size() > 19 || entry.name.find('\0') != std::string::npos) { throw std::invalid_argument("Invalid high score name"); }
        put(row*28,std::uint32_t(entry.tag)); put(row*28+24,std::uint32_t(entry.score));
        std::copy(entry.name.begin(),entry.name.end(),bytes.begin()+row*28+4);
    }
    return bytes;
}
namespace {
void replaceFile(const std::filesystem::path& path, const std::vector<std::uint8_t>& bytes)
{
    auto temporary = path; temporary += ".tmp";
    try {
        {
            std::ofstream output(temporary,std::ios::binary|std::ios::trunc);
            output.write(reinterpret_cast<const char*>(bytes.data()),std::streamsize(bytes.size())); output.close();
            if (!output) { throw std::runtime_error("Could not write high score file"); }
        }
#ifdef _WIN32
        if (!MoveFileExW(temporary.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)) {
            throw std::runtime_error("Could not replace high score file (Windows error "+std::to_string(GetLastError())+")");
        }
#else
        std::filesystem::rename(temporary,path);
#endif
    } catch (...) { std::error_code error; std::filesystem::remove(temporary,error); throw; }
}
}
void saveHighScoreTable(const std::filesystem::path& directory, const HighScoreTable& table)
{
    if (directory.empty()) { throw std::runtime_error("High score save directory is not configured"); }
    const auto bytes = table.serialize();
    const std::array<const char*,4> names{"stomped.hs","endless.hs","fossil.hs","timetrial.hs"};
    std::filesystem::create_directories(directory);
    replaceFile(directory/names.at(std::size_t(table.mode)),bytes);
}
std::string loadLastScoreName(const std::filesystem::path& directory)
{
    std::error_code error;
    if (directory.empty() || !std::filesystem::exists(directory/"last-name.txt",error) || error) { return {}; }
    std::ifstream input(directory/"last-name.txt",std::ios::binary);
    std::string name;
    char ch;
    while (input.get(ch) && name.size() < 15) { if (ch >= 32 && ch < 127) { name += ch; } }
    return name;
}
void saveLastScoreName(const std::filesystem::path& directory, const std::string& name)
{
    if (directory.empty()) { return; }
    replaceFile(directory/"last-name.txt",std::vector<std::uint8_t>(name.begin(),name.end()));
}
