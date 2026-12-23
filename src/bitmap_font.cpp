#include "bitmap_font.h"

#include <algorithm>
#include <charconv>
#include <cctype>
#include <limits>
#include <stdexcept>
#include <utility>

namespace {

std::string lower(std::string value)
{
    for (char& character : value) {
        if (character >= 'A' && character <= 'Z') {
            character = static_cast<char>(character + 'a' - 'A');
        }
    }
    return value;
}

struct Value {
    std::string atom;
    std::vector<Value> items;
    bool list = false;
    bool quoted = false;
};

struct Command {
    std::string name;
    std::vector<Value> arguments;
    int line = 1;
};

class DescriptorParser {
public:
    explicit DescriptorParser(std::string source) : source_(std::move(source))
    {
        if (source_.compare(0, 3, "\xef\xbb\xbf") == 0) {
            position_ = 3;
        }
    }

    std::optional<Command> next()
    {
        skipSpace();
        if (position_ == source_.size()) {
            return std::nullopt;
        }
        Command command;
        command.line = line_;
        const auto name = value();
        if (name.list || name.quoted || name.atom.empty()) {
            fail("Expected a command name");
        }
        command.name = lower(name.atom);
        skipSpace();
        while (position_ < source_.size() && source_[position_] != ';') {
            command.arguments.push_back(value());
            skipSpace();
        }
        if (position_ == source_.size()) {
            fail("Missing command terminator ';'");
        }
        ++position_;
        return command;
    }

private:
    [[noreturn]] void fail(const char* message) const
    {
        throw std::runtime_error("line " + std::to_string(line_) + ": " + message);
    }

    void skipSpace()
    {
        while (position_ < source_.size()) {
            const char character = source_[position_];
            if (character == '#') {
                while (position_ < source_.size() && source_[position_] != '\n') {
                    ++position_;
                }
            } else if (std::isspace(static_cast<unsigned char>(character)) || character == ',') {
                line_ += character == '\n';
                ++position_;
            } else {
                break;
            }
        }
    }

    Value value()
    {
        skipSpace();
        if (position_ == source_.size()) {
            fail("Unexpected end of descriptor");
        }
        Value result;
        const char first = source_[position_++];
        if (first == '(') {
            result.list = true;
            skipSpace();
            while (position_ < source_.size() && source_[position_] != ')') {
                result.items.push_back(value());
                skipSpace();
            }
            if (position_ == source_.size()) {
                fail("Unterminated list");
            }
            ++position_;
        } else if (first == '\'' || first == '"') {
            result.quoted = true;
            bool closed = false;
            while (position_ < source_.size()) {
                char character = source_[position_++];
                if (character == first) {
                    closed = true;
                    break;
                }
                if (character == '\\') {
                    if (position_ == source_.size()) {
                        fail("Unterminated escape");
                    }
                    character = source_[position_++];
                }
                line_ += character == '\n';
                result.atom += character;
            }
            if (!closed) {
                fail("Unterminated quoted value");
            }
        } else {
            if (first == ')' || first == ';') {
                fail("Unexpected delimiter");
            }
            result.atom += first;
            while (position_ < source_.size()) {
                const char character = source_[position_];
                if (std::isspace(static_cast<unsigned char>(character)) || character == ',' ||
                    character == '(' || character == ')' || character == ';') {
                    break;
                }
                result.atom += character;
                ++position_;
            }
        }
        return result;
    }

