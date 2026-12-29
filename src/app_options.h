#pragma once
#include <filesystem>
#include <optional>
#include <string>

struct AppOptions {
    bool help = false;
    bool smokeTest = false;
    bool verifyImages = false;
    bool verifyFonts = false;
    bool titlePreview = false;
    bool platformTest = false;
    std::filesystem::path dataDirectory;
    std::string imageName;
    std::string fontName;
    std::optional<std::string> text;
    std::string stringId;
    std::string propertiesFile = "properties/default.xml";
    std::string nativeSave;
    int wrapWidth = 600;
};

const char* appUsage();
AppOptions parseAppOptions(int argc, const char* const* argv);
// Explicit relative paths use the caller's working directory. Automatic lookup
// prefers the executable's own resource layout, its data subdirectories, then
// the legacy development directory. No original executable is required.
std::filesystem::path resolveDataDirectory(const AppOptions& options,
    const std::filesystem::path& executableDirectory, const std::filesystem::path& workingDirectory);
