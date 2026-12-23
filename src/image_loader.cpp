#include "image_loader.h"

#include <SDL.h>
#include <stb_image.h>

#include <algorithm>
#include <array>
#include <climits>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <utility>

namespace {

constexpr std::array<const char*, 3> extensions = {".jpg", ".png", ".gif"};

std::string normalizeName(std::string name)
{
    std::replace(name.begin(), name.end(), '\\', '/');
    const auto path = std::filesystem::u8path(name).lexically_normal();
    if (path.is_absolute() || path.has_root_name()) {
        throw std::invalid_argument("Image resource must be relative to the data directory");
    }
    name = path.generic_u8string();
    if (name == ".." || name.compare(0, 3, "../") == 0) {
        throw std::invalid_argument("Image resource escapes the data directory");
    }
    for (char& character : name) {
        if (character >= 'A' && character <= 'Z') {
            character = static_cast<char>(character + ('a' - 'A'));
        }
    }
    return name;
}

bool matchesFormat(const unsigned char* bytes, std::size_t size, const std::string& extension)
{
    if (extension == ".jpg") {
        return size >= 3 && bytes[0] == 0xff && bytes[1] == 0xd8 && bytes[2] == 0xff;
    }
    if (extension == ".png") {
        constexpr unsigned char signature[] = {137, 80, 78, 71, 13, 10, 26, 10};
        return size >= sizeof(signature) && std::memcmp(bytes, signature, sizeof(signature)) == 0;
    }
    return size >= 6 && (std::memcmp(bytes, "GIF87a", 6) == 0 ||
                        std::memcmp(bytes, "GIF89a", 6) == 0);
}

std::optional<Image> decodeImage(const std::filesystem::path& path, const std::string& extension)
{
    std::size_t byteCount = 0;
    std::unique_ptr<void, decltype(&SDL_free)> bytes(
        SDL_LoadFile(path.u8string().c_str(), &byteCount), SDL_free);
    if (!bytes || byteCount > INT_MAX ||
        !matchesFormat(static_cast<const unsigned char*>(bytes.get()), byteCount, extension)) {
        return std::nullopt;
    }

    Image image;
    std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> rgba(
        stbi_load_from_memory(static_cast<const stbi_uc*>(bytes.get()),
            static_cast<int>(byteCount), &image.width, &image.height, nullptr, STBI_rgb_alpha),
        stbi_image_free);
    if (!rgba) {
        return std::nullopt;
    }

    const auto pixelCount = static_cast<std::size_t>(image.width) *
                            static_cast<std::size_t>(image.height);
    image.pixels.resize(pixelCount);
    for (std::size_t index = 0; index < pixelCount; ++index) {
        const auto* pixel = rgba.get() + index * 4;
        image.pixels[index] = (std::uint32_t(pixel[3]) << 24) |
                             (std::uint32_t(pixel[0]) << 16) |
                             (std::uint32_t(pixel[1]) << 8) | pixel[2];
    }
    return image;
}

} // namespace

ImageLoader::ImageLoader(const std::filesystem::path& dataDirectory)
{
    if (!std::filesystem::is_directory(dataDirectory)) {
        throw std::runtime_error("Data directory does not exist: " + dataDirectory.u8string());
    }
    for (const auto& entry : std::filesystem::recursive_directory_iterator(dataDirectory)) {
        if (!entry.is_regular_file()) {
            continue;
        }
        const auto relative = entry.path().lexically_relative(dataDirectory);
        const auto name = normalizeName(relative.generic_u8string());
        if (!files_.emplace(name, entry.path()).second) {
            throw std::runtime_error("Ambiguous asset name ignoring case: " + name);
        }
    }
}

std::optional<Image> ImageLoader::loadUnmasked(const std::string& resource) const
{
    const auto name = normalizeName(resource);
    const auto slash = name.find_last_of('/');
    const auto dot = name.find_last_of('.');
    const bool hasExtension = dot != std::string::npos &&
        (slash == std::string::npos || dot > slash);
    const auto requestedExtension = hasExtension ? name.substr(dot) : std::string{};
    const auto stem = hasExtension ? name.substr(0, dot) : name;

    for (const auto* extension : extensions) {
        if (!requestedExtension.empty() && requestedExtension != extension) {
            continue;
        }
        const auto candidate = stem + extension;
        const auto found = files_.find(candidate);
        if (found != files_.end()) {
            auto image = decodeImage(found->second, extension);
            if (image) {
                return image;
            }
        }
    }
    return std::nullopt;
}