    std::string source_;
    std::size_t position_ = 0;
    int line_ = 1;
};

const std::string& atom(const Value& value)
{
    if (value.list) {
        throw std::runtime_error("Expected a scalar value");
    }
    return value.atom;
}

const std::vector<Value>& list(const Value& value)
{
    if (!value.list) {
        throw std::runtime_error("Expected a list");
    }
    return value.items;
}

int integer(const Value& value)
{
    const auto& text = atom(value);
    const char* start = text.data();
    if (!text.empty() && text.front() == '+') {
        ++start;
    }
    int result = 0;
    const auto parsed = std::from_chars(start, text.data() + text.size(), result);
    if (parsed.ec != std::errc{} || parsed.ptr != text.data() + text.size()) {
        throw std::runtime_error("Invalid integer: " + text);
    }
    return result;
}

unsigned char character(const Value& value)
{
    const auto& text = atom(value);
    if (text.size() != 1) {
        throw std::runtime_error("Expected one byte per font character");
    }
    return static_cast<unsigned char>(text.front());
}

void expectCount(std::size_t actual, std::size_t expected)
{
    if (actual != expected) {
        throw std::runtime_error("Unexpected argument or list size");
    }
}

Value resolve(Value value, const std::map<std::string, Value>& definitions)
{
    if (value.list) {
        for (auto& item : value.items) {
            item = resolve(std::move(item), definitions);
        }
    } else if (!value.quoted) {
        const auto found = definitions.find(lower(value.atom));
        if (found != definitions.end()) {
            return found->second;
        }
    }
    return value;
}

int checkedInt(std::int64_t value)
{
    if (value < std::numeric_limits<int>::min() || value > std::numeric_limits<int>::max()) {
        throw std::runtime_error("Font metric exceeds integer range");
    }
    return static_cast<int>(value);
}

int pairSpacing(const FontLayer& layer, unsigned char previous, unsigned char current)
{
    if (previous == 0) {
        return 0;
    }
    const auto key = static_cast<std::uint16_t>((previous << 8) | current);
    const auto found = layer.kerning.find(key);
    const int kerning = found == layer.kerning.end() ? 0 : found->second;
    return checkedInt(std::int64_t(layer.spacing) + kerning);
}

} // namespace

