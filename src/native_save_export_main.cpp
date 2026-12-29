#include "stomped_snapshot.h"
#include "native_stomped_save.h"
#include <SDL.h>
#include <charconv>
#include <chrono>
#include <iostream>

int main(int argc, char** argv)
{
    try {
        std::filesystem::path data = "data-original", input, output;
        std::uint32_t seed = 0;
        bool suppliedSeed = false;
        for (int i = 1; i < argc; ++i) {
            const std::string option = argv[i];
            if (i+1 >= argc) { throw std::runtime_error("Expected a value after "+option); }
            const std::string value = argv[++i];
            if (option == "--data-dir") { data = std::filesystem::u8path(value); }
            else if (option == "--input") { input = std::filesystem::u8path(value); }
            else if (option == "--output") { output = std::filesystem::u8path(value); }
            else if (option == "--seed") {
                suppliedSeed = true;
                const auto parsed = std::from_chars(value.data(),value.data()+value.size(),seed);
                if (parsed.ec != std::errc{} || parsed.ptr != value.data()+value.size()) { throw std::runtime_error("Invalid uint32 reload seed"); }
            } else { throw std::runtime_error("Unknown export option "+option); }
        }
        if (input.empty() || output.empty()) { throw std::runtime_error("Usage: dynomite-sav-export --input FILE.dsv --output NEW.sav [--data-dir PATH] [--seed UINT32]"); }
        if (!suppliedSeed) { seed = std::uint32_t(std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count()); }
        SDL_SetMainReady(); if (SDL_Init(0) != 0) { throw std::runtime_error(SDL_GetError()); }
        struct Quit { ~Quit() { SDL_Quit(); } } quit;
        std::unique_ptr<SDL_Surface,decltype(&SDL_FreeSurface)> surface(SDL_CreateRGBSurfaceWithFormat(0,640,480,32,SDL_PIXELFORMAT_ARGB8888),SDL_FreeSurface);
        if (!surface) { throw std::runtime_error(SDL_GetError()); }
        std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)> renderer(SDL_CreateSoftwareRenderer(surface.get()),SDL_DestroyRenderer);
        if (!renderer) { throw std::runtime_error(SDL_GetError()); }
        const ImageLoader resources(data); const auto snapshot = readStomped(input);
        auto board = restoreStomped(renderer.get(),7,resources,snapshot);
        Image thumbnail;
        if (snapshot.thumbnail) { thumbnail = *snapshot.thumbnail; }
        else {
            // Draw a clone: a preview must not advance the exported app MT.
            auto preview = restoreStomped(renderer.get(),7,resources,snapshot); preview->draw();
            std::vector<std::uint32_t> pixels(640*480);
            if (SDL_RenderReadPixels(renderer.get(),nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),640*4) != 0) { throw std::runtime_error(SDL_GetError()); }
            thumbnail = {60,60,std::vector<std::uint32_t>(3600)};
            for (int y = 0; y < 60; ++y) { for (int x = 0; x < 60; ++x) {
                thumbnail.pixels[y*60+x] = pixels[int((y+.5)*480/60)*640+150+int((x+.5)*490/60)]|0xff000000u;
            } }
        }
        const auto save = captureNativeStomped(*board,resources,snapshot.resource,snapshot.difficulty,
            snapshot.description.empty() ? "Saved Game" : snapshot.description,thumbnail,seed);
        writeNewNativeStomped(output,save);
        std::cout << "Created " << output.u8string() << "; round " << save.game.integer(1464) << ", score " << save.game.integer(568)
            << ". Original SAV reload reseeds RNG and reconstructs unsaved decorative state.\n";
        return 0;
    } catch (const std::exception& e) { std::cerr << "SAV export: " << e.what() << '\n'; return 1; }
}
