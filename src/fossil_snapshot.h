#pragma once
#include "fossil_runtime.h"
#include "fossil_museum.h"
#include "inchy_announcer_state.h"
#include "image_loader.h"
#include <filesystem>
#include <memory>
#include <optional>

struct NativeFossilSave;
// Campaign ownership belongs to the Session, independently of the selected
// field image during a deferred width/alpha transition. No Museum widget or
// captured input is stored here.
struct FossilCampaignState {
    FossilMuseumCollection collection;
    std::optional<std::pair<int,unsigned>> pendingMaskCommit;
    int savedPage=0;
    bool firstMusicStarted=false;
    std::optional<FossilMuseumState> museum;
    bool closePending=false;
};
// DYNFOS01 version 2; version 1 remains readable/writable when no new charge
// controller is active. SDL/audio bindings are not part of either payload.
struct FossilSnapshot {
    int mode=0; // 0 Strategic, 1 Panic; native ordinary difficulty is always2.
    std::vector<std::uint8_t> state;
    std::string description;
    std::optional<Image> thumbnail;
    unsigned stateVersion=2;
};
struct RestoredFossil {
    std::unique_ptr<FossilRuntime> game;
    std::shared_ptr<ComboAnnouncements> sidebarActor;
    std::int32_t scoreTag=0;
    FossilCampaignState campaign;
};
FossilSnapshot captureFossil(const FossilRuntime&,const std::shared_ptr<ComboAnnouncements>&,
    std::int32_t scoreTag,const FossilCampaignState&,unsigned stateVersion=2);
RestoredFossil restoreFossil(const FossilSnapshot&);
void saveFossil(const std::filesystem::path&,const FossilSnapshot&);
FossilSnapshot readFossil(const std::filesystem::path&);
RestoredFossil importNativeFossil(const NativeFossilSave&,
    const std::function<FossilFragmentMask(const FossilRoundConfig&)>& maskFactory,
    const std::function<FossilMuseumState::Label(const std::string&)>& labelResolver = {});
