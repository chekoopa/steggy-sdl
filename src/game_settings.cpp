#include "game_settings.h"
#include <cmath>
#include <fstream>
#include <iomanip>
#include <locale>
#include <sstream>
#include <stdexcept>

void validateGameSettings(const GameSettings& s)
{
    if (!std::isfinite(s.musicVolume) || s.musicVolume < 0 || s.musicVolume > 1 ||
        !std::isfinite(s.soundVolume) || s.soundVolume < 0 || s.soundVolume > 1) {
        throw std::invalid_argument("Invalid volume setting");
    }
}
GameSettings loadGameSettings(const std::filesystem::path& path)
{
    GameSettings result;
    if (!std::filesystem::exists(path)) { return result; }
    std::ifstream input(path);
    input.imbue(std::locale::classic());
    if (!input) { throw std::runtime_error("Could not read settings"); }
    std::string line;
    while (std::getline(input,line)) {
        if (!line.empty() && line.back() == '\r') { line.pop_back(); }
        if (line.empty() || line[0] == '#') { continue; }
        const auto split = line.find('=');
        if (split == std::string::npos) { throw std::runtime_error("Malformed settings line"); }
        const auto key = line.substr(0,split), value = line.substr(split+1);
        std::istringstream number(value); number.imbue(std::locale::classic());
        if (key == "music" || key == "sound") {
            double parsed = 0;
            if (!(number >> parsed) || !(number >> std::ws).eof()) { throw std::runtime_error("Malformed volume setting"); }
            (key == "music" ? result.musicVolume : result.soundVolume) = parsed;
        } else if (key == "fullscreen" || key == "custom_cursors" || key == "danger_line_shake") {
            if (value != "0" && value != "1") { throw std::runtime_error("Malformed checkbox setting"); }
            if (key == "fullscreen") { result.fullscreen = value == "1"; }
            else if (key == "custom_cursors") { result.customCursors = value == "1"; }
            else { result.dangerLineShake = value == "1"; }
        }
    }
    if (!input.eof()) { throw std::runtime_error("Could not finish reading settings"); }
    validateGameSettings(result);
    return result;
}
void saveGameSettings(const std::filesystem::path& path, const GameSettings& s)
{
    validateGameSettings(s);
    auto temporary = path; temporary += ".tmp";
    {
        std::ofstream output(temporary,std::ios::trunc);
        output.imbue(std::locale::classic());
        output << std::setprecision(17) << "music=" << s.musicVolume << "\nsound=" << s.soundVolume
            << "\nfullscreen=" << s.fullscreen << "\ncustom_cursors=" << s.customCursors
            << "\ndanger_line_shake=" << s.dangerLineShake << '\n';
        output.close();
        if (!output) { throw std::runtime_error("Could not write settings"); }
    }
    std::error_code error;
    std::filesystem::rename(temporary,path,error);
    if (error) {
        std::filesystem::copy_file(temporary,path,std::filesystem::copy_options::overwrite_existing,error);
        if (error) { throw std::runtime_error("Could not replace settings"); }
        std::filesystem::remove(temporary,error);
    }
}
