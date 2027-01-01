#include "fossil_museum.h"
#include "fossil_fragment.h"
#include "egg_queue.h"
#include <algorithm>
#include <iostream>
#include <memory>
#include <stdexcept>

namespace {
void expect(bool v,const char* message) { if(!v) { throw std::runtime_error(message); } }
using Pixels=std::vector<std::uint32_t>;
struct Snapshot {
    int page,y,alpha,outline,wait,delay,pieces,cracks;float frame;std::uint64_t clock;bool reveal,capture,rex,complete,enabled;
    explicit Snapshot(const FossilMuseum& m):page(m.page()),y(m.entranceY()),alpha(m.revealAlpha()),outline(m.outlineAlpha()),
        wait(m.revealWait()),delay(m.rexDelay()),pieces(m.rexPiecesRemaining()),cracks(m.rexCrackTicks()),frame(m.rexFrame()),
        clock(m.ticks()),reveal(m.revealing()),capture(m.capturing()),rex(m.hasRex()),complete(m.rexComplete()),enabled(m.closeEnabled()) {}
    bool operator==(const Snapshot& b) const { return page==b.page && y==b.y && alpha==b.alpha && outline==b.outline &&
        wait==b.wait && delay==b.delay && pieces==b.pieces && cracks==b.cracks && frame==b.frame && clock==b.clock &&
        reveal==b.reveal && capture==b.capture && rex==b.rex && complete==b.complete && enabled==b.enabled; }
};
}
int main(int argc,char** argv)
{
    try {
        expect(argc==3,"Expected original data directory and output directory");
        SDL_SetMainReady();expect(SDL_Init(0)==0,SDL_GetError());
        struct Quit { ~Quit() { SDL_Quit(); } } quit;
        std::unique_ptr<SDL_Surface,decltype(&SDL_FreeSurface)> surface(
            SDL_CreateRGBSurfaceWithFormat(0,640,480,32,SDL_PIXELFORMAT_ARGB8888),SDL_FreeSurface);
        expect(bool(surface),SDL_GetError());
        std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)> renderer(SDL_CreateSoftwareRenderer(surface.get()),SDL_DestroyRenderer);
        expect(bool(renderer),SDL_GetError());
        const ImageLoader resources(std::filesystem::u8path(argv[1]));
        const auto output=std::filesystem::u8path(argv[2]);std::filesystem::create_directories(output);
        constexpr Uint32 windowId=42;const SDL_Rect incoming{9,7,623,466};EggRandom callerRandom(12345,67890);
        auto read=[&] {
            Pixels p(640*480);expect(SDL_RenderReadPixels(renderer.get(),nullptr,SDL_PIXELFORMAT_ARGB8888,p.data(),640*4)==0,SDL_GetError());return p;
        };
        auto capture=[&](FossilMuseum& museum) {
            SDL_RenderSetClipRect(renderer.get(),nullptr);SDL_SetRenderDrawColor(renderer.get(),24,28,32,255);SDL_RenderClear(renderer.get());
            SDL_RenderSetClipRect(renderer.get(),&incoming);const auto before=Snapshot(museum);auto control=callerRandom;
            museum.draw();expect(Snapshot(museum)==before,"Museum Draw advanced state, scroll, animation or capture");auto actual=callerRandom;
            expect(actual.range(20)==control.range(20) && actual.fallback()==control.fallback(),"Museum Draw advanced caller RNG");
            SDL_Rect clip{};SDL_RenderGetClipRect(renderer.get(),&clip);
            expect(SDL_RenderIsClipEnabled(renderer.get()) && clip.x==incoming.x && clip.y==incoming.y && clip.w==incoming.w && clip.h==incoming.h,
                "Museum Draw did not restore caller clip");return read();
        };
        auto save=[&](const char* name,const Pixels& pixels) {
            auto* image=SDL_CreateRGBSurfaceWithFormatFrom(const_cast<std::uint32_t*>(pixels.data()),640,480,32,640*4,SDL_PIXELFORMAT_ARGB8888);
            expect(image!=nullptr,SDL_GetError());const int result=SDL_SaveBMP(image,(output/name).u8string().c_str());SDL_FreeSurface(image);expect(result==0,SDL_GetError());
        };
        auto event=[&](FossilMuseum& museum,Uint32 type,int x,int y,bool focused=true) {
            SDL_Event e{};e.type=type;
            if(type==SDL_MOUSEMOTION) { e.motion.windowID=windowId;e.motion.x=x;e.motion.y=y; }
            else { e.button.windowID=windowId;e.button.button=SDL_BUTTON_LEFT;e.button.x=x;e.button.y=y;e.button.clicks=1; }
            return museum.handleEvent(e,focused);
        };
        FossilMuseumCollection empty;FossilMuseum manual(renderer.get(),windowId,resources,empty);
        expect(manual.page()==0 && manual.entranceY()==0 && !manual.revealing(),"Manual Museum open lost native 40AD90 Y0/saved-page entry");
        const auto first=capture(manual);expect(first==capture(manual),"Museum Draw is not repeatable");save("museum-manual-first.bmp",first);
        expect(first[100*640+100]==0xff181c20u,"Museum painting escaped the field/sidebar boundary");
        expect(manual.closeBounds().x==209 && manual.closeBounds().y==410 && manual.closeBounds().w==382 && manual.closeBounds().h==65 &&
            manual.leftBounds().x==160 && manual.rightBounds().x==591 && manual.leftBounds().y==417 && manual.leftBounds().w==49,
            "Native Museum button positions/crops changed");
        expect(event(manual,SDL_MOUSEBUTTONDOWN,610,440) && manual.capturing(),"Right arrow did not capture SDL down");
        manual.update();expect(manual.page()==4,"Museum arrow did not scroll exactly four pixels");
        event(manual,SDL_MOUSEMOTION,350,300);manual.update(true);expect(manual.page()==8,"Held capture stopped on drag-out or game336 freeze");
        expect(event(manual,SDL_MOUSEBUTTONUP,350,300) && !manual.capturing(),"Museum SDL up did not release capture");
        manual.update();expect(manual.page()==8 && !manual.takeCloseRequest(),"Arrow release changed scroll or closed Museum");
        event(manual,SDL_MOUSEBUTTONDOWN,610,440);manual.handleEvent(SDL_Event{},false);manual.update();
        expect(!manual.capturing() && manual.page()==8,"Focus loss retained held arrow capture");
        manual.setPage(-1);expect(manual.page()==0,"Native setPage did not clamp negative offset");
        manual.setPage(6000);manual.update(true);expect(manual.page()==4924,"Museum update lost native right endpoint");save("museum-manual-last.bmp",capture(manual));
        event(manual,SDL_MOUSEBUTTONDOWN,610,440);manual.update(true);expect(manual.page()==4924,"Museum scrolled past last fossil");event(manual,SDL_MOUSEBUTTONUP,610,440);
        constexpr int x[]={0,70,220,457,703,1012,1299,1610,1852,2222,2670,3050,3447,3915,4345,4833};
        constexpr const char* names[]={"","trilobyte","brachiopod","ammonite","crinoid","coelacanth","dimetrodon","plateosaurus",
            "archaeopteryx","parasaurolophus","brontosaurus","ankylosaurus","pteranodon","stegosaurus","triceratops","tyrannosaurus"};
        for(int id=1;id<=15;++id) {
            const auto image=resources.load(std::string("images/fossils/")+names[id],false);
            manual.setPage(std::clamp(x[id]-245+image.width/2,0,4924));const auto pixels=capture(manual);unsigned black=0;
            for(int sy=35;sy<390;++sy) { for(int sx=160;sx<630;++sx) { black+=pixels[std::size_t(sy*640+sx)]==0xff000000u; } }
            expect(black>500,"A Museum fossil silhouette is missing from its native gallery position");
        }
        // A saved part2 state contains exactly the already collected red part.
        auto partial=empty;partial.currentPart=2;partial.collectedMasks[1]=1;FossilMuseum onePart(renderer.get(),windowId,resources,partial);
        const auto redPart=capture(onePart);save("museum-manual-collected-part1.bmp",redPart);expect(redPart!=first,"Collected red part is invisible");
        const auto fragment=loadFossilFragmentImages(resources,initialFossilRound(FossilMode::Strategic));UiImage red(renderer.get(),fragment.selected);
        manual.setPage(0);capture(manual);
        { SdlUiGraphics field(renderer.get(),150,0);field.ClipRect(0,0,490,480);red.draw(field,70,60); }
        expect(read()==redPart,"Collected part has wrong position, channel alpha or draw order");
        event(manual,SDL_MOUSEBUTTONDOWN,400,440);expect(!manual.takeCloseRequest(),"Museum close fired on down");
        manual.handleEvent(SDL_Event{},false);event(manual,SDL_MOUSEBUTTONUP,400,440);expect(!manual.takeCloseRequest(),"Close survived focus-loss cancellation");
        event(manual,SDL_MOUSEBUTTONDOWN,400,440);expect(event(manual,SDL_MOUSEBUTTONUP,400,440),"Close did not consume captured SDL up");
        expect(manual.takeCloseRequest() && !manual.takeCloseRequest(),"Close request was not delivered exactly once");
        FossilMuseum automatic(renderer.get(),windowId,resources,empty);automatic.revealCollectedFragment();
        expect(automatic.revealing() && automatic.entranceY()==480 && automatic.page()==0 && automatic.revealWait()==64 &&
            automatic.revealAlpha()==0 && automatic.outlineAlpha()==0,"Automatic Museum 42D000 entry changed");
        const Snapshot frozen(automatic);automatic.update(true);
        expect(automatic.entranceY()==frozen.y && automatic.revealWait()==frozen.wait && automatic.revealAlpha()==frozen.alpha &&
            automatic.outlineAlpha()==frozen.outline,"Game336 did not freeze entrance and reveal clocks");
        int expectedY=480,expectedWait=64,expectedAlpha=0,expectedOutline=0;unsigned updates=0;
        while(automatic.revealAlpha()<255 && updates<300) {
            expectedY=int(double(expectedY)*0.9);
            if(expectedWait>0) { expectedOutline=std::min(255,expectedOutline+4); }
            else { expectedAlpha=std::min(255,expectedAlpha+3);expectedOutline=std::max(0,expectedOutline-3); }
            if(expectedY==0) { expectedWait=std::max(0,expectedWait-1); }automatic.update();++updates;
            expect(automatic.entranceY()==expectedY && automatic.revealWait()==expectedWait && automatic.revealAlpha()==expectedAlpha &&
                automatic.outlineAlpha()==expectedOutline,"Museum native entrance/wait/glow/reveal update order changed");
            if(expectedY==0 && expectedWait==63) { save("museum-automatic-outline.bmp",capture(automatic)); }
            if(expectedAlpha==126) { save("museum-automatic-reveal.bmp",capture(automatic)); }
        }
        expect(updates<300 && automatic.outlineAlpha()==0,"Automatic selected-part reveal did not finish naturally");
        const auto complete=capture(automatic);save("museum-automatic-collected.bmp",complete);
        // Buttons have different labels; only compare the specimen region.
        for(int sy=20;sy<350;++sy) { for(int sx=150;sx<630;++sx) {
            expect(complete[std::size_t(sy*640+sx)]==redPart[std::size_t(sy*640+sx)],"Automatic reveal did not produce first red fragment");
        } }
        event(automatic,SDL_MOUSEBUTTONDOWN,400,440);event(automatic,SDL_MOUSEBUTTONUP,400,440);
        expect(automatic.takeCloseRequest() && automatic.revealing(),"Automatic close lost owner next-fragment distinction");
        expect(empty.collectedMasks[1]==0 && empty.page==0,"Museum modified supplied collection state");
        FossilMuseumCollection final;final.currentFossil=15;final.currentPart=3;
        final.collectedMasks.fill(7);final.collectedMasks[0]=0;final.collectedMasks[15]=3;
        FossilMuseum terminal(renderer.get(),windowId,resources,final);
        terminal.revealCollectedFragment();
        expect(terminal.page()==4869&&!terminal.closeEnabled()&&terminal.closeLabel()=="BEWARE!"&&!terminal.hasRex(),"Final Museum did not enter native disabled BEWARE reveal");
        event(terminal,SDL_MOUSEBUTTONDOWN,400,440);event(terminal,SDL_MOUSEBUTTONUP,400,440);
        expect(!terminal.hasRex()&&!terminal.takeCloseRequest(),"Disabled BEWARE created Rex or closed Museum");
        while(terminal.revealAlpha()<252) { terminal.update(); }
        expect(terminal.closeEnabled()&&terminal.revealAlpha()==252&&!terminal.hasRex(),"Native alpha252 did not enable the first BEWARE click");
        terminal.update();expect(terminal.revealAlpha()==255,"Final selected fragment did not finish its ordinary reveal");
        const auto finalGallery=capture(terminal);save("museum-final-beware.bmp",finalGallery);
        struct Sounds : AudioSink { std::vector<std::string> events;void sound(const char* name) override { events.push_back(name); } } sounds;
        terminal.setAudio(&sounds);event(terminal,SDL_MOUSEBUTTONDOWN,400,440);
        expect(!terminal.hasRex(),"BEWARE activated on mouse-down");
        terminal.handleEvent(SDL_Event{},false);event(terminal,SDL_MOUSEBUTTONUP,400,440);
        expect(!terminal.hasRex(),"BEWARE survived a focus-loss cancellation");
        event(terminal,SDL_MOUSEBUTTONDOWN,400,440);event(terminal,SDL_MOUSEBUTTONUP,400,440);
        expect(terminal.hasRex()&&terminal.rexActive()&&!terminal.rexComplete()&&!terminal.closeEnabled()&&terminal.rexDelay()==100&&
            terminal.rexPiecesRemaining()==4&&terminal.rexFrame()==0&&!terminal.takeCloseRequest(),"BEWARE did not create its native delayed controller without closing");
        expect(terminal.takeRexStartRequest()&&!terminal.takeRexStartRequest()&&!terminal.takeCompletionBonusRequest(),"Rex creation event was lost or repeated");
        const UiImage rexCrack(renderer.get(),resources.load("images/fossils/rexcrack"));
        const UiImage rexHole(renderer.get(),resources.load("images/fossils/rexhole"));
        const UiImage rexAttack(renderer.get(),resources.load("images/fossils/tyrannosaurusattack"));
        auto expectedRex=[&](int pieces,float frame) {
            // Recreate only native sprite operations over the captured gallery;
            // fixture constants are independent of the production state machine.
            auto* restoreSurface=SDL_CreateRGBSurfaceWithFormatFrom(const_cast<std::uint32_t*>(finalGallery.data()),640,480,32,640*4,SDL_PIXELFORMAT_ARGB8888);
            expect(restoreSurface!=nullptr,SDL_GetError());auto* restoreTexture=SDL_CreateTextureFromSurface(renderer.get(),restoreSurface);SDL_FreeSurface(restoreSurface);
            expect(restoreTexture!=nullptr,SDL_GetError());SDL_RenderSetClipRect(renderer.get(),nullptr);SDL_SetTextureBlendMode(restoreTexture,SDL_BLENDMODE_NONE);
            expect(SDL_RenderCopy(renderer.get(),restoreTexture,nullptr,nullptr)==0,SDL_GetError());SDL_DestroyTexture(restoreTexture);SDL_RenderSetClipRect(renderer.get(),&incoming);
            SdlUiGraphics field(renderer.get(),150,0);field.ClipRect(0,0,490,480);const int offset=4873-terminal.page();
            const auto crack=[&](int x,int y) { rexCrack.drawRegion(field,rexCrack.bounds(),offset+x-60,y-69,{255,255,255,200}); };
            if(pieces<4) { crack(245,210); }if(pieces<3) { crack(215,270); }if(pieces<2) { crack(285,250); }
            if(pieces==0) {
                rexHole.draw(field,offset+235-129,240-140);
                constexpr int atlas[]={0,1,2,3,4,5,6,7,8,9,3,2,1,10,11,12,13,12,11};const int cell=atlas[int(frame)];
                rexAttack.drawRegion(field,{cell%7*125,cell/7*216,125,216},offset+245-62,240-108);
            }
            return read();
        };
        int lastAtlasFrame=-1;
        std::unique_ptr<FossilMuseum> resumed;
        Sounds resumedSounds;std::size_t soundBase=0;
        for(int tick=1;tick<=898;++tick) {
            if(tick==50 || tick==300 || tick==750) {
                const auto delay=terminal.rexDelay(),pieces=terminal.rexPiecesRemaining(),cracks=terminal.rexCrackTicks();const float frame=terminal.rexFrame();
                terminal.update(true);expect(terminal.rexDelay()==delay&&terminal.rexPiecesRemaining()==pieces&&terminal.rexCrackTicks()==cracks&&terminal.rexFrame()==frame,
                    "Game336 freeze advanced the Rex controller");
                resumed=std::make_unique<FossilMuseum>(renderer.get(),windowId,resources,final);
                resumed->restoreState(terminal.state());resumedSounds.events.clear();resumed->setAudio(&resumedSounds);soundBase=sounds.events.size();
                expect(Snapshot(*resumed)==Snapshot(terminal)&&resumed->closeLabel()==terminal.closeLabel()&&resumedSounds.events.empty(),
                    "Restoring live Rex changed its phase, button or replayed a past sound");
                const auto before=capture(terminal),after=capture(*resumed);
                for(int row=20;row<400;++row) { for(int col=150;col<640;++col) {
                    expect(before[std::size_t(row*640+col)]==after[std::size_t(row*640+col)],"Restored Rex pixels differ from the live controller");
                } }
            }
            terminal.update();
            if(resumed) {
                resumed->update();expect(Snapshot(*resumed)==Snapshot(terminal),"Restored Rex diverged on a future animation update");
                expect(resumedSounds.events==std::vector<std::string>(sounds.events.begin()+soundBase,sounds.events.end()),"Restored Rex replayed or lost future sound events");
                expect(resumed->takeCompletionBonusRequest()==(tick==898),"Restored Rex awarded completion early, late or twice");
            }
            const int pieces=tick<=100?4:tick<=260?3:tick<=420?2:tick<=580?1:0;
            expect(terminal.rexPiecesRemaining()==pieces&&terminal.rexDelay()==std::max(0,100-tick),"Rex native100/160-tick crack boundaries changed");
            expect(terminal.rexComplete()==(tick==898)&&terminal.closeEnabled()==(tick==898),"Rex completion/enabled END_GAME occurred on the wrong float clock");
            if(tick!=898) { expect(!terminal.takeCompletionBonusRequest(),"Rex awarded its completion bonus early"); }
            if(tick==101||tick==261||tick==421||tick==581||tick==760||(tick>581&&tick<898&&int(terminal.rexFrame())!=lastAtlasFrame)) {
                lastAtlasFrame=int(terminal.rexFrame());
                const auto actual=capture(terminal);const auto expected=expectedRex(pieces,terminal.rexFrame());
                for(int row=20;row<400;++row) { for(int col=150;col<640;++col) {
                    expect(actual[std::size_t(row*640+col)]==expected[std::size_t(row*640+col)],"Rex sprite tint, crack position, native atlas sequence or overlay order changed");
                } }
                if(tick==261) { save("museum-final-rex-cracks.bmp",actual); }if(tick==760) { save("museum-final-rex-attack.bmp",actual); }
            }
        }
        expect(terminal.hasRex()&&terminal.rexFrame()==15&&terminal.closeLabel()=="END GAME"&&terminal.takeCompletionBonusRequest()&&!terminal.takeCompletionBonusRequest(),
            "Rex did not emit exactly one direct bonus and retain its completed controller");
        expect(sounds.events==std::vector<std::string>({"footstep","footstep","footstep","footstep","roar","chime"}),"Rex native footstep/roar/chime ordering changed");
        // Original callback dispatch checks BEWARE before the id1 close gate:
        // an id2 arrow release also creates Rex, even during disabled reveal.
        FossilMuseum arrowTerminal(renderer.get(),windowId,resources,final);arrowTerminal.revealCollectedFragment();
        event(arrowTerminal,SDL_MOUSEBUTTONDOWN,610,440);event(arrowTerminal,SDL_MOUSEBUTTONUP,610,440);
        expect(arrowTerminal.hasRex()&&arrowTerminal.rexDelay()==100&&!arrowTerminal.takeCloseRequest(),"Native id2 BEWARE callback ordering was replaced by an id1-only trigger");
        const auto ending=capture(terminal);save("museum-final-congratulations.bmp",ending);
        unsigned yellow=0;for(int row=60;row<100;++row) { for(int col=150;col<640;++col) { yellow+=(ending[std::size_t(row*640+col)]&0xffffff)==0xffff96; } }
        expect(yellow>100,"Native congratulations header is missing");
        resumed=std::make_unique<FossilMuseum>(renderer.get(),windowId,resources,final);resumed->restoreState(terminal.state());
        resumedSounds.events.clear();resumed->setAudio(&resumedSounds);
        for(int i=1;i<=133;++i) {
            terminal.update();resumed->update();expect(Snapshot(*resumed)==Snapshot(terminal),"Restored completed Rex lost its slow loop phase");
            expect(!terminal.takeCompletionBonusRequest()&&!resumed->takeCompletionBonusRequest()&&resumedSounds.events.empty(),"Completed Rex loop awarded or sounded twice");
        }
        expect(terminal.rexFrame()==15&&terminal.hasRex()&&sounds.events.size()==6,"Completed Rex did not use its slower133-tick loop or repeated audio");
        terminal.setAudio(&sounds);expect(sounds.events.size()==6,"Attaching audio repeated a past Rex event");
        event(terminal,SDL_MOUSEBUTTONDOWN,400,440);event(terminal,SDL_MOUSEBUTTONUP,400,440);
        expect(terminal.takeCloseRequest()&&!terminal.takeCloseRequest()&&terminal.hasRex(),"END_GAME did not request exactly one owner close");
        std::cout<<"Native Museum gallery masks, geometry, SDL capture, scrolling, reveal clocks and passive Draw passed\n";return 0;
    } catch(const std::exception& e) { std::cerr<<e.what()<<'\n';return 1; }
}
