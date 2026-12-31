#include "stomped_snapshot.h"
#include <chrono>
#include <fstream>
#include <iostream>
#include <memory>

namespace {
void expect(bool value, const char* message) { if (!value) { throw std::runtime_error(message); } }
struct Directory {
    std::filesystem::path path;
    explicit Directory(const std::filesystem::path& parent)
        : path(parent/("snapshot-test-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())))
        { expect(std::filesystem::create_directory(path),"Could not create snapshot test directory"); }
    ~Directory() { std::error_code error; std::filesystem::remove_all(path,error); }
};
std::vector<std::uint8_t> read(const std::filesystem::path& path)
{
    std::ifstream input(path,std::ios::binary);
    return {std::istreambuf_iterator<char>(input),{}};
}
void write(const std::filesystem::path& path, const std::vector<std::uint8_t>& bytes)
{
    std::ofstream output(path,std::ios::binary); output.write(reinterpret_cast<const char*>(bytes.data()),std::streamsize(bytes.size()));
}
void actorState(const ImageLoader& resources,SDL_Renderer* renderer) {
    auto actor=std::make_shared<ComboAnnouncements>();
    StompedBoardPreview board(renderer,7,resources,StompedLevels::load(resources,"default.egg"),1,12345);
    board.bindSidebar(actor,board.visualRandom());actor->show(1);for(int i=0;i<7;++i) { actor->update([](unsigned) {}); }
    expect(actor->request(7),"Could not queue actual highest combo speech");
    for(unsigned i=0;i<50+ComboAnnouncements::duration(7)-1;++i) { actor->update([](unsigned) {}); }
    expect(actor->speaking()&&!actor->mouthFinished(),"Legacy fixture did not stop before mouth completion");
    const auto legacy11=captureStomped(board,resources,"default.egg",1,11);auto old=restoreStomped(renderer,7,resources,legacy11);
    expect(!old->announcer().mouthFinished()&&old->announcer().speaking(),"Version11 lost ongoing mouth or invented completion latch");
    const auto legacy1=captureStomped(board,resources,"default.egg",1,1);auto oldest=restoreStomped(renderer,7,resources,legacy1);
    expect(!oldest->announcer().mouthFinished()&&oldest->announcer().caption()==0,"Version1 invented omitted actor state");
    actor->update([](unsigned) {});old->sidebarActor()->update([](unsigned) {});
    expect(actor->mouthFinished()&&old->announcer().mouthFinished()&&!actor->speaking(),"Legacy ongoing mouth failed to complete naturally");
    const auto current=captureStomped(board,resources,"default.egg",1);auto restored=restoreStomped(renderer,7,resources,current);
    expect(current.stateVersion==12&&restored->announcer().mouthFinished()&&restored->announcer().caption()==7,"Version12 lost the next-update completion boundary");
    for(unsigned version=1;version<=11;++version) {
        bool rejected=false;try { captureStomped(board,resources,"default.egg",1,version); } catch(const std::exception&) { rejected=true; }
        expect(rejected,"Legacy writer silently discarded finished pending mouth state");
    }
    unsigned rewards=0;restored->sidebarActor()->update([](unsigned) {},[] { return 0u; },[&] { ++rewards;return false; });
    expect(rewards==1&&restored->announcer().mouthFinished()&&restored->announcer().caption()==0,"Restored completion did not retain the deferred highest reward");
    auto retry=restoreStomped(renderer,7,resources,captureStomped(*restored,resources,"default.egg",1));
    retry->sidebarActor()->update([](unsigned) {},[] { return 0u; },[&] { ++rewards;return true; });
    expect(rewards==2&&!retry->announcer().mouthFinished(),"Round-tripped retry did not consume successful reward once");
}
}
int main(int argc, char** argv)
{
    try {
        expect(argc == 2||argc==3,"Expected build directory and optional original data"); Directory directory(std::filesystem::u8path(argv[1]));
        const auto path = directory.path/"slot.dsv";
        // Envelope tests have no assets. The SDL scenario separately validates simulation payloads.
        StompedSnapshot snapshot{"default.egg",3,1234567,{0,1,2,255},12,{}, {}};
        saveStomped(path,snapshot);
        const auto loaded = readStomped(path);
        expect(loaded.resource == snapshot.resource && loaded.difficulty == 3 && loaded.resourceStamp == 1234567 &&
            loaded.state == snapshot.state,"Portable snapshot envelope did not round-trip");
        for (unsigned version : {1u,2u,3u,4u,5u,6u,7u,8u,9u,10u,11u,12u}) {
            snapshot.stateVersion = version; saveStomped(path,snapshot);
            expect(readStomped(path).stateVersion == version && readStomped(path).state == snapshot.state,
                "Legacy/current envelope version did not round-trip");
        }
        const auto valid = read(path);
        for (unsigned kind = 0; kind < 3; ++kind) {
            auto damaged = valid;
            if (kind == 0) { damaged.resize(10); }
            else if (kind == 1) { damaged[20] ^= 1; }
            else {
                damaged[8] = 13; // Valid integrity stamp, unsupported schema version.
                std::uint64_t stamp = 14695981039346656037ull;
                for (std::size_t i = 0; i < damaged.size()-8; ++i) { stamp = (stamp^damaged[i])*1099511628211ull; }
                for (unsigned i = 0; i < 8; ++i) { damaged[damaged.size()-8+i] = std::uint8_t(stamp>>(i*8)); }
            }
            write(path,damaged); bool failed = false;
            try { readStomped(path); } catch (const std::exception& e) {
                failed = true;
                if (kind == 2) { expect(std::string(e.what()).find("version") != std::string::npos,"Version was not checked after integrity"); }
            }
            expect(failed,"Malformed snapshot envelope was accepted");
        }
        write(path,valid); std::filesystem::create_directory(path.u8string()+".tmp");
        bool failed = false;
        try { snapshot.state.push_back(4); saveStomped(path,snapshot); } catch (const std::exception&) { failed = true; }
        expect(failed && read(path) == valid,"A failed write damaged the previous snapshot");
        snapshot.resource.clear(); failed = false;
        try { saveStomped(path,snapshot); } catch (const std::exception&) { failed = true; }
        expect(failed && read(path) == valid,"Invalid metadata overwrote a valid save");
        if(argc==3) {
            SDL_SetMainReady();expect(SDL_Init(0)==0,SDL_GetError());struct Quit { ~Quit() { SDL_Quit(); } } quit;
            std::unique_ptr<SDL_Surface,decltype(&SDL_FreeSurface)> surface(SDL_CreateRGBSurfaceWithFormat(0,640,480,32,SDL_PIXELFORMAT_ARGB8888),SDL_FreeSurface);expect(bool(surface),SDL_GetError());
            std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)> renderer(SDL_CreateSoftwareRenderer(surface.get()),SDL_DestroyRenderer);expect(bool(renderer),SDL_GetError());
            actorState(ImageLoader(std::filesystem::u8path(argv[2])),renderer.get());
        }
        std::cout << "Snapshot envelope, versioning, integrity and failed replacement passed\n";
        return 0;
    } catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
}
