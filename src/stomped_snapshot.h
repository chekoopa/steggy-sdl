#pragma once
#include "stomped_board_preview.h"
#include <filesystem>

struct NativeStompedSave;
struct ImportedStompedGame {
    std::string resource;
    int difficulty;
    std::unique_ptr<StompedBoardPreview> board;
    unsigned gameOverTicks = 0; // Elapsed part of the native 350-tick result delay.
    std::optional<int> resultOffset; // Native game+456, only when game+306 is set.
};
ImportedStompedGame importNativeStomped(SDL_Renderer* renderer, Uint32 windowId,
    const ImageLoader& resources, const NativeStompedSave& save);

// Port format; deliberately distinct from the original SLOTn.SAV files.
struct StompedSnapshot {
    std::string resource;
    int difficulty = 1;
    std::uint64_t resourceStamp = 0;
    std::vector<std::uint8_t> state;
    unsigned stateVersion = 11;
    std::string description;
    std::optional<Image> thumbnail;
};
StompedSnapshot captureStomped(const StompedBoardPreview& board, const ImageLoader& resources,
    const std::string& resource, int difficulty, unsigned stateVersion = 11);
std::unique_ptr<StompedBoardPreview> restoreStomped(SDL_Renderer* renderer, Uint32 windowId,
    const ImageLoader& resources, const StompedSnapshot& snapshot);
void saveStomped(const std::filesystem::path& path, const StompedSnapshot& snapshot);
StompedSnapshot readStomped(const std::filesystem::path& path);
// Game Over timing and result-panel position belong to the app controller,
// not the board. Native export requires them explicitly for this phase.
struct NativeSavePresentation {
    unsigned gameOverTicks = 0;
    std::optional<int> resultOffset;
};
// Stomped wire projection, including native reload semantics for flash/loss.
// writeNewNativeStomped rejects open results: the original loader crashes.
// SAV reseeds RNG and
// reconstructs unsaved decorative state, as the original loader does.
NativeStompedSave captureNativeStomped(const StompedBoardPreview& board, const ImageLoader& resources,
    const std::string& resource, int difficulty, const std::string& description, const Image& thumbnail,
    std::uint32_t reloadSeed, std::optional<NativeSavePresentation> presentation = {});
