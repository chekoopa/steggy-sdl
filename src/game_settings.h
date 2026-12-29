#pragma once
#include <filesystem>

struct GameSettings {
    double musicVolume = 0.85, soundVolume = 0.85;
    bool fullscreen = false, customCursors = false;
    bool dangerLineShake = false;
};
void validateGameSettings(const GameSettings& settings);
GameSettings loadGameSettings(const std::filesystem::path& path);
void saveGameSettings(const std::filesystem::path& path, const GameSettings& settings);