BitmapFont BitmapFont::load(const ImageLoader& resources, const std::string& descriptor)
{
    BitmapFont font;
    for (std::size_t index = 0; index < font.charMap_.size(); ++index) {
        font.charMap_[index] = static_cast<unsigned char>(index);
    }
    std::string normalized = descriptor;
    std::replace(normalized.begin(), normalized.end(), '\\', '/');
    const auto directory = std::filesystem::u8path(normalized).parent_path();
    DescriptorParser parser(resources.readText(descriptor));
    std::map<std::string, Value> definitions;
    int commandLine = 1;
    try {
        while (auto command = parser.next()) {
            commandLine = command->line;
            auto& args = command->arguments;
            const auto& name = command->name;
            if (name == "define") {
                expectCount(args.size(), 2);
                definitions.insert_or_assign(lower(atom(args[0])), resolve(args[1], definitions));
                continue;
            }
            if (name == "createlayer") {
                expectCount(args.size(), 1);
                const auto layerName = lower(atom(args[0]));
                const auto duplicate = std::find_if(font.layers_.begin(), font.layers_.end(),
                    [&](const FontLayer& layer) { return layer.name == layerName; });
                if (duplicate != font.layers_.end()) {
                    throw std::runtime_error("Duplicate font layer: " + layerName);
                }
                FontLayer layer;
                layer.name = layerName;
                font.layers_.push_back(std::move(layer));
                continue;
            }
            if (name == "setcharmap") {
                expectCount(args.size(), 2);
                const auto from = resolve(args[0], definitions);
                const auto to = resolve(args[1], definitions);
                expectCount(list(from).size(), list(to).size());
                for (std::size_t index = 0; index < from.items.size(); ++index) {
                    font.charMap_[character(from.items[index])] = character(to.items[index]);
                }
                continue;
            }
            if (args.empty()) {
                throw std::runtime_error("Missing font layer argument");
            }
            const auto layerName = lower(atom(args[0]));
            const auto layerIterator = std::find_if(font.layers_.begin(), font.layers_.end(),
                [&](const FontLayer& layer) { return layer.name == layerName; });
            if (layerIterator == font.layers_.end()) {
                throw std::runtime_error("Unknown font layer: " + layerName);
            }
            auto& layer = *layerIterator;
            for (std::size_t index = 1; index < args.size(); ++index) {
                args[index] = resolve(std::move(args[index]), definitions);
            }
            if (name == "layersetimage") {
                expectCount(args.size(), 2);
                const auto imagePath = directory / std::filesystem::u8path(atom(args[1]));
                layer.atlas = resources.load(imagePath.generic_u8string());
            } else if (name == "layersetascent" || name == "layersetspacing" ||
                       name == "layersetheight" || name == "layersetlinespacingoffset") {
                expectCount(args.size(), 2);
                const int value = integer(args[1]);
                if (name == "layersetascent") {
                    layer.ascent = value;
                } else if (name == "layersetspacing") {
                    layer.spacing = value;
                } else if (name == "layersetheight") {
                    layer.height = value;
                } else {
                    layer.lineSpacingOffset = value;
                }
            } else if (name == "layersetoffset") {
                expectCount(args.size(), 2);
                const auto& values = list(args[1]);
                expectCount(values.size(), 2);
                layer.offset = {integer(values[0]), integer(values[1])};
            } else if (name == "layersetcharwidths" || name == "layersetimagemap" ||
                       name == "layersetcharoffsets" || name == "layersetkerningpairs") {
                expectCount(args.size(), 3);
                const auto& keys = list(args[1]);
                const auto& values = list(args[2]);
                expectCount(keys.size(), values.size());
                for (std::size_t index = 0; index < keys.size(); ++index) {
                    if (name == "layersetkerningpairs") {
                        const auto& pair = atom(keys[index]);
                        expectCount(pair.size(), 2);
                        const auto key = static_cast<std::uint16_t>(
                            (static_cast<unsigned char>(pair[0]) << 8) | static_cast<unsigned char>(pair[1]));
                        const auto offset = static_cast<std::uint8_t>(integer(values[index]));
                        layer.kerning[key] = offset < 128 ? offset : int(offset) - 256;
                        continue;
                    }
                    auto& glyph = layer.glyphs[character(keys[index])];
                    if (name == "layersetcharwidths") {
                        glyph.advance = integer(values[index]);
                    } else if (name == "layersetcharoffsets") {
                        const auto& offset = list(values[index]);
                        expectCount(offset.size(), 2);
                        glyph.offset = {integer(offset[0]), integer(offset[1])};
                    } else {
                        const auto& rectangle = list(values[index]);
                        expectCount(rectangle.size(), 4);
                        glyph.source = {integer(rectangle[0]), integer(rectangle[1]),
                                        integer(rectangle[2]), integer(rectangle[3])};
                    }
                }
            } else {
                throw std::runtime_error("Unsupported font command: " + name);
            }
        }
        if (font.layers_.empty()) {
            throw std::runtime_error("Font descriptor has no layers");
        }
        int lineSpacingOffset = std::numeric_limits<int>::min();
        for (const auto& layer : font.layers_) {
            if (layer.atlas.pixels.empty()) {
                throw std::runtime_error("Font layer has no image: " + layer.name);
            }
            int defaultHeight = 0;
            for (const auto& glyph : layer.glyphs) {
                const auto& source = glyph.source;
                if (source.x < 0 || source.y < 0 || source.w < 0 || source.h < 0 ||
                    source.x > layer.atlas.width || source.y > layer.atlas.height ||
                    source.w > layer.atlas.width - source.x || source.h > layer.atlas.height - source.y) {
                    throw std::runtime_error("Glyph rectangle is outside the font atlas");
                }
                defaultHeight = std::max(defaultHeight, checkedInt(std::int64_t(source.h) + glyph.offset.y));
            }
            font.ascent_ = std::max(font.ascent_, layer.ascent);
            font.height_ = std::max(font.height_, layer.height == 0 ? defaultHeight : layer.height);
            lineSpacingOffset = std::max(lineSpacingOffset, layer.lineSpacingOffset);
        }
        font.lineSpacing_ = checkedInt(std::int64_t(font.height_) + lineSpacingOffset);
        if (font.height_ <= 0 || font.lineSpacing_ <= 0) {
            throw std::runtime_error("Font has no positive height or line spacing");
        }
    } catch (const std::exception& error) {
        throw std::runtime_error(descriptor + ": line " + std::to_string(commandLine) + ": " + error.what());
    }
    return font;
}

