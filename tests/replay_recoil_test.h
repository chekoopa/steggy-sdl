#pragma once
void testReplayRecoil(SDL_Renderer* renderer, const ImageLoader& resources, const std::filesystem::path& parent)
{
    const auto properties = Properties::parse(resources.readText("properties/default.xml"));
    const auto scores = HighScoreTable::defaults(HighScoreMode::Stomped);
    const auto image = resources.load("images/largedbutton");
    const SDL_Rect incoming{10,15,620,450};
    const auto render = [&](StompedEndScreen& screen, SDL_Point recoil, std::vector<std::uint32_t>& pixels) {
        SDL_RenderSetClipRect(renderer,nullptr); clearFrame(renderer);
        expect(SDL_RenderSetClipRect(renderer,&incoming) == 0,SDL_GetError()); screen.draw(recoil);
        SDL_Rect after{}; SDL_RenderGetClipRect(renderer,&after);
        expect(SDL_RenderIsClipEnabled(renderer) && after.x == incoming.x && after.y == incoming.y &&
            after.w == incoming.w && after.h == incoming.h,"Results/Replay changed the caller's renderer clip");
        expect(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),640*4) == 0,SDL_GetError());
        SDL_RenderSetClipRect(renderer,nullptr);
    };
    const auto save = [&](const char* name, const std::vector<std::uint32_t>& pixels) {
        auto* surface = SDL_CreateRGBSurfaceWithFormatFrom(const_cast<std::uint32_t*>(pixels.data()),640,480,32,640*4,SDL_PIXELFORMAT_ARGB8888);
        expect(surface != nullptr,SDL_GetError()); const int result = SDL_SaveBMP(surface,(parent/name).u8string().c_str());
        SDL_FreeSurface(surface); expect(result == 0,SDL_GetError());
    };
    for (int panel : {0,-235}) {
        for (const auto recoil : {SDL_Point{0,60},SDL_Point{-400,60}}) {
            for (unsigned state = 0; state < 3; ++state) {
                StompedEndScreen shifted(renderer,7,resources,properties,{355,0,1,0,0},scores,panel);
                StompedEndScreen reference(renderer,7,resources,properties,{355,0,1,0,0},scores,panel);
                const auto bounds = shifted.replayBounds();
                for (auto* screen : {&shifted,&reference}) {
                    screen->handleEvent(pointer(SDL_MOUSEMOTION,state ? bounds.x+20 : 10,state ? bounds.y+20 : 10),true);
                    if (state == 2) { screen->handleEvent(pointer(SDL_MOUSEBUTTONDOWN,bounds.x+20,bounds.y+20),true); }
                }
                std::vector<std::uint32_t> fixed(640*480), pixels(fixed.size());
                render(reference,{},fixed); render(shifted,recoil,pixels);
                const auto actual = shifted.replayBounds();
                expect(actual.x == bounds.x && actual.y == bounds.y && actual.w == bounds.w && actual.h == bounds.h,
                    "Recoil changed Replay geometry");
                const int press = state == 2 ? 1 : 0; unsigned compared = 0;
                for (int y = 0; y < image.height; ++y) { for (int x = 0; x < image.width; ++x) {
                    if ((image.pixels[y*image.width+x]>>24) != 255) { continue; }
                    const int sx = bounds.x+x+press, sy = bounds.y+y+press;
                    if (sy < 0 || sy >= 480 || sx < 0 || sx >= 640) { continue; }
                    expect(pixels[sy*640+sx] == fixed[sy*640+sx],"Recoil moved Replay's image or label in normal/hover/pressed state"); ++compared;
                } }
                expect(compared > 10000,"Replay comparison lacked opaque image/label coverage");
                const std::uint32_t clear = 0xff181c20u;
                for (int y = 0; y < 480; ++y) { for (int x = 0; x < 150; ++x) {
                    expect(pixels[y*640+x] == clear,"Shifted results leaked into the sidebar");
                } }
                if (panel == 0 && state == 2 && recoil.x == 0) { save("replay-recoil-pressed.bmp",pixels); }
                if (panel == 0 && state == 0 && recoil.x == -400) { save("replay-recoil-clipped.bmp",pixels); }
            }
        }
        StompedEndScreen input(renderer,7,resources,properties,{355,0,1,0,0},scores,panel);
        const auto bounds = input.replayBounds(); std::vector<std::uint32_t> pixels(640*480);
        render(input,{0,60},pixels);
        const auto click = [&](int x, int y) {
            input.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,x,y),true); input.handleEvent(pointer(SDL_MOUSEBUTTONUP,x,y),true);
        };
        click(bounds.x+20,bounds.y+80);
        expect(!input.takeReplayRequest(),"Replay accepted the hypothetically translated hitbox");
        click(bounds.x+20,bounds.y+15);
        expect(input.takeReplayRequest(),"Replay rejected its unshifted hitbox during recoil");
        input.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,bounds.x+20,bounds.y+15),true);
        input.handleEvent(pointer(SDL_MOUSEBUTTONUP,bounds.x+20,bounds.y+80),true);
        expect(!input.takeReplayRequest(),"Replay accepted release outside its fixed hitbox");
        input.handleEvent(pointer(SDL_MOUSEBUTTONDOWN,bounds.x+20,bounds.y+15),true);
        input.handleEvent(SDL_Event{},false); input.handleEvent(pointer(SDL_MOUSEBUTTONUP,bounds.x+20,bounds.y+15),true);
        expect(!input.takeReplayRequest(),"Replay replayed a press cancelled by focus loss");
    }
    std::cout << "Replay fixed normal/hover/pressed pixels, hitbox, focus, sidebar and renderer clip passed\n";
}
