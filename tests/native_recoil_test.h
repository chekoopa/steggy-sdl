#pragma once
// Reuses the terminal fixture's copied resources; original data stays read-only.
void testNativeRecoil(SDL_Renderer* renderer, NativeStompedSave base, const std::filesystem::path& directory,
    const std::filesystem::path& parent, int difficulty)
{
    using namespace native_fixture;
    const ImageLoader resources(directory);
    const auto import = [&](const NativeStompedSave& s) { return importNativeStomped(renderer,7,resources,NativeStompedSave::parse(encode(s))); };
    const auto project = [&](const ImportedStompedGame& game) {
        std::optional<NativeSavePresentation> context;
        if (game.board->pressure().phase() == StompedPressure::Phase::GameOver) { context = NativeSavePresentation{game.gameOverTicks,game.resultOffset}; }
        return captureNativeStomped(*game.board,resources,game.resource,game.difficulty,"Recoil",base.thumbnail,12345,context);
    };
    const auto write = [&](const std::filesystem::path& path, const NativeStompedSave& s) {
        const auto bytes = encode(s); std::ofstream out(path,std::ios::binary);
        out.write(reinterpret_cast<const char*>(bytes.data()),std::streamsize(bytes.size())); expect(bool(out),"Could not write recoil input fixture");
    };
    auto active = base;
    active.game.words[304] = active.game.words[305] = active.game.words[306] = 0;
    active.grid.serializedTail[29] = 0;
    std::fill(active.grid.serializedTail.begin()+12,active.grid.serializedTail.begin()+22,0);
    active.grid.originY = 25; active.game.words[920] = 2;
    active.game.words[312] = std::uint32_t(-7); active.game.words[316] = std::uint32_t(-50);
    auto latent = import(active);
    const auto snapshot = captureStomped(*latent.board,resources,latent.resource,latent.difficulty);
    expect(snapshot.stateVersion == 11,"Recoil was written using the old DSV schema");
    saveStomped(directory/"recoil.dsv",snapshot);
    auto restored = restoreStomped(renderer,7,resources,readStomped(directory/"recoil.dsv"));
    expect(restored->gameOverRecoil().x == -7 && restored->gameOverRecoil().y == -50,"Latent recoil did not survive DSV 11");
    bool rejected = false; try { captureStomped(*latent.board,resources,latent.resource,latent.difficulty,10); } catch (const std::exception&) { rejected = true; }
    expect(rejected,"Legacy DSV silently discarded latent recoil");
    const auto wire = project(latent);
    expect(wire.game.integer(312) == -7 && wire.game.integer(316) == -50,"Native export discarded signed recoil");
    clearFrame(renderer); latent.board->draw();
    expect(latent.board->fieldDrawOffset().x == 0 && latent.board->fieldDrawOffset().y == 0 &&
        latent.board->gameOverRecoil().x == -7 && latent.board->gameOverRecoil().y == -50,"Playing Draw applied or decayed latent recoil");
    auto zero = active; zero.game.words[312] = zero.game.words[316] = 0;
    auto old = import(zero);
    const auto v10 = captureStomped(*old.board,resources,old.resource,old.difficulty,10);
    auto migrated = restoreStomped(renderer,7,resources,v10);
    expect(migrated->gameOverRecoil().x == 0 && migrated->gameOverRecoil().y == 0,"DSV 10 did not migrate to zero recoil");
    auto crushing = base; crushing.game.words[305] = 0; crushing.game.words[312] = std::uint32_t(-7); crushing.game.words[316] = std::uint32_t(-50);
    auto natural = import(crushing); natural.board->update();
    expect(natural.board->pressure().phase() == StompedPressure::Phase::GameOver && natural.board->gameOverRecoil().x == -7 &&
        natural.board->gameOverRecoil().y == 60,"Game Over did not set Y=60 while preserving X");
    natural.board->update(); expect(natural.board->gameOverRecoil().y == 60,"Update changed recoil");
    auto bomb = base; bomb.flights = {flight(0,0,250,510,0,-1)};
    auto late = import(bomb);
    for (unsigned tick = 0; tick < 5; ++tick) { late.board->update(); }
    expect(late.board->flyingEggs() == 0 && late.board->gameOverRecoil().y == -50,"Late empty Game Over bomb did not set recoil");
    for (const auto initial : {SDL_Point{-7,60},SDL_Point{7,-50},SDL_Point{-1,1},SDL_Point{0,0}}) {
        auto s = base; s.game.words[312] = std::uint32_t(initial.x); s.game.words[316] = std::uint32_t(initial.y);
        auto game = import(s); game.board->handleEvent(key(SDLK_ESCAPE),true);
        for (unsigned tick = 0; tick < 10; ++tick) { game.board->update(); }
        expect(game.board->gameOverRecoil().x == initial.x && game.board->gameOverRecoil().y == initial.y,"Paused Update changed recoil");
        int x = initial.x, y = initial.y;
        for (unsigned frame = 0; frame < 9; ++frame) {
            auto expectedMT = *game.board->visualRandom(); clearFrame(renderer); game.board->draw();
            expect(game.board->fieldDrawOffset().x == x && game.board->fieldDrawOffset().y == y,"Draw did not apply recoil before decay");
            x /= 2; y /= 2; const auto saved = project(game);
            expect(saved.game.integer(312) == x && saved.game.integer(316) == y,"Draw did not halve signed recoil toward zero");
            auto actualMT = *game.board->visualRandom(); expect(actualMT.Next() == expectedMT.Next(),"Recoil Draw consumed shake MT");
            if (frame == 2) {
                auto resumed = import(saved);
                expect(resumed.board->gameOverRecoil().x == x && resumed.board->gameOverRecoil().y == y,"Recoil changed after native reload");
            }
        }
    }
    for (int bad : {-10001,10001}) {
        auto s = base; s.game.words[312] = std::uint32_t(bad);
        rejected = false; try { import(s); } catch (const std::exception&) { rejected = true; }
        expect(rejected,"Out-of-range recoil was accepted");
    }
    const auto overlap = resources.load("images/menuoverlap");
    const auto covered = [&](int x, int y) { x -= 150; return x >= 0 && x < overlap.width && y >= 0 && y < overlap.height && (overlap.pixels[y*overlap.width+x]>>24) != 0; };
    for (bool results : {false,true}) {
        auto shifted = base; shifted.game.words[306] = results; shifted.game.words[308] = results ? 0 : 350;
        shifted.game.words[456] = results ? 0 : std::uint32_t(-480); shifted.game.words[320] = 255;
        shifted.game.words[312] = std::uint32_t(-3); shifted.game.words[316] = 60;
        auto steady = shifted; steady.game.words[312] = steady.game.words[316] = 0;
        write(directory/"recoil-shifted.sav",shifted); write(directory/"recoil-steady.sav",steady);
        const ImageLoader cases(directory);
        TitlePreview host(renderer,7,cases,"properties/default.xml"), reference(renderer,7,cases,"properties/default.xml");
        host.loadNativeSave("recoil-shifted.sav"); reference.loadNativeSave("recoil-steady.sav");
        *host.board()->visualRandom() = Sexy::LegacyMTRand(12345); *reference.board()->visualRandom() = Sexy::LegacyMTRand(12345);
        std::vector<std::uint32_t> fixed(640*480), pixels(fixed.size());
        clearFrame(renderer); reference.draw(); expect(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,fixed.data(),640*4) == 0,SDL_GetError());
        for (unsigned frame = 0; frame < 8; ++frame) {
            clearFrame(renderer); host.draw(); expect(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),640*4) == 0,SDL_GetError());
            const auto offset = host.board()->fieldDrawOffset(); unsigned compared = 0;
            const auto replay = [&](int x, int y) { const auto b = host.endScreen() ? host.endScreen()->replayBounds() : SDL_Rect{}; return x >= b.x && x < b.x+b.w && y >= b.y && y < b.y+b.h; };
            for (int y = 0; y < 480; ++y) { for (int x = 0; x < 150; ++x) { expect(pixels[y*640+x] == fixed[y*640+x],"Recoil changed the sidebar"); } }
            for (int y = 65; y < 470; ++y) { for (int x = 160; x < 630; ++x) {
                const int sx = x-offset.x, sy = y-offset.y;
                if (sx < 150 || sx >= 640 || sy < 0 || sy >= 480 || covered(x,y) || covered(sx,sy) || replay(x,y) || replay(sx,sy)) { continue; }
                expect(pixels[y*640+x] == fixed[sy*640+sx],"Recoil did not translate a game layer, Inchy, GameOver or results"); ++compared;
            } }
            expect(compared > 10000,"Recoil pixel comparison had insufficient coverage");
            if (results) { for (int y = 390; y < 420; ++y) { for (int x = 500; x < 580; ++x) {
                expect(pixels[y*640+x] == fixed[y*640+x],"Recoil moved the Replay button");
            } } }
            if (frame == 0 && difficulty == 1) {
                auto* surface = SDL_CreateRGBSurfaceWithFormatFrom(pixels.data(),640,480,32,640*4,SDL_PIXELFORMAT_ARGB8888);
                expect(surface != nullptr,SDL_GetError());
                const int result = SDL_SaveBMP(surface,(parent/(results ? "recoil-results.bmp" : "recoil-gameover.bmp")).u8string().c_str()); SDL_FreeSurface(surface);
                expect(result == 0,SDL_GetError());
            }
        }
    }
    {
        // A sliding results panel lets even the normal +60 recoil overlap Inchy
        // and Replay. Replay must cover Inchy; the panel itself stays behind it.
        auto s = base; s.game.words[306] = 1; s.game.words[308] = 0;
        s.game.words[456] = std::uint32_t(-235); s.game.words[312] = 0; s.game.words[316] = 60;
        write(directory/"replay-overlap.sav",s); const ImageLoader cases(directory);
        TitlePreview host(renderer,7,cases,"properties/default.xml"); host.loadNativeSave("replay-overlap.sav");
        std::vector<std::uint32_t> pixels(640*480), expected(pixels.size());
        clearFrame(renderer); host.draw(); expect(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),640*4) == 0,SDL_GetError());
        const auto bounds = host.endScreen()->replayBounds();
        const auto properties = Properties::parse(cases.readText("properties/default.xml"));
        StompedEndScreen reference(renderer,7,cases,properties,host.endScreen()->stats(),host.scores().tables[0],-235);
        clearFrame(renderer); reference.drawReplay();
        expect(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,expected.data(),640*4) == 0,SDL_GetError());
        const auto button = cases.load("images/largedbutton"), inchy = cases.load("images/inchy-large");
        unsigned intersection = 0;
        for (int y = 0; y < button.height; ++y) { for (int x = 0; x < button.width; ++x) {
            if ((button.pixels[y*button.width+x]>>24) != 255) { continue; }
            const int sx = bounds.x+x, sy = bounds.y+y;
            expect(pixels[sy*640+sx] == expected[sy*640+sx],"Large Inchy covered Replay during results recoil");
            const int ix = sx-190, iy = sy-120; // Pose 350, body 0; current-frame recoil (0,60).
            if (ix >= 0 && ix < 162 && iy >= 0 && iy < 158) {
                const auto body = inchy.pixels[iy*inchy.width+ix];
                if ((body>>24) == 255 && body != expected[sy*640+sx]) { ++intersection; }
            }
        } }
        expect(intersection > 500,"Replay/Inchy fixture did not cover a visible overlap");
        if (difficulty == 1) {
            auto* surface = SDL_CreateRGBSurfaceWithFormatFrom(pixels.data(),640,480,32,640*4,SDL_PIXELFORMAT_ARGB8888);
            expect(surface != nullptr,SDL_GetError());
            const int result = SDL_SaveBMP(surface,(parent/"replay-over-inchy.bmp").u8string().c_str()); SDL_FreeSurface(surface);
            expect(result == 0,SDL_GetError());
        }
    }
    if (difficulty == 1) { saveStomped(parent/"native-recoil-latent.dsv",snapshot); write(parent/"native-recoil-latent.sav",wire); }
    std::cout << "Native signed recoil, Draw decay, natural loss/bomb, DSV 10/11, layers and fixed Replay passed\n";
}
