#pragma once
#include "endless_runtime.h"
#include "inchy_announcer_state.h"
#include "image_loader.h"
#include <filesystem>
#include <memory>
#include <optional>
struct NativeEndlessSave;
struct EndlessSnapshot {
    int difficulty=1;
    std::vector<std::uint8_t> state;
    std::string description;
    std::optional<Image> thumbnail;
    unsigned stateVersion=1;
};
struct RestoredEndless {
    std::unique_ptr<EndlessRuntime> game;
    std::shared_ptr<ComboAnnouncements> sidebarActor;
    std::int32_t scoreTag=0;
};
EndlessSnapshot captureEndless(const EndlessRuntime&,const std::shared_ptr<ComboAnnouncements>&,std::int32_t scoreTag);
RestoredEndless restoreEndless(const EndlessSnapshot&);
void saveEndless(const std::filesystem::path&,const EndlessSnapshot&);
EndlessSnapshot readEndless(const std::filesystem::path&);
RestoredEndless importNativeEndless(const NativeEndlessSave&);
