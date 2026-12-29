#include "app_options.h"
#include <iostream>
#include <fstream>
#include <stdexcept>
#include <vector>

namespace {
void expect(bool condition, const char* message) { if (!condition) { throw std::runtime_error(message); } }
AppOptions parse(std::initializer_list<const char*> args)
{
    std::vector<const char*> argv{"dynomite-sdl"}; argv.insert(argv.end(),args);
    return parseAppOptions(int(argv.size()),argv.data());
}
void arguments()
{
    expect(parse({}).titlePreview,"Ordinary launch did not open the game");
    expect(parse({"--smoke-test"}).titlePreview,"Default smoke did not exercise the game menu");
    expect(parse({"--title-preview"}).titlePreview,"Legacy title flag stopped working");
    const auto platform = parse({"--platform-test","--smoke-test"});
    expect(platform.platformTest && !platform.titlePreview,"Platform smoke requires game assets");
    expect(!parse({"--image","Images/Test"}).titlePreview,"Image diagnostic opened the menu");
    expect(!parse({"--verify-images","--verify-fonts"}).titlePreview,"Verification opened the menu");
    const auto text = parse({"--text",""});
    expect(text.text && text.text->empty() && text.fontName == "data/TinyFont.txt" && !text.titlePreview,"Empty text diagnostic changed mode");
    const auto save = parse({"--native-save","SLOT2.SAV"});
    expect(save.titlePreview && save.nativeSave == "SLOT2.SAV","Native import did not open the game");
    expect(parse({"--help"}).help,"Help flag was not recognized");
    for (const auto& args : {std::initializer_list<const char*>{"--platform-test","--title-preview"},
        {"--platform-test","--native-save","SLOT2.SAV"}, {"--platform-test","--image","Test"},
        {"--verify-images","--smoke-test"}, {"--title-preview","--font","Font.txt"},
        {"--text","A","--string-id","B"}, {"--wrap-width","-1"}, {"--data-dir",""}, {"--data-dir"}}) {
        bool rejected = false; try { parse(args); } catch (const std::invalid_argument&) { rejected = true; }
        expect(rejected,"Conflicting or incomplete launch options were accepted");
    }
}
void paths(const std::filesystem::path& parent)
{
    // All generated directories live under this test's private build subtree.
    const auto root = std::filesystem::absolute(parent)/"app-options-check";
    std::filesystem::remove_all(root);
    const auto executable = root/"Application", working = root/std::filesystem::u8path(u8"Рабочая папка");
    std::filesystem::create_directories(executable);
    std::filesystem::create_directories(working);
    const auto automatic = parse({});
    bool missing = false; try { resolveDataDirectory(automatic,executable,working); }
    catch (const std::runtime_error& e) { missing = std::string(e.what()).find("--data-dir") != std::string::npos; }
    expect(missing,"Missing assets did not provide setup instructions");
    std::filesystem::create_directory(working/"data-original");
    expect(resolveDataDirectory(automatic,executable,working) == working/"data-original","Legacy repository launch stopped finding data");
    std::filesystem::create_directory(executable/"data-original");
    expect(resolveDataDirectory(automatic,executable,working) == executable/"data-original","Working directory replaced adjacent data");
    std::filesystem::create_directory(executable/"assets");
    expect(resolveDataDirectory(automatic,executable,working) == executable/"assets","Portable assets lost priority");
    std::filesystem::create_directory(executable/"IMAGES");
    std::filesystem::create_directory(executable/"data");
    std::filesystem::create_directory(executable/"Properties");
    expect(resolveDataDirectory(automatic,executable,working) == executable/"assets","Incomplete adjacent data replaced portable assets");
    { std::ofstream marker(executable/"Properties"/"DEFAULT.XML"); marker << "<Properties/>"; }
    expect(resolveDataDirectory(automatic,executable,working) == executable,"Drop-in layout was not preferred or required original EXE");
    std::filesystem::create_directory(working/std::filesystem::u8path(u8"Свои данные"));
    AppOptions explicitPath = automatic; explicitPath.dataDirectory = std::filesystem::u8path(u8"Свои данные");
    expect(resolveDataDirectory(explicitPath,executable,working) == working/explicitPath.dataDirectory,"Explicit relative UTF-8 data used the executable directory");
    explicitPath.dataDirectory = working/std::filesystem::u8path(u8"Свои данные");
    expect(resolveDataDirectory(explicitPath,executable,working) == explicitPath.dataDirectory,"Explicit absolute data path changed");
    explicitPath.dataDirectory = "missing"; missing = false;
    try { resolveDataDirectory(explicitPath,executable,working); } catch (const std::runtime_error&) { missing = true; }
    expect(missing,"Explicit missing data silently fell back to another installation");
}
}
int main(int argc, char** argv)
{
    try {
        expect(argc == 2,"Expected build directory"); arguments(); paths(std::filesystem::u8path(argv[1]));
        std::cout << "Default game launch, diagnostics and portable/explicit data lookup passed\n";
        return 0;
    } catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
