#pragma once

#include <map>
#include <string>
#include <string_view>
#include <vector>

class Properties {
public:
    static Properties parse(std::string_view xml);

    const std::string& string(const std::string& id) const;
    const std::vector<std::string>& stringArray(const std::string& id) const;
    std::size_t stringCount() const { return strings_.size(); }
    std::size_t arrayCount() const { return arrays_.size(); }

private:
    std::map<std::string, std::string> strings_;
    std::map<std::string, std::vector<std::string>> arrays_;
};
