#pragma once
// Included by ui_bridge_test.cpp after the shared SDL/temporary-resource helpers.
void testNativeTerminalExport(SDL_Renderer* renderer, const ImageLoader& resources, NativeStompedSave source,
    const std::filesystem::path& parent)
{
    using namespace native_fixture;
    source.selectionSeed = 12345;
    auto starting = importNativeStomped(renderer,7,resources,source);
    auto base = captureNativeStomped(*starting.board,resources,starting.resource,starting.difficulty,"Terminal export",source.thumbnail,12345);
    base.grid.serializedTail[23] = 0; base.marks.clear();
    for (auto& cell : base.grid.cells) { cell &= ~0x100u; }
    TestDirectory directory(parent);
    for (const auto* extension : {".jpg",".png",".gif",".txt",".xml"}) {
        for (const auto& name : resources.namesWithExtension(extension)) {
            const auto path = directory.path/std::filesystem::u8path(name); std::filesystem::create_directories(path.parent_path());
            const auto bytes = resources.readBinary(name,32*1024*1024); std::ofstream out(path,std::ios::binary);
            out.write(reinterpret_cast<const char*>(bytes.data()),std::streamsize(bytes.size())); expect(bool(out),"Could not copy terminal test resources");
        }
    }
    {
        std::ofstream out(directory.path/"imported.egg",std::ios::binary);
        out.write(reinterpret_cast<const char*>(base.embedded.data()),std::streamsize(base.embedded.size())); expect(bool(out),"Could not copy terminal EGG");
    }
    const auto capture = [&](const StompedBoardPreview& b, std::optional<NativeSavePresentation> context = {}) {
        return captureNativeStomped(b,resources,starting.resource,starting.difficulty,"Terminal export",source.thumbnail,12345,context);
    };
    for (unsigned kind = 0; kind < 8; ++kind) {
        const std::string label = std::array<const char*,8>{"flash-egg","flash-expiry","flash-entry","crushing","over-start","over-wait","over-last","results"}[kind];
        const auto artifact = "native-terminal-"+label;
        auto s = base;
        if (kind < 3) {
            s.loaded->type = 3; s.loaded->bonus = 0;
            NativeSaveFields f; f.words = {{12,kind == 0 ? 175u : kind == 1 ? 0u : 31u},{16,1},{20,kind == 1 ? 15u : 1u},{24,3}}; s.flash = f;
            if (kind == 2) { s.game.words[912] = 1; s.game.words[176] = 0; s.game.words[1548] = 255; s.game.words[1552] = 3; }
        } else {
            auto& g = s.game; const bool over = kind >= 4, results = kind == 7;
            g.words[304] = 1; g.words[305] = over; g.words[306] = results;
            g.words[308] = kind == 5 ? 176 : kind == 6 ? 1 : results ? 0 : 350;
            g.words[320] = over ? (kind == 4 ? 0u : 254u) : 0u; g.words[456] = std::uint32_t(results ? -235 : -480);
            g.words[568] = 0; g.words[176] = g.words[913] = 1; g.words[912] = g.words[914] = g.words[1568] = g.words[1576] = 0;
            s.loaded.reset(); s.held.reset(); s.thrown.reset(); s.replacing.reset(); s.flash.reset();
            s.sling.words[2724] = s.sling.words[2732] = 0;
            s.grid.cells.fill(0); s.grid.cells[405] = over ? 0x200 : 0x301; s.grid.lastRow = 5; s.grid.originY = over ? 496.f : 200.f;
            s.grid.attachments.clear(); s.marks.clear(); s.effects.clear(); s.scene.clear(); s.popups.clear(); g.words[300] = 0;
            s.grid.serializedTail[12] = 70; s.grid.serializedTail[13] = 1; s.grid.serializedTail[29] = 1;
        }
        auto imported = importNativeStomped(renderer,7,resources,NativeStompedSave::parse(encode(s)));
        if (kind == 0) { imported.board->update(); expect(imported.board->loadedType() == 3,"Flash export fixture never reached the egg phase"); }
        std::optional<NativeSavePresentation> context;
        if (kind >= 4) { context = NativeSavePresentation{imported.gameOverTicks,imported.resultOffset}; }
        const auto cells = imported.board->grid().cells; const auto time = imported.board->gameTime();
        auto visual = *imported.board->visualRandom(); const auto next = visual.Next();
        const auto exported = capture(*imported.board,context);
        visual = *imported.board->visualRandom();
        expect(cells == imported.board->grid().cells && time == imported.board->gameTime() && next == visual.Next(),"Terminal export mutated the board or visual RNG");
        const auto parsed = NativeStompedSave::parse(exported.encode());
        if (kind < 3) {
            expect(parsed.flash && parsed.flash->integer(12) == (kind == 0 ? 174 : kind == 1 ? 0 : 31) &&
                parsed.flash->integer(20) == (kind == 2 ? 1 : 15) && parsed.flash->flag(16) == (kind != 0),"Flash fields lost their phase or boundary clock");
            expect(parsed.loaded->type == (kind == 0 ? 3u : 0u),"Export canonicalized the egg phase before the original loader could read it");
            if (starting.difficulty == 1) { saveStomped(parent/(artifact+".dsv"),captureStomped(*imported.board,resources,starting.resource,starting.difficulty)); }
        } else {
            expect(parsed.grid.serializedTail[29] == 1 && parsed.grid.lastRow == 5 && parsed.grid.cells == s.grid.cells &&
                parsed.game.words.at(304) == 1 && parsed.game.words.at(305) == s.game.words.at(305) && parsed.game.words.at(306) == s.game.words.at(306) &&
                parsed.game.words.at(308) == s.game.words.at(308) && parsed.game.words.at(320) == s.game.words.at(320) && parsed.game.words.at(456) == s.game.words.at(456),
                "Loss export changed destructive geometry, fade, countdown or panel position");
            bool rejected = false; try { captureStomped(*imported.board,resources,starting.resource,starting.difficulty); } catch (const std::exception&) { rejected = true; }
            expect(rejected,"Native export support removed the ordinary DSV defeat guard");
            if (kind >= 4) {
                rejected = false; try { capture(*imported.board); } catch (const std::exception&) { rejected = true; }
                expect(rejected,"Game Over export guessed a missing controller clock");
                for (const auto invalid : {NativeSavePresentation{351,{}},NativeSavePresentation{350,{}},NativeSavePresentation{350,1}}) {
                    rejected = false; try { capture(*imported.board,invalid); } catch (const std::exception&) { rejected = true; }
                    expect(rejected,"Invalid controller clock/panel context reached native export");
                }
            }
        }
        const auto writeFixture = [&](const std::filesystem::path& path, const NativeStompedSave& value) {
            if (!value.game.flag(306)) { writeNewNativeStomped(path,value); return; }
            bool rejected = false; try { writeNewNativeStomped(path,value); } catch (const std::exception&) { rejected = true; }
            expect(rejected && !std::filesystem::exists(path),"Published an open-results SAV that crashes the original Replay update");
            // Deliberately unsafe native input remains supported by SDL.
            const auto bytes = encode(value); std::ofstream out(path,std::ios::binary);
            out.write(reinterpret_cast<const char*>(bytes.data()),std::streamsize(bytes.size())); expect(bool(out),"Could not write result import fixture");
        };
        writeFixture(directory.path/(label+".sav"),parsed);
        // Independent expected reload normalization: 0x407E00 clears both
        // loaded type and bonus before restoring a flash, even in egg phase.
        auto canonical = parsed; if (canonical.flash) { canonical.loaded->type = canonical.loaded->bonus = 0; }
        writeFixture(directory.path/(label+"-canonical.sav"),canonical);
        const ImageLoader cases(directory.path);
        if (kind == 4) { testNativeRecoil(renderer,parsed,directory.path,parent,starting.difficulty); }
        TitlePreview host(renderer,7,cases,"properties/default.xml"), oracle(renderer,7,cases,"properties/default.xml");
        host.loadNativeSave(label+".sav"); oracle.loadNativeSave(label+"-canonical.sav");
        *host.board()->visualRandom() = Sexy::LegacyMTRand(12345); *oracle.board()->visualRandom() = Sexy::LegacyMTRand(12345);
        host.handleEvent(key(SDLK_UNKNOWN),true); oracle.handleEvent(key(SDLK_UNKNOWN),true);
        const auto project = [&](const TitlePreview& app) {
            return captureNativeStomped(*app.board(),cases,app.stompedResource(),app.difficulty(),"Terminal export",source.thumbnail,12345,app.nativePresentation());
        };
        expect(project(host).encode() == canonical.encode(),"Terminal native reload lost its canonical state or external presentation");
        if (starting.difficulty == 1) {
            const auto bytes = parsed.encode(); std::ofstream out(parent/(artifact+".sav"),std::ios::binary);
            out.write(reinterpret_cast<const char*>(bytes.data()),std::streamsize(bytes.size())); expect(bool(out),"Could not write terminal test artifact");
        }
        const auto frozen = project(host).encode(); host.handleEvent(key(SDLK_ESCAPE),true);
        for (unsigned tick = 0; tick < 4; ++tick) { host.update(); }
        expect(project(host).encode() == frozen,"Pause advanced terminal clocks or panel motion");
        if (kind >= 3) {
            host.handleEvent(key(SDLK_F5),true); oracle.handleEvent(key(SDLK_F5),true);
            expect(!host.saveNotice() && !host.saveDialog(),"Defeat enabled the ordinary Save UI");
        }
        host.handleEvent(key(SDLK_ESCAPE),true);
        std::ofstream trace; if (starting.difficulty == 1) {
            trace.open(parent/(artifact+".csv")); trace.precision(9);
            trace << "tick,gameTime,score,lost,over,results,countdown,fade,panel,y,lastRow,flash,remaining,toggle,bomb,original,loadedType,loadedBonus,cellsHash\n";
        }
        std::vector<std::uint32_t> first(640*480), second(first.size());
        for (unsigned tick = 0; tick <= 60; ++tick) {
            const auto current = project(host);
            expect(current.encode() == project(oracle).encode(),"Terminal export/reload continuation or controller timing diverged");
            if (trace.is_open()) {
                const auto& g = current.game; std::uint32_t hash = 0; for (auto cell : current.grid.cells) { hash = hash*31+cell; }
                trace << tick << ',' << g.integer(460) << ',' << g.integer(568);
                for (unsigned offset : {304u,305u,306u,308u,320u,456u}) { trace << ',' << g.integer(offset); }
                trace << ',' << current.grid.originY << ',' << current.grid.lastRow << ',' << bool(current.flash);
                for (unsigned offset : {12u,20u,16u,24u}) { trace << ',' << (current.flash ? current.flash->integer(offset) : 0); }
                trace << ',' << (current.loaded ? int(current.loaded->type) : -1) << ',' << (current.loaded ? int(current.loaded->bonus) : -1) << ',' << hash << '\n';
            }
            if (tick%15 == 0) {
                clearFrame(renderer); host.draw(); expect(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,first.data(),640*4) == 0,SDL_GetError());
                clearFrame(renderer); oracle.draw(); expect(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,second.data(),640*4) == 0,SDL_GetError());
                expect(first == second,"Flash/loss/results native reload changed the rendered frame");
            }
            if (tick < 60) { host.update(); oracle.update(); }
        }
        expect(!trace.is_open() || bool(trace),"Could not write terminal runtime trace");
    }
    auto incompatible = base; incompatible.grid.originY = 250; incompatible.grid.lastRow = 5;
    incompatible.grid.serializedTail[12] = 70; incompatible.grid.serializedTail[13] = 1;
    NativeSaveFields flash; flash.words = {{12,175},{16,1},{20,15},{24,3}}; incompatible.flash = flash;
    auto lost = importNativeStomped(renderer,7,resources,incompatible); lost.board->update();
    expect(lost.board->pressure().lost() && !lost.board->hasLoadedEgg(),"Loss/flash rejection fixture did not lose its loaded charge");
    bool rejected = false; try { capture(*lost.board); } catch (const std::exception&) { rejected = true; }
    expect(rejected,"Native export accepted an unrepresentable loss plus charge flash");
    incompatible.flash.reset();
    auto natural = importNativeStomped(renderer,7,resources,incompatible); natural.board->update();
    expect(natural.board->pressure().lost() && natural.board->grid().serializedTail[29] == 0,"Natural defeat fixture did not retain the model's original grid tail");
    const auto destructive = capture(*natural.board);
    expect(destructive.grid.serializedTail[29] == 1 && natural.board->grid().serializedTail[29] == 0,
        "Native loss export did not project the destructive flag without changing the model");
    rejected = false; try { capture(*natural.board,NativeSavePresentation{}); } catch (const std::exception&) { rejected = true; }
    expect(rejected,"Native export attached a Game Over clock before the crushing phase ended");
    std::cout << "Native flash normalization/expiry, crushing, Game Over context, result import/rejection, pixels and save guards passed\n";
}
