#pragma once

#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

struct Image {
    int width = 0;
    int height = 0;
    // Numeric ARGB8888 values, independent of the host's byte order.
    std::vector<std::uint32_t> pixels;
};

class ImageLoader {
public:
    explicit ImageLoader(const std::filesystem::path& dataDirectory);

    Image load(const std::string& resource, bool lookForAlpha = true) const;
    std::string readText(const std::string& resource) const;
    std::vector<std::string> imageNames() const;
    std::vector<std::string> namesWithExtension(const std::string& extension) const;
    std::vector<std::uint8_t> readPrefix(const std::string& resource, std::size_t limit) const;
    std::vector<std::uint8_t> readBinary(const std::string& resource, std::size_t limit) const;

private:
    std::optional<Image> loadUnmasked(const std::string& resource) const;
    std::map<std::string, std::filesystem::path> files_;
};