Image ImageLoader::load(const std::string& resource, bool lookForAlpha) const
{
    const auto name = normalizeName(resource);
    auto image = loadUnmasked(name);
    std::optional<Image> alpha;
    if (lookForAlpha) {
        const auto slash = name.find_last_of('/');
        const auto filenameStart = slash == std::string::npos ? 0 : slash + 1;
        alpha = loadUnmasked(name.substr(0, filenameStart) + "_" + name.substr(filenameStart));
        if (!alpha) {
            alpha = loadUnmasked(name + "_");
        }
    }

    if (alpha && !image) {
        image = std::move(alpha);
        for (auto& pixel : image->pixels) {
            pixel = 0x00ffffffu | ((pixel & 0xffu) << 24);
        }
    } else if (alpha && image->width == alpha->width && image->height == alpha->height) {
        for (std::size_t index = 0; index < image->pixels.size(); ++index) {
            image->pixels[index] = (image->pixels[index] & 0x00ffffffu) |
                                  ((alpha->pixels[index] & 0xffu) << 24);
        }
    }

    if (!image) {
        throw std::runtime_error("No decodable JPEG, PNG or GIF for image resource: " + name);
    }
    return std::move(*image);
}

std::string ImageLoader::readText(const std::string& resource) const
{
    const auto name = normalizeName(resource);
    const auto found = files_.find(name);
    if (found == files_.end()) {
        throw std::runtime_error("Text resource was not found: " + name);
    }
    std::size_t size = 0;
    std::unique_ptr<void, decltype(&SDL_free)> bytes(
        SDL_LoadFile(found->second.u8string().c_str(), &size), SDL_free);
    if (!bytes) {
        throw std::runtime_error("Could not read " + name + ": " + SDL_GetError());
    }
    return std::string(static_cast<const char*>(bytes.get()), size);
}

std::vector<std::string> ImageLoader::imageNames() const
{
    std::vector<std::string> names;
    for (const auto& file : files_) {
        const auto extension = std::filesystem::u8path(file.first).extension().string();
        if (std::find(extensions.begin(), extensions.end(), extension) != extensions.end()) {
            names.push_back(file.first);
        }
    }
    return names;
}

std::vector<std::string> ImageLoader::namesWithExtension(const std::string& extension) const
{
    std::vector<std::string> names;
    for (const auto& file : files_) {
        if (std::filesystem::u8path(file.first).extension().string() == extension) {
            names.push_back(file.first);
        }
    }
    return names;
}

std::vector<std::uint8_t> ImageLoader::readPrefix(const std::string& resource, std::size_t limit) const
{
    const auto name = normalizeName(resource);
    const auto found = files_.find(name);
    if (found == files_.end()) { throw std::runtime_error("Resource was not found: " + name); }
    std::unique_ptr<SDL_RWops, decltype(&SDL_RWclose)> stream(
        SDL_RWFromFile(found->second.u8string().c_str(), "rb"), SDL_RWclose);
    if (!stream) { throw std::runtime_error("Could not open " + name + ": " + SDL_GetError()); }
    std::vector<std::uint8_t> bytes(limit);
    SDL_ClearError();
    const auto read = SDL_RWread(stream.get(), bytes.data(), 1, bytes.size());
    if (*SDL_GetError()) { throw std::runtime_error("Could not read " + name + ": " + SDL_GetError()); }
    bytes.resize(read);
    return bytes;
}

std::vector<std::uint8_t> ImageLoader::readBinary(const std::string& resource, std::size_t limit) const
{
    const auto name = normalizeName(resource);
    const auto found = files_.find(name);
    if (found == files_.end()) { throw std::runtime_error("Resource was not found: " + name); }
    std::unique_ptr<SDL_RWops, decltype(&SDL_RWclose)> stream(
        SDL_RWFromFile(found->second.u8string().c_str(), "rb"), SDL_RWclose);
    if (!stream) { throw std::runtime_error("Could not open " + name + ": " + SDL_GetError()); }
    const auto size = SDL_RWsize(stream.get());
    if (size < 0 || std::uint64_t(size) > limit) {
        throw std::runtime_error("Resource size is unavailable or exceeds limit: " + name);
    }
    std::vector<std::uint8_t> result(static_cast<std::size_t>(size));
    if (!result.empty() && SDL_RWread(stream.get(), result.data(), 1, result.size()) != result.size()) {
        throw std::runtime_error("Could not read complete resource: " + name);
    }
    return result;
}
