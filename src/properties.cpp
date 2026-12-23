#include "properties.h"

#include <tinyxml2.h>

#include <array>
#include <charconv>
#include <cstdint>
#include <stdexcept>
#include <utility>

namespace {

void appendUtf8(std::string& output, std::uint32_t codepoint)
{
    if (codepoint == 0 || codepoint > 0x10ffff || (codepoint >= 0xd800 && codepoint <= 0xdfff)) {
        throw std::runtime_error("Invalid Unicode character reference in properties");
    }
    if (codepoint < 0x80) {
        output += static_cast<char>(codepoint);
    } else if (codepoint < 0x800) {
        output += static_cast<char>(0xc0 | (codepoint >> 6));
        output += static_cast<char>(0x80 | (codepoint & 0x3f));
    } else if (codepoint < 0x10000) {
        output += static_cast<char>(0xe0 | (codepoint >> 12));
        output += static_cast<char>(0x80 | ((codepoint >> 6) & 0x3f));
        output += static_cast<char>(0x80 | (codepoint & 0x3f));
    } else {
        output += static_cast<char>(0xf0 | (codepoint >> 18));
        output += static_cast<char>(0x80 | ((codepoint >> 12) & 0x3f));
        output += static_cast<char>(0x80 | ((codepoint >> 6) & 0x3f));
        output += static_cast<char>(0x80 | (codepoint & 0x3f));
    }
}

std::string decodeEntities(std::string_view text)
{
    constexpr std::array<std::pair<std::string_view, char>, 7> entities = {{
        {"amp", '&'}, {"lt", '<'}, {"gt", '>'}, {"quot", '"'},
        {"apos", '\''}, {"nbsp", ' '}, {"cr", '\n'}
    }};
    std::string output;
    for (std::size_t position = 0; position < text.size(); ++position) {
        if (text[position] != '&') {
            output += text[position];
            continue;
        }
        const auto end = text.find(';', position + 1);
        if (end == std::string_view::npos) {
            throw std::runtime_error("Unterminated entity in properties");
        }
        auto entity = text.substr(position + 1, end - position - 1);
        bool decoded = false;
        for (const auto& entry : entities) {
            if (entity == entry.first) {
                output += entry.second;
                decoded = true;
                break;
            }
        }
        if (!decoded && !entity.empty() && entity.front() == '#') {
            entity.remove_prefix(1);
            int base = 10;
            if (!entity.empty() && entity.front() == 'x') {
                base = 16;
                entity.remove_prefix(1);
            }
            std::uint32_t codepoint = 0;
            const auto result = std::from_chars(entity.data(), entity.data() + entity.size(), codepoint, base);
            if (result.ec != std::errc{} || result.ptr != entity.data() + entity.size()) {
                throw std::runtime_error("Invalid character reference in properties");
            }
            appendUtf8(output, codepoint);
            decoded = true;
        }
        if (!decoded) {
            throw std::runtime_error("Unsupported property entity: " + std::string(entity));
        }
        position = end;
    }
    return output;
}

std::string elementText(const tinyxml2::XMLElement& element)
{
    std::string text;
    for (const auto* node = element.FirstChild(); node; node = node->NextSibling()) {
        if (const auto* value = node->ToText()) {
            text += value->CData() ? value->Value() : decodeEntities(value->Value());
        } else if (!node->ToComment()) {
            throw std::runtime_error("Unexpected child in text property");
        }
    }
    return text;
}

} // namespace

Properties Properties::parse(std::string_view xml)
{
    // Collapse source whitespace before decoding legacy &cr; and &nbsp; entities.
    tinyxml2::XMLDocument document(false, tinyxml2::COLLAPSE_WHITESPACE);
    if (document.Parse(xml.data(), xml.size()) != tinyxml2::XML_SUCCESS) {
        throw std::runtime_error(std::string("Properties XML: ") + document.ErrorStr());
    }
    const auto* root = document.RootElement();
    if (!root || std::string_view(root->Name()) != "Properties" || root->NextSiblingElement()) {
        throw std::runtime_error("Expected a single Properties root element");
    }
    Properties properties;
    for (const auto* node = root->FirstChild(); node; node = node->NextSibling()) {
        if (node->ToComment()) {
            continue;
        }
        const auto* element = node->ToElement();
        if (!element) {
            throw std::runtime_error("Unexpected text in Properties");
        }
        const char* attribute = element->Attribute("id");
        if (!attribute || *attribute == '\0') {
            throw std::runtime_error("Property has no id");
        }
        const auto id = decodeEntities(attribute);
        const std::string_view type(element->Name());
        if (type == "String") {
            properties.strings_.insert_or_assign(id, elementText(*element));
        } else if (type == "StringArray") {
            std::vector<std::string> values;
            for (const auto* node = element->FirstChild(); node; node = node->NextSibling()) {
                if (const auto* item = node->ToElement()) {
                    if (std::string_view(item->Name()) != "String") {
                        throw std::runtime_error("StringArray contains a non-String element");
                    }
                    values.push_back(elementText(*item));
                } else if (!node->ToComment()) {
                    throw std::runtime_error("Unexpected text in StringArray");
                }
            }
            // The original inserts arrays, while scalar strings overwrite earlier values.
            properties.arrays_.emplace(id, std::move(values));
        } else {
            throw std::runtime_error("Unsupported text property type: " + std::string(type));
        }
    }
    return properties;
}

const std::string& Properties::string(const std::string& id) const
{
    const auto found = strings_.find(id);
    if (found == strings_.end()) {
        throw std::runtime_error("String property was not found: " + id);
    }
    return found->second;
}

const std::vector<std::string>& Properties::stringArray(const std::string& id) const
{
    const auto found = arrays_.find(id);
    if (found == arrays_.end()) {
        throw std::runtime_error("String array property was not found: " + id);
    }
    return found->second;
}
