#include "port_save.h"
#include <array>
#include <fstream>
#include <stdexcept>
#include <string>

PortSaveMode readPortSaveMode(const std::filesystem::path& path)
{
    std::ifstream input(path,std::ios::binary);
    std::array<char,8> magic{};
    if(!input.read(magic.data(),std::streamsize(magic.size()))) { throw std::runtime_error("Could not read port save header"); }
    const std::string type(magic.begin(),magic.end());
    if(type=="DYNSTP01") { return PortSaveMode::Stomped; }
    if(type=="DYNTTR01") { return PortSaveMode::TimeTrial; }
    if(type=="DYNEND01") { return PortSaveMode::Endless; }
    if(type=="DYNFOS01") { return PortSaveMode::Fossil; }
    throw std::runtime_error("Unsupported port save type");
}
