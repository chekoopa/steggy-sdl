#include "bitmap_font.h"
#include "properties.h"
#include "text_renderer.h"
#include <DescParser.h>

#include <chrono>
#include <cstring>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>

namespace {

void expect(bool condition, const char* message)
{
    if (!condition) {
        throw std::runtime_error(message);
    }
}

template <typename Operation>
void expectFailure(Operation operation, const char* fragment)
{
    try {
        operation();
    } catch (const std::exception& error) {
        expect(std::string(error.what()).find(fragment) != std::string::npos, error.what());
        return;
    }
    throw std::runtime_error(std::string("Expected failure containing: ") + fragment);
}

class TestDirectory {
public:
    explicit TestDirectory(const std::filesystem::path& parent)
    {
        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        path = std::filesystem::absolute(parent) / ("text-resources-test-" + std::to_string(stamp));
        expect(std::filesystem::create_directory(path), "Could not create fixture directory");
    }

    ~TestDirectory()
    {
        std::error_code error;
        std::filesystem::remove_all(path, error);
    }

    std::filesystem::path path;
};

void writeText(const std::filesystem::path& path, const std::string& text)
{
    std::ofstream output(path, std::ios::binary);
    output << text;
    expect(bool(output), "Could not write font descriptor fixture");
}

class ParserProbe final : public Sexy::DescParser {
public:
    std::vector<int> lines;

private:
    bool HandleCommand(const Sexy::ListDataElement&) override
    {
        lines.push_back(mCurrentLineNum);
        return true;
    }
};

class CountedElement final : public Sexy::DataElement {
public:
    explicit CountedElement(bool failCopy) : failCopy_(failCopy) { ++live; }
    ~CountedElement() override { --live; }
    Sexy::DataElement* Duplicate() override
    {
        if (failCopy_) {
            throw std::runtime_error("injected clone failure");
        }
        return new CountedElement(false);
    }
    inline static int live = 0;

private:
    bool failCopy_;
};

void testDescriptorParser()
{
    {
        Sexy::ListDataElement source;
        source.mElementVector.push_back(new CountedElement(false));
        source.mElementVector.push_back(new CountedElement(true));
        Sexy::ListDataElement target;
        target.mElementVector.push_back(new Sexy::SingleDataElement("saved"));
        auto* original = target.mElementVector.front();
        target = target;
        expect(target.mElementVector.front() == original, "AST self-assignment changed the list");
        expectFailure([&] { target = source; }, "injected clone failure");
        expect(target.mElementVector.size() == 1 && target.mElementVector.front() == original,
            "Failed AST copy changed the destination");
        expect(CountedElement::live == 2, "Failed AST copy leaked a cloned node");
    }
    expect(CountedElement::live == 0, "AST list destruction leaked nodes");

    struct FaultingInput {
        std::string bytes = "Command argument";
        std::size_t position = 0;
        bool closed = false;
    } input;
    std::unique_ptr<SDL_RWops, decltype(&SDL_RWclose)> stream(SDL_AllocRW(), SDL_RWclose);
    expect(bool(stream), SDL_GetError());
    stream->type = SDL_RWOPS_UNKNOWN;
    stream->hidden.unknown.data1 = &input;
    stream->read = [](SDL_RWops* context, void* output, std::size_t size, std::size_t count) -> std::size_t {
        auto& state = *static_cast<FaultingInput*>(context->hidden.unknown.data1);
        if (state.position == state.bytes.size()) {
            SDL_SetError("injected stream failure");
            return 0;
        }
        if (size == 0) {
            return 0;
        }
        count = std::min(count, (state.bytes.size() - state.position) / size);
        std::memcpy(output, state.bytes.data() + state.position, count * size);
        state.position += count * size;
        return count;
    };
    stream->close = [](SDL_RWops* context) -> int {
        static_cast<FaultingInput*>(context->hidden.unknown.data1)->closed = true;
        SDL_FreeRW(context);
        return 0;
    };
    ParserProbe parser;
    expect(!parser.LoadDescriptor(stream.get()), "A stream read failure was accepted as EOF");
    expect(parser.mError.find("injected stream failure") != std::string::npos, "Stream error was lost");
    expect(parser.lines.empty(), "A failed read executed a partial command");
    expect(!input.closed, "Parser closed a borrowed stream");
    stream.reset();
    expect(input.closed, "Caller could not close the borrowed stream");

    const std::string valid = "First;\n # comment\n Second";
    stream.reset(SDL_RWFromConstMem(valid.data(), static_cast<int>(valid.size())));
    expect(bool(stream), SDL_GetError());
    expect(parser.LoadDescriptor(stream.get()), "Parser could not recover after an IO error");
    expect(parser.mError.empty() && parser.mCurrentLine.empty(), "Parser retained stale error state");
    expect(parser.lines == std::vector<int>({1, 3}), "Command source line numbers changed");

    ParserProbe indented;
    indented.mCmdSep = Sexy::DescParser::CMDSEP_NO_INDENT;
    const std::string indentation = "First\n  ('a')\nSecond\n  ('b')";
    stream.reset(SDL_RWFromConstMem(indentation.data(), static_cast<int>(indentation.size())));
    expect(indented.LoadDescriptor(stream.get()), "Indented command mode failed");
    expect(indented.lines == std::vector<int>({1, 3}), "Indented command boundaries changed");

    Sexy::ListDataElement malformed;
    expect(!parser.ParseToList("(('A')", &malformed, false, nullptr), "Unclosed nested list accepted");
    expect(malformed.mElementVector.empty(), "Failed nested parse left an unattached child");
    stream.reset();
}

void testProperties()
{
    const auto properties = Properties::parse(R"xml(
        <?xml version="1.0"?>
        <Properties>
            <!-- Synthetic text, independent of the original game data. -->
            <String id="plain">  alpha   beta
              gamma  </String>
            <String id="break">left&cr;right</String>
            <String id="escaped">&amp;cr; &amp;amp; &lt;&gt;&quot;&apos;&nbsp;</String>
            <String id="numeric">&#65;&#x42;&#x1f642;</String>
            <String id="empty"/>
            <String id="cdata"><![CDATA[literal&cr;  spaced]]></String>
            <String id="duplicate">first</String>
            <String id="duplicate">last</String>
            <StringArray id="choices"><String>one</String><String/><String>&cr;</String></StringArray>
            <StringArray id="choices"><String>ignored</String></StringArray>
            <StringArray id="emptyArray"/>
        </Properties>
    )xml");
    expect(properties.stringCount() == 7 && properties.arrayCount() == 2, "Property count differs");
    expect(properties.string("plain") == "alpha beta gamma", "XML whitespace must collapse");
    expect(properties.string("break") == "left\nright", "Legacy &cr; must become a newline");
    expect(properties.string("escaped") == "&cr; &amp; <>\"' ", "Entities must decode exactly once");
    expect(properties.string("numeric") == "AB\xf0\x9f\x99\x82", "Unicode character reference differs");
    expect(properties.string("empty").empty(), "Empty String must remain empty");
    expect(properties.string("cdata") == "literal&cr;  spaced", "CDATA must retain literal content");
    expect(properties.string("duplicate") == "last", "Scalar strings must overwrite earlier values");
    expect(properties.stringArray("choices") == std::vector<std::string>({"one", "", "\n"}),
        "Array values or duplicate-array behavior differs");
    expect(properties.stringArray("emptyArray").empty(), "Empty StringArray changed");
    expectFailure([&] { properties.string("PLAIN"); }, "not found");
    expectFailure([] { Properties::parse("<Wrong/>"); }, "Properties root");
    expectFailure([] { Properties::parse("<Properties/><Properties/>"); }, "single Properties");
    expectFailure([] { Properties::parse("<Properties>stray</Properties>"); }, "Unexpected text");
    expectFailure([] { Properties::parse("<Properties><String/></Properties>"); }, "no id");
    expectFailure([] { Properties::parse("<Properties><String id='x'><Child/></String></Properties>"); },
        "Unexpected child");
    expectFailure([] { Properties::parse("<Properties><StringArray id='x'>text</StringArray></Properties>"); },
        "Unexpected text");
    expectFailure([] { Properties::parse("<Properties><String id='x'>&unknown;</String></Properties>"); },
        "Unsupported property entity");
    expectFailure([] { Properties::parse("<Properties><String id='x'>&#x110000;</String></Properties>"); },
        "Invalid Unicode");
    expectFailure([] { Properties::parse("<Properties><String id='x'>"); }, "Properties XML");
}

void testDrawing(const BitmapFont& font)
{
    std::unique_ptr<SDL_Surface, decltype(&SDL_FreeSurface)> surface(
        SDL_CreateRGBSurfaceWithFormat(0, 4, 4, 32, SDL_PIXELFORMAT_ARGB8888), SDL_FreeSurface);
    expect(bool(surface), SDL_GetError());
    std::unique_ptr<SDL_Renderer, decltype(&SDL_DestroyRenderer)> renderer(
        SDL_CreateSoftwareRenderer(surface.get()), SDL_DestroyRenderer);
    expect(bool(renderer), SDL_GetError());
    TextRenderer text(renderer.get(), font);
    const auto layout = font.layout("A");
    const auto drawPixel = [&](SDL_Color color) {
        expect(SDL_SetRenderDrawColor(renderer.get(), 0, 0, 0, 255) == 0, SDL_GetError());
        expect(SDL_RenderClear(renderer.get()) == 0, SDL_GetError());
        text.draw(layout, 1, 2, color);
        std::array<std::uint32_t, 16> pixels{};
        expect(SDL_RenderReadPixels(renderer.get(), nullptr, SDL_PIXELFORMAT_ARGB8888,
            pixels.data(), 4 * sizeof(std::uint32_t)) == 0, SDL_GetError());
        expect(pixels[0] == 0xff000000u, "Text touched a pixel outside the glyph");
        expect(pixels[8] == 0xff000000u, "Text draw offset changed");
        return pixels[9];
    };
    const auto pixel = drawPixel({255, 255, 255, 255});
    expect((pixel >> 24) >= 254, "Destination alpha differs beyond SDL integer rounding");
    for (unsigned shift : {0u, 8u, 16u}) {
        const int channel = (pixel >> shift) & 255;
        const int source = (font.layers()[0].atlas.pixels[0] >> shift) & 255;
        const int expected = source * 70 / 255;
        expect(channel >= expected - 1 && channel <= expected + 1, "Font mask alpha blending differs");
    }
    const auto faded = drawPixel({255, 255, 255, 128});
    expect((faded & 255) < (pixel & 255), "Text opacity modulation was ignored");
    expect(drawPixel({255, 255, 255, 255}) == pixel, "Text opacity was not reset between draws");
    text.draw(layout, -10, -10); // SDL clipping must accept partially or fully offscreen glyphs.
}

void testFonts(const std::filesystem::path& fixtures, const std::filesystem::path& parent)
{
    TestDirectory directory(parent);
    const auto data = directory.path / "DaTa";
    const auto images = directory.path / "ImAgEs";
    std::filesystem::create_directory(data);
    std::filesystem::create_directory(images);
    std::filesystem::copy_file(fixtures / "base.png", images / "Atlas.PNG");
    std::filesystem::copy_file(fixtures / "mask.png", images / "_Atlas.png");
    const std::string descriptor = R"font(
        # A quoted hash is a glyph. Comments outside values are skipped.
        Define Characters ('A', 'B', ' ', '\\', '"', "'", '#');
        Define Widths (3, 4, 2, 1, 1, 1, 1);
        Define Rectangles ((0,0,1,1), (0,0,1,1), (0,0,0,0),
                           (0,0,1,1), (0,0,1,1), (0,0,1,1), (0,0,1,1));
        CreateLayer Main;
        LayerSetImage Main '../images/atlas';
        LayerSetAscent Main 1;
        LayerSetCharWidths Main Characters Widths;
        LayerSetImageMap Main Characters Rectangles;
        LayerSetSpacing Main 1;
        LayerSetKerningPairs Main ('AB') (-1);
        LayerSetCharOffsets Main ('A') ((1,0));
        LayerSetOffset Main (2,1);
        LayerSetLineSpacingOffset Main 2;
        SetCharMap ('a', 'b') ('A', 'B');
    )font";
    const std::string plain = R"font(
        cReAtElAyEr Main;
        LayerSetImage main '../IMAGES/ATLAS';
        LayerSetAscent Main 1;
        LayerSetCharWidths Main ('A') (1);
        LayerSetImageMap Main ('A') ((0,0,1,1));
    )font";
    writeText(data / "Font.txt", std::string("\xef\xbb\xbf") + descriptor);
    writeText(data / "Plain.txt", plain);
    writeText(data / "Bad.txt", "");
    ImageLoader resources(directory.path);
    const auto font = BitmapFont::load(resources, "DATA\\FONT.TXT");
    expect(font.ascent() == 1 && font.height() == 1 && font.lineSpacing() == 3, "Font metrics differ");
    expect(font.charAdvance('a') == 3 && font.charAdvance('B', 'a') == 4,
        "Character remap, spacing, or kerning differs");
    const auto pair = font.layout("aB");
    expect(pair.width == 7 && pair.height == 1 && pair.glyphs.size() == 2, "Pair layout differs");
    expect(pair.glyphs[0].destination.x == 3 && pair.glyphs[0].destination.y == 1,
        "Baseline and character offsets differ");
    expect(pair.glyphs[1].destination.x == 5, "Glyph advance must be independent of image width");
    expect(font.layout("\\\"'#").glyphs.size() == 4, "Quoted and escaped font characters changed");
    const auto wrapped = font.layout("A B", 6);
    expect(wrapped.width == 4 && wrapped.lines == 2 && wrapped.height == 4,
        "Word wrap or interline spacing differs");
    expect(wrapped.glyphs[1].destination.y == 4, "Wrapped baseline differs");
    const auto centered = font.layoutCentered("A\n\nAB",20);
    expect(centered.width == 20 && centered.height == 7 && centered.lines == 3 &&
        centered.lineWidths == std::vector<int>({3,0,7}),"Centered text lost its individual line widths or empty line");
    expect(centered.glyphs[0].destination.x == 11 && centered.glyphs[1].destination.x == 9 &&
        centered.glyphs[2].destination.x == 11 && centered.glyphs[1].line == 2,
        "Centering did not preserve glyph offsets and kerning on each line");
    expectFailure([&] { font.layoutCentered("A",0); }, "positive");
    expect(font.layout("AB", 1).lines == 2, "A wide glyph must consume input during wrapping");
    expect(font.layout("A\r\nB\n").lines == 3, "CRLF or trailing newline handling differs");
    expect(font.layout("\n\n").lines == 3, "Empty lines disappeared");
    expect(font.layout("").lines == 0, "Empty text must not add a line");
    expect(font.layout("~").width == 0 && font.layout("~").glyphs.empty(),
        "Missing glyphs must retain the original zero-width behavior");
    expectFailure([&] { font.layout("A", -1); }, "nonnegative");

    const auto invalid = [&](const std::string& source, const char* expected) {
        writeText(data / "Bad.txt", source);
        expectFailure([&] { BitmapFont::load(resources, "data/bad.txt"); }, expected);
    };
    auto withoutTerminator = plain;
    withoutTerminator.erase(withoutTerminator.find_last_of(';'));
    writeText(data / "Bad.txt", withoutTerminator);
    expect(BitmapFont::load(resources, "data/bad.txt").layout("A").width == 1,
        "The original parser accepts a complete final command without a semicolon");
    ParserProbe fileParser;
    expect(fileParser.LoadDescriptor((data / "Plain.txt").u8string()), "File descriptor entry point failed");
    expect(fileParser.lines.size() == 5, "File descriptor command count differs");
    expect(!fileParser.LoadDescriptor((data / "missing.txt").u8string()), "Missing descriptor file accepted");
    invalid("Define X ('A';", "Unterminated List");
    invalid("Define X 'unterminated;", "Unterminated Single Quotes");
    invalid("", "no layers");
    invalid("LayerSetAscent Missing 1;", "Unknown font layer");
    invalid(plain + "CreateLayer MAIN;", "Duplicate font layer");
    invalid(plain + "LayerUnsupported Main 1;", "Unsupported font command");
    invalid(plain + "LayerSetCharWidths Main ('A', 'B') (1);", "list size");
    invalid(plain + "LayerSetCharWidths Main ('A') (wrong);", "Invalid integer");
    invalid(plain + "LayerSetImageMap Main ('A') ((1,0,1,1));", "outside the font atlas");
    invalid(plain + "SetCharMap ('ab') ('A');", "one byte");
    invalid(plain + "LayerSetImage Main '../images/missing';", "No decodable");
    writeText(data / "Bad.txt", descriptor + "LayerSetKerningPairs Main ('AB') (255);");
    const auto byteKerning = BitmapFont::load(resources, "data/bad.txt");
    expect(byteKerning.layout("AB").width == 7, "Kerning must retain the original signed-byte interpretation");
    testDrawing(BitmapFont::load(resources, "data/plain.txt"));
}

} // namespace

int main(int argc, char** argv)
{
    SDL_SetMainReady();
    if (SDL_Init(0) != 0) {
        std::cerr << SDL_GetError() << '\n';
        return 1;
    }
    int result = 1;
    try {
        expect(argc == 3, "Expected fixture source and temporary parent directory");
        testProperties();
        testDescriptorParser();
        testFonts(std::filesystem::u8path(argv[1]), std::filesystem::u8path(argv[2]));
        std::cout << "Font metrics, layout, properties and SDL blending tests passed\n";
        result = 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
    }
    SDL_Quit();
    return result;
}
