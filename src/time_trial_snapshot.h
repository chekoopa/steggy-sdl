#pragma once
#include "time_trial_runtime.h"
#include "inchy_announcer_state.h"
#include "image_loader.h"
#include <filesystem>
#include <memory>
#include <optional>

struct NativeTimeTrialSave;
// Port-only DYNTTR01 format, version 1. Native SAV is imported separately.
struct TimeTrialSnapshot {
    int difficulty = 1;
    std::vector<std::uint8_t> state;
    std::string description;
    std::optional<Image> thumbnail;
};
struct RestoredTimeTrial {
    std::unique_ptr<TimeTrialRuntime> game;
    std::shared_ptr<ComboAnnouncements> sidebarActor;
    std::int32_t scoreTag = 0;
};
TimeTrialSnapshot captureTimeTrial(const TimeTrialRuntime& game,
    const std::shared_ptr<ComboAnnouncements>& sidebarActor, std::int32_t scoreTag);
RestoredTimeTrial restoreTimeTrial(const TimeTrialSnapshot& snapshot);
void saveTimeTrial(const std::filesystem::path& path, const TimeTrialSnapshot& snapshot);
TimeTrialSnapshot readTimeTrial(const std::filesystem::path& path);
RestoredTimeTrial importNativeTimeTrial(const NativeTimeTrialSave& save);
