#pragma once
#include <filesystem>

enum class PortSaveMode { Stomped, TimeTrial, Endless, Fossil };
// Selects the codec only. The selected reader validates the full file.
PortSaveMode readPortSaveMode(const std::filesystem::path& path);
