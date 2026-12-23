#pragma once

#include <array>
#include <cmath>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>
#include <cstdint>
#include <algorithm>

// Explicit little-endian resource IO; no native structure layout is assumed.
class BinaryReader {
public:
    explicit BinaryReader(const std::vector<std::uint8_t>& bytes, std::size_t offset = 0)
        : bytes_(bytes), position_(offset)
    {
        if (offset > bytes.size()) { throw std::runtime_error("Invalid binary resource offset"); }
    }
    std::size_t position() const { return position_; }
    std::size_t remaining() const { return bytes_.size() - position_; }
    std::uint8_t u8() { require(1); return bytes_[position_++]; }
    std::uint32_t u32()
    {
        require(4);
        std::uint32_t value = 0;
        for (unsigned shift = 0; shift < 32; shift += 8) { value |= std::uint32_t(bytes_[position_++]) << shift; }
        return value;
    }
    std::int32_t i32()
    {
        const auto value = u32();
        return static_cast<std::int32_t>(value <= 0x7fffffffu ? std::int64_t(value) :
            std::int64_t(value) - 0x100000000ll);
    }
    float f32()
    {
        static_assert(sizeof(float) == 4 && std::numeric_limits<float>::is_iec559);
        const auto bits = u32();
        float result;
        std::memcpy(&result, &bits, sizeof(result));
        if (!std::isfinite(result)) { throw std::runtime_error("Non-finite resource float"); }
        return result;
    }
    template<std::size_t Size> std::array<std::uint8_t, Size> bytes()
    {
        require(Size);
        std::array<std::uint8_t, Size> result{};
        std::copy_n(bytes_.begin() + position_, Size, result.begin());
        position_ += Size;
        return result;
    }
    std::string nulString(std::size_t limit)
    {
        const auto length = u32();
        if (length == 0 || length > limit) { throw std::runtime_error("Invalid resource string length"); }
        require(length);
        const auto first = bytes_.begin() + position_;
        const auto end = first + length;
        const auto zero = std::find(first, end, 0);
        if (zero == end) { throw std::runtime_error("Resource string is not NUL terminated"); }
        position_ += length;
        return std::string(first, zero);
    }
private:
    void require(std::size_t size) const
    {
        if (size > remaining()) {
            throw std::runtime_error("Truncated binary resource at offset " + std::to_string(position_));
        }
    }
    const std::vector<std::uint8_t>& bytes_;
    std::size_t position_;
};