int BitmapFont::charAdvance(unsigned char character, unsigned char previous) const
{
    character = charMap_[character];
    if (previous != 0) {
        previous = charMap_[previous];
    }
    int advance = 0;
    for (const auto& layer : layers_) {
        advance = std::max(advance, checkedInt(std::int64_t(layer.glyphs[character].advance) +
                                             pairSpacing(layer, previous, character)));
    }
    return advance;
}

TextLayout BitmapFont::layout(std::string_view text, int wrapWidth) const
{
    if (wrapWidth < 0) {
        throw std::invalid_argument("Text wrap width must be nonnegative");
    }
    TextLayout result;
    if (text.empty()) {
        return result;
    }

    // Break lines using advance widths. A glyph wider than the limit still consumes input.
    std::vector<std::string_view> lines;
    std::size_t start = 0;
    while (start < text.size()) {
        std::size_t end = start;
        std::size_t lastSpace = std::string_view::npos;
        int width = 0;
        unsigned char previous = 0;
        while (end < text.size() && text[end] != '\n' && text[end] != '\r') {
            const auto current = static_cast<unsigned char>(text[end]);
            const int nextWidth = checkedInt(std::int64_t(width) + charAdvance(current, previous));
            if (wrapWidth > 0 && nextWidth > wrapWidth && end > start) {
                break;
            }
            if (text[end] == ' ') {
                lastSpace = end;
            }
            width = nextWidth;
            previous = current;
            ++end;
        }
        const bool wrapped = end < text.size() && text[end] != '\n' && text[end] != '\r';
        if (wrapped && lastSpace != std::string_view::npos && lastSpace > start) {
            end = lastSpace;
        }
        lines.push_back(text.substr(start, end - start));
        start = end;
        if (wrapped) {
            while (start < text.size() && text[start] == ' ') {
                ++start;
            }
        } else if (start < text.size()) {
            const char separator = text[start++];
            if (separator == '\r' && start < text.size() && text[start] == '\n') {
                ++start;
            }
            if (start == text.size()) {
                lines.emplace_back();
            }
        }
    }

    result.lines = checkedInt(static_cast<std::int64_t>(lines.size()));
    result.height = checkedInt(std::int64_t(result.lines - 1) * lineSpacing_ + height_);
    for (std::size_t lineIndex = 0; lineIndex < lines.size(); ++lineIndex) {
        const auto line = lines[lineIndex];
        const int baseline = checkedInt(std::int64_t(ascent_) + std::int64_t(lineIndex) * lineSpacing_);
        int pen = 0;
        for (std::size_t index = 0; index < line.size(); ++index) {
            const auto current = charMap_[static_cast<unsigned char>(line[index])];
            const unsigned char next = index + 1 < line.size()
                ? charMap_[static_cast<unsigned char>(line[index + 1])] : 0;
            int nextPen = pen;
            for (std::size_t layerIndex = 0; layerIndex < layers_.size(); ++layerIndex) {
                const auto& layer = layers_[layerIndex];
                const auto& glyph = layer.glyphs[current];
                if (glyph.source.w > 0 && glyph.source.h > 0) {
                    SDL_Rect destination = {
                        checkedInt(std::int64_t(pen) + layer.offset.x + glyph.offset.x),
                        checkedInt(std::int64_t(baseline) - layer.ascent + layer.offset.y + glyph.offset.y),
                        glyph.source.w, glyph.source.h};
                    result.glyphs.push_back({layerIndex, glyph.source, destination});
                }
                const int spacing = next == 0 ? 0 : pairSpacing(layer, current, next);
                nextPen = std::max(nextPen, checkedInt(std::int64_t(pen) + glyph.advance + spacing));
            }
            pen = nextPen;
        }
        result.width = std::max(result.width, pen);
    }
    return result;
}
