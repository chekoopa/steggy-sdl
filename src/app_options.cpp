#include "app_options.h"
#include <charconv>
#include <stdexcept>
#include <string_view>

const char* appUsage()
{
    return "Usage: dynomite-sdl [--data-dir PATH] [--native-save RESOURCE] [--smoke-test]\n"
        "  No preview flags: load the title screen and game menu.\n"
        "  Data lookup: game data beside the executable, then its assets/data-original folders,\n"
        "    then data-original in the working directory.\n"
        "  --data-dir PATH uses that directory without fallback.\n"
        "  Diagnostics: [--image RESOURCE] [--font DESCRIPTOR] [--text TEXT | --string-id ID]\n"
        "    [--properties XML] [--wrap-width PIXELS] [--verify-images] [--verify-fonts]\n"
        "    [--platform-test] [--title-preview] [--help]\n";
}

AppOptions parseAppOptions(int argc, const char* const* argv)
{
    AppOptions options;
    for (int index = 1; index < argc; ++index) {
        const std::string_view argument(argv[index]);
        if (argument == "--help" || argument == "-h") { options.help = true; }
        else if (argument == "--smoke-test") { options.smokeTest = true; }
        else if (argument == "--verify-images") { options.verifyImages = true; }
        else if (argument == "--verify-fonts") { options.verifyFonts = true; }
        else if (argument == "--platform-test") { options.platformTest = true; }
        else if (argument == "--title-preview") { options.titlePreview = true; }
        else if ((argument == "--data-dir" || argument == "--image" || argument == "--font" ||
            argument == "--text" || argument == "--string-id" || argument == "--properties" ||
            argument == "--wrap-width" || argument == "--native-save") && index+1 < argc) {
            const std::string value(argv[++index]);
            if (value.empty() && argument != "--text") { throw std::invalid_argument("Empty value for " + std::string(argument)); }
            if (argument == "--data-dir") { options.dataDirectory = std::filesystem::u8path(value); }
            else if (argument == "--image") { options.imageName = value; }
            else if (argument == "--font") { options.fontName = value; }
            else if (argument == "--native-save") { options.nativeSave = value; options.titlePreview = true; }
            else if (argument == "--text") { options.text = value; }
            else if (argument == "--string-id") { options.stringId = value; }
            else if (argument == "--properties") { options.propertiesFile = value; }
            else {
                const auto parsed = std::from_chars(value.data(),value.data()+value.size(),options.wrapWidth);
                if (parsed.ec != std::errc{} || parsed.ptr != value.data()+value.size() || options.wrapWidth < 0) {
                    throw std::invalid_argument("--wrap-width requires a nonnegative integer");
                }
            }
        } else { throw std::invalid_argument(appUsage()); }
    }
    if (options.text && !options.stringId.empty()) { throw std::invalid_argument("Choose --text or --string-id"); }
    const bool resourcePreview = !options.imageName.empty() || !options.fontName.empty() || options.text || !options.stringId.empty();
    const bool verify = options.verifyImages || options.verifyFonts;
    if (verify && (resourcePreview || options.smokeTest || options.titlePreview || options.platformTest)) {
        throw std::invalid_argument("Resource verification runs separately from preview and smoke test");
    }
    if (options.titlePreview && resourcePreview) { throw std::invalid_argument("Title preview runs separately from image/text preview"); }
    if (options.platformTest && (resourcePreview || options.titlePreview)) { throw std::invalid_argument("Platform test runs separately from previews"); }
    if (options.fontName.empty() && (options.text || !options.stringId.empty())) { options.fontName = "data/TinyFont.txt"; }
    if (!verify && !resourcePreview && !options.platformTest) { options.titlePreview = true; }
    return options;
}

std::filesystem::path resolveDataDirectory(const AppOptions& options,
    const std::filesystem::path& executableDirectory, const std::filesystem::path& workingDirectory)
{
    const auto requireDirectory = [](const std::filesystem::path& path) {
        if (!std::filesystem::is_directory(path)) {
            throw std::runtime_error("Game data directory not found: " + path.u8string() +
                "\nCopy your game assets beside dynomite-sdl or into its assets folder, or use --data-dir PATH.");
        }
        return path.lexically_normal();
    };
    if (!options.dataDirectory.empty()) {
        return requireDirectory(options.dataDirectory.is_absolute() ? options.dataDirectory : workingDirectory/options.dataDirectory);
    }
    // The executable directory always exists. Select it only when the common
    // resource layout is present; Dynomite.exe itself is neither needed nor run.
    const auto child = [](const std::filesystem::path& directory, const char* name, bool folder) {
        for (const auto& entry : std::filesystem::directory_iterator(directory)) {
            auto candidate = entry.path().filename().u8string();
            for (auto& c : candidate) { if (c >= 'A' && c <= 'Z') { c += 'a'-'A'; } }
            if (candidate == name && (folder ? entry.is_directory() : entry.is_regular_file())) { return entry.path(); }
        }
        return std::filesystem::path{};
    };
    if (std::filesystem::is_directory(executableDirectory) &&
        !child(executableDirectory,"images",true).empty() && !child(executableDirectory,"data",true).empty()) {
        const auto properties = child(executableDirectory,"properties",true);
        if (!properties.empty() && !child(properties,"default.xml",false).empty()) { return executableDirectory.lexically_normal(); }
    }
    for (const auto& candidate : {executableDirectory/"assets",executableDirectory/"data-original",workingDirectory/"data-original"}) {
        if (std::filesystem::is_directory(candidate)) { return candidate.lexically_normal(); }
    }
    return requireDirectory(executableDirectory/"assets");
}
