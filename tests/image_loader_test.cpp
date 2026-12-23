#include "image_loader.h"

#include <chrono>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace {

void expect(bool condition, const char* message)
{
    if (!condition) {
        throw std::runtime_error(message);
    }
}

template <typename Operation>
void expectFailure(Operation operation, const char* message)
{
    try {
        operation();
    } catch (const std::exception&) {
        return;
    }
    throw std::runtime_error(message);
}

class TestDirectory {
public:
    explicit TestDirectory(const std::filesystem::path& parent)
    {
        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        path = std::filesystem::absolute(parent) / ("image-loader-test-" + std::to_string(stamp));
        expect(std::filesystem::create_directory(path), "Could not create fixture directory");
    }

    ~TestDirectory()
    {
        std::error_code error;
        std::filesystem::remove_all(path, error);
    }

    std::filesystem::path path;
};

void runTests(const std::filesystem::path& fixtures, const std::filesystem::path& parent)
{
    TestDirectory directory(parent);
    const auto images = directory.path / "ImAgEs";
    std::filesystem::create_directory(images);
    const auto copy = [&](const char* fixture, const char* filename) {
        std::filesystem::copy_file(fixtures / fixture, images / filename);
    };

    copy("base.png", "Name.PNG");
    copy("mask.png", "_Name.png");
    copy("base.png", "Suffix.png");
    copy("mask.png", "Suffix_.png");
    copy("mask.png", "_Ghost.png");
    copy("base.png", "Mismatch.png");
    copy("wide.png", "_Mismatch.png");
    copy("mask.png", "Mismatch_.png");
    copy("base.jpg", "Priority.jpg");
    copy("base.png", "Priority.png");
    copy("base.gif", "Priority.gif");
    copy("base.png", "Fallback.png");
    copy("base.gif", "Fallback.gif");
    copy("base.gif", "OnlyGif.gif");
    copy("transparent.gif", "Transparent.gif");
    copy("base.png", "WrongFormat.jpg");
    copy("mask.png", "WrongFormat.png");
    {
        std::ofstream corrupt(images / "Fallback.jpg", std::ios::binary);
        corrupt << "invalid JPEG";
        expect(bool(corrupt), "Could not write corrupt JPEG fixture");
    }

    ImageLoader loader(directory.path);
    const auto masked = loader.load("IMAGES\\nAmE");
    expect(masked.width == 1 && masked.height == 1, "Image dimensions changed");
    expect(masked.pixels.at(0) == 0x460a141eu, "Mask must replace alpha using its blue channel");
    expect(loader.load("images/name.png", false).pixels.at(0) == 0x280a141eu,
        "PNG alpha must survive when mask lookup is disabled");
    expect(loader.load("images/suffix").pixels.at(0) == 0x460a141eu, "Suffix mask was not loaded");
    expect(loader.load("images/suffix.png").pixels.at(0) == 0x280a141eu,
        "Explicit-extension mask naming differs from the original");
    expect(loader.load("images/ghost").pixels.at(0) == 0x46ffffffu,
        "Mask-only resources must have white RGB");
    expect(loader.load("images/mismatch").pixels.at(0) == 0x280a141eu,
        "A mismatched prefix mask must be ignored without trying the suffix mask");
    const auto jpeg = loader.load("images/priority.jpg", false);
    expect(jpeg.width == 1 && jpeg.height == 1 && (jpeg.pixels.at(0) >> 24) == 255,
        "JPEG must decode to one opaque pixel");
    expect(loader.load("images/priority").pixels == jpeg.pixels, "JPEG must precede PNG and GIF");
    expect(loader.load("images/fallback").pixels.at(0) == 0x280a141eu,
        "Corrupt JPEG must fall through to PNG before GIF");
    expect(loader.load("images/onlygif").pixels.at(0) == 0xffc86432u, "GIF palette RGB changed");
    expect(loader.load("images/transparent").pixels.at(0) == 0,
        "GIF transparent pixels must decode to zero ARGB");
    expect(loader.load("images/wrongformat").pixels.at(0) == 0xc85a5046u,
        "A PNG renamed as JPEG must fall through to the PNG candidate");
    expect(loader.load("./images/../images/name").pixels == masked.pixels,
        "Relative path normalization changed the resource");
    expectFailure([&] { loader.load("images/fallback.jpg"); }, "Corrupt explicit JPEG accepted");
    expectFailure([&] { loader.load("images/wrongformat.jpg"); }, "Wrong encoded format accepted");
    expectFailure([&] { loader.load("images/missing"); }, "Missing resource accepted");
    expectFailure([&] { loader.load("../outside"); }, "Parent traversal accepted");
    expectFailure([&] { ImageLoader missing(directory.path / "missing"); }, "Missing root accepted");
    expect(loader.imageNames().size() == 18, "Image inventory count differs from the fixtures");
}

} // namespace

int main(int argc, char** argv)
{
    try {
        expect(argc == 3, "Expected fixture source and temporary parent directory");
        runTests(std::filesystem::u8path(argv[1]), std::filesystem::u8path(argv[2]));
        std::cout << "Image loader compatibility tests passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
