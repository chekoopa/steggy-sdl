#include "fossil_snapshot.h"
#include "endless_snapshot.h"
#include "time_trial_snapshot.h"
#include "stomped_snapshot.h"
#include "native_fossil_save.h"
#include "fossil_fragment.h"
#include "native_save_fixture.h"
#include <algorithm>
#include <chrono>
#include <fstream>
#include <iostream>

namespace {
struct RecordedAudio : AudioSink {
    std::vector<std::string> sounds;
    void sound(const char* name) override { sounds.emplace_back(name); }
};
void expect(bool v,const char* text) { if(!v) { throw std::runtime_error(text); } }
template<class F> void reject(F action,const char* text) { bool failed=false;try { action(); } catch(const std::exception&) { failed=true; }expect(failed,text); }
FossilFragmentMask mask() { return {2,2,{0,255,255,0}}; }
FossilCampaignState campaign(const FossilRuntime& game) {
    FossilCampaignState state;const auto& c=game.displayRound();state.collection.currentFossil=c.fossil;state.collection.currentPart=c.part;
    for(int f=1;f<c.fossil;++f) { state.collection.collectedMasks[std::size_t(f)]=7; }
    state.collection.collectedMasks[std::size_t(c.fossil)]=(1u<<unsigned(c.part-1))-1u;
    return state;
}
void tick(FossilRuntime& game,ComboAnnouncements& actor) {
    if(game.paused()) { return; }
    actor.update([](unsigned) {},[&] { return game.visualRandom()->Next(); });game.update();
}
void same(const FossilRuntime& game,const std::shared_ptr<ComboAnnouncements>& actor,std::int32_t tag,
    const FossilCampaignState& state,const RestoredFossil& other) {
    expect(captureFossil(game,actor,tag,state).state==captureFossil(*other.game,other.sidebarActor,other.scoreTag,other.campaign).state,
        "Exact Fossil simulation, scene, Sidebar, campaign, tag or RNG state did not round-trip");
}
void initialRounds() {
    for(auto mode:{FossilMode::Strategic,FossilMode::Panic}) {
        for(int fossil=1;fossil<=15;++fossil) { for(int part=1;part<=3;++part) {
            FossilRuntime game(fossilRound(mode,fossil,part),mask(),817232);auto actor=std::make_shared<ComboAnnouncements>();
            actor->enableBlink();actor->show();auto state=campaign(game);state.savedPage=state.collection.page=137;state.firstMusicStarted=true;
            auto restored=restoreFossil(captureFossil(game,actor,-1234,state));same(game,actor,-1234,state,restored);
            expect(game.visualRandom()!=restored.game->visualRandom() && actor!=restored.sidebarActor,"Restored state aliases its source actors or MT");
            expect(std::string(restored.game->field().config.fragmentResource)==game.field().config.fragmentResource,
                "Restored fragment resource did not resolve from its native table index");
            for(unsigned i=0;i<5;++i) { tick(game,*actor);tick(*restored.game,*restored.sidebarActor);same(game,actor,-1234,state,restored); }
        } }
    }
}
int prepare(FossilRuntime& game) {
    game.clearScriptedGrid();auto& grid=game.editField().grid;grid.originY=-50;grid.lastRow=2;
    grid.cells[400]=1|(2u<<9);grid.cells[500]=1|(8u<<9);grid.cells[301]=50;grid.cells[302]=51;
    game.setScriptedReady(true);game.setGates({});game.editKroney().setDuration(100000);game.shots().reset(QueuedEgg{1,0},QueuedEgg{2,0});
    game.setScriptedHatch({4,0},1400);game.editField().dynamites.replace({5,0},[] { return 7u; });
    for(int x=20;x<=470;++x) {
        const auto p=EggFlight::launch(250,EggFlight::aimAngle(250,x,30),1).predictLanding(grid,game.field().config.width);if(!p) { continue; }
        auto copy=grid;copy.cells[std::size_t(p->column*100+p->row)]=1;copy.lastRow=std::max(copy.lastRow,float(p->row));
        const auto result=resolveEggMatch(copy,*p,1);if(result.matched.size()==3 && result.detached.size()==2) { return x; }
    }
    throw std::runtime_error("No real Fossil snapshot support-match trajectory");
}
void effectsAndTransition(FossilMode mode) {
    FossilRuntime game(fossilRound(mode,1,1),mask(),772);auto actor=std::make_shared<ComboAnnouncements>();actor->enableBlink();actor->show(1);
    auto state=campaign(game);state.firstMusicStarted=true;game.aim(prepare(game),30);expect(game.click().flightId.has_value(),"Actual support shot rejected");
    for(unsigned i=0;i<200 && game.impacts().empty();++i) { tick(game,*actor); }
    expect(game.impacts().size()==1 && game.fallingEggs().size()==2 && game.score()>0 && !game.scorePopups().empty() &&
        !game.shells().empty() && !game.debris().hatchlings.empty() && game.bonuses().collections().size()==2,
        "Real match did not create its fragment, marked-egg, score, dynamite and bonus scene");
    auto restored=restoreFossil(captureFossil(game,actor,881,state));same(game,actor,881,state,restored);
    bool sawCollected=false,sawAward=false,sawActive=false;
    for(unsigned i=0;i<600 && game.collectionTicks()<230;++i) {
        tick(game,*actor);tick(*restored.game,*restored.sidebarActor);same(game,actor,881,state,restored);
        sawCollected=sawCollected||game.fragmentCollected();sawAward=sawAward||game.collectionBonusAwarded();sawActive=sawActive||game.bonusMask()!=0;
        if(i==21 || game.collectionTicks()==200) { restored=restoreFossil(captureFossil(game,actor,881,state));same(game,actor,881,state,restored); }
    }
    expect(sawCollected && sawAward && sawActive && game.collectionTicks()==230,"Collection hold200/bonus continuation was not exercised");
    expect(!game.bonuses().effects().empty() && game.bonuses().effects()[0].radius==65,"Fossil active bonuses used the Stomped orbit radius");
    game.setMuseumActive(true);FossilMuseumState museum;museum.reveal=true;museum.alpha=39;museum.glowAlpha=216;
    museum.label=FossilMuseumState::Label::NextFragment;museum.scroll=71;museum.clock=51;
    state.museum=museum;state.collection.page=71;state.savedPage=19;state.closePending=true;
    restored=restoreFossil(captureFossil(game,actor,881,state));same(game,actor,881,state,restored);
    const auto frozen=game.ticks();game.update();restored.game->update();same(game,actor,881,state,restored);
    expect(game.ticks()==frozen && restored.campaign.museum->alpha==39 && restored.campaign.closePending,
        "Open Museum reveal, live/saved page, deferred close or frozen runtime were not preserved");
    state.museum.reset();state.closePending=false;state.collection.page=state.savedPage;game.setMuseumActive(false);
    const auto next=fossilRound(mode,1,3);game.advanceFragment(next,mask());state.collection.currentPart=3;
    state.pendingMaskCommit={{1,1}};state.savedPage=state.collection.page=311;
    // The source is intentionally part1->part3, supported by the low-level
    // runtime. Session fixtures separately exercise ordinary consecutive parts.
    restored=restoreFossil(captureFossil(game,actor,882,state));const auto generation=game.roundGeneration();
    bool shake=false;
    for(unsigned i=0;i<400 && game.roundGeneration()==generation;++i) {
        tick(game,*actor);tick(*restored.game,*restored.sidebarActor);
        if(game.roundGeneration()!=generation) { state.collection.collectedMasks[1]=1;state.pendingMaskCommit.reset();restored.campaign=state; }
        same(game,actor,882,state,restored);
        if(game.grindLoopDesired()) {
            shake=true;expect(game.takeDrawOffset()==restored.game->takeDrawOffset(),"Transition Draw shake or continuing MT diverged");
            same(game,actor,882,state,restored);
        }
        if(i==14) { restored=restoreFossil(captureFossil(game,actor,882,state)); }
    }
    expect(shake && game.roundGeneration()==generation+1 && !game.transitioning() && !game.fragmentStarted() && !game.shots().started(),
        "Restored deferred width/alpha setup failed to commit once and reset fragment input");
    for(unsigned i=0;i<80;++i) { tick(game,*actor);tick(*restored.game,*restored.sidebarActor);same(game,actor,882,state,restored); }
}
void actorsAndCrushing() {
    FossilRuntime game(initialFossilRound(FossilMode::Strategic),mask(),99);auto actor=std::make_shared<ComboAnnouncements>();auto state=campaign(game);
    actor->show(1);actor->update([](unsigned) {});for(unsigned i=0;i<7;++i) { actor->update([](unsigned) {}); }expect(actor->request(7),"Actor speech fixture rejected");
    for(unsigned i=0;i<50+ComboAnnouncements::duration(7);++i) { actor->update([](unsigned) {}); }
    expect(actor->mouthFinished(),"No pending actor completion latch");auto restored=restoreFossil(captureFossil(game,actor,0,state));
    expect(restored.sidebarActor->mouthFinished(),"Pending actor mouth completion was not persisted");
    game.clearScriptedGrid();game.editField().grid.originY=412;game.editField().grid.lastRow=0;game.placeScriptedEgg({4,0},3);game.setScriptedReady(true);
    for(unsigned i=0;i<326;++i) { game.update(); }
    expect(game.phase()==FossilRuntime::Phase::Crushing,"Native danger threshold did not begin crushing");
    reject([&] { captureFossil(game,actor,23,state); },"Native Sidebar-forbidden Crushing save accepted");
    for(unsigned i=0;i<20 && game.phase()!=FossilRuntime::Phase::GameOver;++i) { game.update(); }
    expect(game.phase()==FossilRuntime::Phase::GameOver,"Crushing never reached Game Over");reject([&] { captureFossil(game,actor,0,state); },"Game Over accepted");
}
void chargeControllers() {
    for(unsigned phase:{0u,1u,55u,56u,57u,111u,112u}) {
        FossilRuntime game(initialFossilRound(FossilMode::Strategic),mask(),919);auto actor=std::make_shared<ComboAnnouncements>();auto state=campaign(game);
        game.aimScripted(250,123);game.beginScriptedCharge(4,7);
        for(unsigned i=0;i<phase;++i) { game.update(); }
        auto restored=restoreFossil(captureFossil(game,actor,17,state));same(game,actor,17,state,restored);
        expect(game.chargeOffset()==restored.game->chargeOffset() && game.activeChargeSwap()==restored.game->activeChargeSwap(),
            "Restored replacement clock or active gate differs");
        if(game.activeChargeSwap()) { reject([&] { captureFossil(game,actor,17,state,1); },"Version1 silently dropped an active charge replacement"); }
        for(unsigned i=0;i<120;++i) { game.update();restored.game->update();same(game,actor,17,state,restored); }
        expect(!game.activeChargeSwap() && game.chargeOffset()==0 && game.shots().loaded()->type()==4 && game.shots().loaded()->bonus()==7,
            "Restored replacement failed to lower, replace and raise its new charge");
        auto legacy=restoreFossil(captureFossil(game,actor,17,state,1));same(game,actor,17,state,legacy);
    }
    for(unsigned phase:{0u,14u,15u,29u,30u,174u,175u}) {
        RecordedAudio audible,attached;
        FossilRuntime game(initialFossilRound(FossilMode::Panic),mask(),819);auto actor=std::make_shared<ComboAnnouncements>();auto state=campaign(game);
        game.setAudio(&audible);
        game.aimScripted(250,123);game.shots().reset(QueuedEgg{4,7},QueuedEgg{2,0});game.shots().loadedSparkForDraw()=1.5f;
        expect(game.beginThunderbolt(),"Could not start a real Fossil Thunderbolt");
        expect(audible.sounds==std::vector<std::string>{"thunderbolt"},"Controller-begin fixture did not emit exactly one thunderbolt");
        for(unsigned i=0;i<phase;++i) { game.update(); }
        const auto x=game.shots().loaded()->x(),y=game.shots().loaded()->y();const auto frozen=game.ticks();
        auto restored=restoreFossil(captureFossil(game,actor,18,state));same(game,actor,18,state,restored);
        restored.game->setAudio(&attached);restored.game->setAudio(&attached);
        expect(attached.sounds.empty(),"Port restore or attaching a sink replayed the Thunderbolt event");same(game,actor,18,state,restored);
        expect(restored.game->activeBombFlash() && restored.game->bombFlash()->state().remaining==int(175-phase),"Restored Thunderbolt phase was reset");
        reject([&] { captureFossil(game,actor,18,state,1); },"Version1 silently dropped an active Thunderbolt");
        for(unsigned i=phase;i<176;++i) { game.update();restored.game->update();same(game,actor,18,state,restored);
            expect(game.ticks()==frozen && game.shots().loadedSpark()==1.5f && game.shots().loaded()->x()==x && game.shots().loaded()->y()==y,
                "Restored Thunderbolt advanced common simulation or changed loaded egg coordinates/spark"); }
        expect(!game.activeBombFlash() && game.shots().loaded()->type()==0 && game.shots().loaded()->bonus()==0,"Thunderbolt expiry failed to retain a bomb");
        auto legacy=restoreFossil(captureFossil(game,actor,18,state,1));same(game,actor,18,state,legacy);
    }
}
std::vector<std::uint8_t> read(const std::filesystem::path& path) { std::ifstream in(path,std::ios::binary);return {std::istreambuf_iterator<char>(in),{}}; }
void write(const std::filesystem::path& path,const std::vector<std::uint8_t>& bytes) { std::ofstream out(path,std::ios::binary);out.write(reinterpret_cast<const char*>(bytes.data()),std::streamsize(bytes.size())); }
void restamp(std::vector<std::uint8_t>& bytes) {
    std::uint64_t value=14695981039346656037ull;for(std::size_t i=0;i<bytes.size()-8;++i) { value=(value^bytes[i])*1099511628211ull; }
    for(unsigned i=0;i<8;++i) { bytes[bytes.size()-8+i]=std::uint8_t(value>>(i*8)); }
}
void envelope(const std::filesystem::path& directory) {
    FossilRuntime game(initialFossilRound(FossilMode::Strategic),mask(),819);auto actor=std::make_shared<ComboAnnouncements>();auto state=campaign(game);
    game.aim(250,123);game.setPaused(true);EndlessShotGates gates;gates.dialog340=true;gates.countdown336=1;gates.inputBlocked580=1;game.setGates(gates);
    auto snapshot=captureFossil(game,actor,INT32_MIN,state);auto restored=restoreFossil(snapshot);
    expect(restored.game->paused() && restored.scoreTag==INT32_MIN && !restored.game->scriptGates().dialog340 &&
        !restored.game->scriptGates().countdown336 && !restored.game->scriptGates().inputBlocked580 &&
        restored.game->aimPoint()==std::make_pair(250,123),"Pause, tag, actual pointer or transient gates restored incorrectly");
    const auto path=directory/"slot.dsv";snapshot.description="Fossil test";snapshot.thumbnail=Image{60,60,std::vector<std::uint32_t>(3600,0xff198753u)};
    saveFossil(path,snapshot);auto loaded=readFossil(path);const auto valid=read(path);
    expect(std::string(valid.begin(),valid.begin()+8)=="DYNFOS01" && valid[8]==2 && loaded.stateVersion==2 && loaded.state==snapshot.state &&
        loaded.description==snapshot.description && loaded.thumbnail->pixels==snapshot.thumbnail->pixels,"Fossil envelope/preview did not round-trip");
    const auto legacy=captureFossil(game,actor,INT32_MIN,state,1);const auto legacyPath=directory/"legacy-v1.dsv";
    saveFossil(legacyPath,legacy);const auto legacyRead=readFossil(legacyPath);auto legacyRestored=restoreFossil(legacyRead);
    expect(read(legacyPath)[8]==1 && legacyRead.stateVersion==1 && legacyRead.state==legacy.state &&
        captureFossil(*legacyRestored.game,legacyRestored.sidebarActor,legacyRestored.scoreTag,legacyRestored.campaign,1).state==legacy.state,
        "Original Fossil version1 layout failed to read/write exactly");
    same(game,actor,INT32_MIN,state,legacyRestored);
    auto wrongLayout=legacy;wrongLayout.stateVersion=2;reject([&] { restoreFossil(wrongLayout); },"Version1 payload accepted as version2");
    wrongLayout=snapshot;wrongLayout.stateVersion=1;reject([&] { restoreFossil(wrongLayout); },"Version2 payload accepted as version1");
    reject([&] { readStomped(path); },"Fossil accepted as Stomped");reject([&] { readTimeTrial(path); },"Fossil accepted as Time Trial");reject([&] { readEndless(path); },"Fossil accepted as Endless");
    for(unsigned kind=0;kind<5;++kind) { auto damaged=valid;
        if(kind==0) { damaged.resize(10); }if(kind==1) { damaged[40]^=1; }if(kind==2) { damaged[8]=3;restamp(damaged); }
        if(kind==3) { damaged[0]='X';restamp(damaged); }if(kind==4) { damaged.insert(damaged.end()-8,0);restamp(damaged); }
        write(path,damaged);reject([&] { readFossil(path); },"Malformed Fossil envelope accepted");
    }
    write(path,valid);auto bad=snapshot;bad.state.push_back(0);reject([&] { restoreFossil(bad); },"Trailing simulation bytes accepted");
    reject([&] { saveFossil(path,bad); },"Invalid state written");expect(read(path)==valid,"Invalid state damaged existing slot");
    bad=snapshot;bad.mode=1;reject([&] { restoreFossil(bad); },"Conflicting mode metadata accepted");
    bad=snapshot;bad.state.resize(11);reject([&] { restoreFossil(bad); },"Truncated state accepted");
    bad=snapshot;bad.description=std::string(20,'x');reject([&] { saveFossil(path,bad); },"Oversized description accepted");
    bad=snapshot;bad.thumbnail=Image{1,1,{0}};reject([&] { saveFossil(path,bad); },"Invalid thumbnail accepted");
    std::filesystem::create_directory(path.u8string()+".tmp");reject([&] { saveFossil(path,snapshot); },"Blocked atomic replacement succeeded");expect(read(path)==valid,"Failed replacement damaged existing slot");
    reject([&] { captureFossil(game,{},0,state); },"Missing Sidebar actor accepted");auto wrong=state;wrong.collection.currentPart=2;
    reject([&] { captureFossil(game,actor,0,wrong); },"Inconsistent campaign cursor accepted");wrong=state;wrong.pendingMaskCommit={{1,1}};
    reject([&] { captureFossil(game,actor,0,wrong); },"Unowned pending mask commit accepted");wrong=state;wrong.collection.collectedMasks[2]=8;
    reject([&] { captureFossil(game,actor,0,wrong); },"Invalid source mask accepted");wrong=state;wrong.collection.page=17;
    reject([&] { captureFossil(game,actor,0,wrong); },"Conflicting closed Museum page accepted");
    FossilRuntime tutorial(initialFossilRound(FossilMode::Strategic),mask(),0,true);reject([&] { captureFossil(tutorial,actor,0,state); },"Tutorial accepted");
    game.finishCampaign();reject([&] { captureFossil(game,actor,0,state); },"Completed campaign accepted");
}
void nativeSaves(const ImageLoader& resources) {
    const auto factory=[&](const FossilRoundConfig& c) { return loadFossilFragmentImages(resources,c).footprint; };
    for(const char* name:{"SLOT1.SAV","SLOT3.SAV"}) {
        const auto original=resources.readBinary(name,32*1024*1024);const auto native=NativeFossilSave::parse(original);
        auto imported=importNativeFossil(native,factory);const auto& g=native.common.game;auto& game=*imported.game;
        expect(game.score()==g.integer(568) && game.gameTime()==unsigned(g.integer(460)) && game.babiesHatched()==unsigned(g.integer(468)) &&
            game.field().grid.cells==native.common.grid.cells && game.field().grid.originY==native.common.grid.originY &&
            game.field().config.part==g.integer(596) && game.fragmentOrdinal()==unsigned(g.integer(700)),"Actual Fossil save lost score, grid, clocks or campaign cursor");
        expect(game.fragmentCollected() && game.collectionAlpha()==255 && game.collectionTicks()==400 && game.museumActive() &&
            game.museumRequested() && imported.campaign.museum && imported.campaign.museum->reveal &&
            imported.campaign.museum->alpha==native.museum->fields.integer(32) && imported.campaign.firstMusicStarted && !game.paused(),
            "Actual open Museum, collection hold, start-music or fresh pause policy did not import");
        expect(imported.campaign.collection.collectedMasks[1]==(g.integer(596)==2?1u:3u) && game.titleRound().fossil==1 && game.titleRound().part==1 &&
            game.titleAlpha()==0 && game.fragmentPulseAlpha()==128 && !game.kroney().soundLoopDesired(),"Native source-mask/title/pulse/loop defaults differ");
        auto restored=restoreFossil(captureFossil(game,imported.sidebarActor,imported.scoreTag,imported.campaign));
        // Native common Load restores the saved changed-rank latch too.
        auto changedLatch=native;changedLatch.common.game.words[452]=!g.flag(452);
        auto latched=importNativeFossil(changedLatch,factory);
        expect(captureFossil(*latched.game,latched.sidebarActor,latched.scoreTag,latched.campaign).state!=
            captureFossil(game,imported.sidebarActor,imported.scoreTag,imported.campaign).state,
            "Native changed-rank latch was discarded during import");
        const auto tickBefore=game.ticks();const auto randomBefore=game.randomPreview();
        for(unsigned i=0;i<20;++i) { game.update();restored.game->update();same(game,imported.sidebarActor,imported.scoreTag,imported.campaign,restored); }
        expect(game.ticks()==tickBefore && game.randomPreview()==randomBefore,"Imported Museum failed to freeze the simulation and RNG");
        expect(resources.readBinary(name,32*1024*1024)==original,"Importer changed an original supplied SAV");
        auto localized=native;localized.museum->closeButton.strings[92]="Localized next";
        reject([&] { importNativeFossil(localized,factory); },"Unknown native label silently changed its button semantics");
        bool resolved=false;auto translated=importNativeFossil(localized,factory,[&](const std::string& value) {
            expect(value=="Localized next","Localized label resolver received a different value");resolved=true;return FossilMuseumState::Label::NextFragment;
        });expect(resolved && translated.campaign.museum->label==FossilMuseumState::Label::NextFragment,"Localized label resolver was bypassed");
        for(unsigned kind=0;kind<6;++kind) { auto bad=native;
            if(kind==0) { bad.common.game.words[304]=1; }if(kind==1) { bad.common.game.words[305]=1; }if(kind==2) { bad.common.game.words[306]=1; }
            if(kind==3) { bad.common.game.words[108]=1; }if(kind==4) { bad.common.flash=NativeSaveFields{}; }if(kind==5) { bad.common.sling.words[2724]=1; }
            reject([&] { importNativeFossil(bad,factory); },"Finished or malformed native Fossil controller accepted");
        }
    }
    // Explicit synthetic derivatives of a provided common save; these are not
    // claims of another original fixture and are never written to asset paths.
    auto native=NativeFossilSave::parse(resources.readBinary("SLOT1.SAV",32*1024*1024));auto manual=native;
    manual.museum->fields.words[28]=0;manual.museum->closeButton.strings[92]="Close Museum";manual.common.game.words[624]=0;
    manual.common.game.words[628]=0;manual.common.game.words[632]=0;
    auto imported=importNativeFossil(manual,factory);expect(!imported.game->museumRequested() && imported.game->museumActive(),"Manual Museum invented an automatic game request");
    imported.game->setMuseumActive(false);const auto before=imported.game->ticks();imported.game->update();expect(imported.game->ticks()==before+1,"Closing imported manual Museum left gameplay frozen");
    expect(!imported.game->bonuses().effects().empty() && imported.game->bonuses().effects()[0].type==1 &&
        imported.game->bonuses().effects()[0].radius==65,"Loaded native Lightbulb65 shrank on the first ordinary common tick");
    auto pending=native;pending.museum.reset();auto& g=pending.common.game;const auto next=fossilRound(FossilMode::Strategic,2,1);
    g.words[592]=2;g.words[596]=1;g.words[600]=1;g.words[604]=3;g.words[700]=4;g.words[792]=1;g.words[664]=1;g.words[668]=unsigned(next.width);
    g.words[104]=unsigned(next.width-32);g.words[108]=unsigned((next.width-32)/2);g.words[364]=0;g.words[312]=std::uint32_t(-21);g.words[316]=13;
    imported=importNativeFossil(pending,factory);expect(imported.game->transitioning() && imported.game->field().config.width==next.width-32 &&
        imported.game->field().grid.cells==pending.common.grid.cells && imported.campaign.pendingMaskCommit==std::make_optional(std::make_pair(2,1u)),
        "Native pending load regenerated early or reconstructed the old selected-image commit");
    auto restored=restoreFossil(captureFossil(*imported.game,imported.sidebarActor,imported.scoreTag,imported.campaign));
    expect(imported.game->takeDrawOffset()==std::make_pair(-21,13) && restored.game->takeDrawOffset()==std::make_pair(-21,13) &&
        imported.game->recoilX()==-10 && imported.game->recoilY()==6,"Native/port X and Y recoil or Draw damping was lost");
    const auto generation=imported.game->roundGeneration();bool shake=false;
    for(unsigned i=0;i<400 && imported.game->roundGeneration()==generation;++i) {
        imported.game->update();restored.game->update();
        if(imported.game->roundGeneration()!=generation) {
            const auto commit=*imported.campaign.pendingMaskCommit;imported.campaign.collection.collectedMasks[std::size_t(commit.first)]=commit.second;
            imported.campaign.pendingMaskCommit.reset();restored.campaign=imported.campaign;
        }
        same(*imported.game,imported.sidebarActor,imported.scoreTag,imported.campaign,restored);
        if(imported.game->grindLoopDesired()) { const auto x=imported.game->recoilX();
            expect(imported.game->takeDrawOffset()==restored.game->takeDrawOffset() && imported.game->recoilX()==x,"Transition shake damped stored native X recoil");shake=true;
        }
    }
    expect(shake && !imported.game->transitioning() && imported.campaign.collection.collectedMasks[2]==1 && imported.campaign.collection.collectedMasks[1]==7,
        "Native pending setup failed to commit the normalized current mask exactly once");
    auto rex=native;auto& rgame=rex.common.game;const auto last=fossilRound(FossilMode::Strategic,15,3);
    rgame.words[592]=15;rgame.words[596]=3;rgame.words[700]=45;rgame.words[792]=14;rgame.words[104]=unsigned(last.width);
    rgame.words[108]=unsigned(last.width/2);rgame.words[668]=unsigned(last.width);rex.museum->closeButton.strings[92]="BEWARE!";rex.museum->closeButton.words[29]=1;
    rex.museum->rex=NativeSaveFields{};auto& r=*rex.museum->rex;r.words={{4,0},{104,73},{108,2},{116,0}};native_fixture::number(r,112,0);
    imported=importNativeFossil(rex,factory);restored=restoreFossil(captureFossil(*imported.game,imported.sidebarActor,imported.scoreTag,imported.campaign));
    expect(restored.campaign.museum->rex && restored.campaign.museum->rex->pieces==2 && restored.campaign.museum->rex->crackTicks==73 &&
        !restored.campaign.museum->rexStartRequest && !restored.campaign.museum->completionBonusRequest,"Native Rex restored incompletely or replayed transient events");
    r.words[108]=0;r.words[116]=1;native_fixture::number(r,112,16.5f);rex.museum->closeButton.strings[92]="END GAME";rex.museum->closeButton.words[29]=0;
    imported=importNativeFossil(rex,factory);expect(imported.game->completionBonusScore()==10000,"Completed loaded Rex lost its already-awarded completion state");
    const auto score=imported.game->score();imported.game->awardCompletionBonus();expect(imported.game->score()==score,"Loaded completed Rex awarded its direct10000 twice");
    restored=restoreFossil(captureFossil(*imported.game,imported.sidebarActor,imported.scoreTag,imported.campaign));same(*imported.game,imported.sidebarActor,imported.scoreTag,imported.campaign,restored);
    for(unsigned phase:{0u,14u,15u,29u,30u,174u,175u}) {
        auto controller=manual;controller.museum.reset();controller.common.loaded=NativeSavedEgg{4,7,1.25f,250,432};
        controller.common.replacing=NativeSavedEgg{3,4,0,0,0};controller.common.sling.words[2724]=1;controller.common.sling.words[2732]=20;
        BombFlash expected(4);for(unsigned i=0;i<phase;++i) { expected.update(); }const auto flash=expected.state();
        controller.common.flash=NativeSaveFields{};controller.common.flash->words={{12,unsigned(flash.remaining)},{16,unsigned(flash.bomb)},
            {20,unsigned(flash.toggleTicks)},{24,flash.originalType}};
        imported=importNativeFossil(controller,factory);
        expect(imported.game->activeChargeSwap() && imported.game->chargeOffset()==20 && imported.game->activeBombFlash() &&
            imported.game->bombFlash()->state().bomb==flash.bomb && imported.game->shots().loaded()->type()==0 &&
            imported.game->shots().loaded()->bonus()==0 && imported.game->shots().loadedSpark()==1.25f &&
            imported.game->shots().loaded()->x()==250 && imported.game->shots().loaded()->y()==432,
            "Native flash adoption lost swap/phase or failed its in-place bomb transform before reading saved phase");
        restored=restoreFossil(captureFossil(*imported.game,imported.sidebarActor,imported.scoreTag,imported.campaign));
        expect(restored.game->shots().loaded()->type()==0,"Port restore projected the flash phase over its actual saved loaded type");
        reject([&] { captureFossil(*imported.game,imported.sidebarActor,imported.scoreTag,imported.campaign,1); },"Legacy writer accepted native flash/swap state");
        for(unsigned i=phase;i<176;++i) {
            imported.game->update();restored.game->update();same(*imported.game,imported.sidebarActor,imported.scoreTag,imported.campaign,restored);
            expect(imported.game->ticks()==0 && imported.game->chargeOffset()==20,"Loaded flash advanced ordinary clocks or the suspended replacement");
        }
        for(unsigned i=0;i<112;++i) { imported.game->update();restored.game->update();same(*imported.game,imported.sidebarActor,imported.scoreTag,imported.campaign,restored); }
        expect(!imported.game->activeBombFlash() && !imported.game->activeChargeSwap() && imported.game->shots().loaded()->type()==3 &&
            imported.game->shots().loaded()->bonus()==4,"Native replacement egg was modified by flash load or failed to finish after flash expiry");
        controller.museum=manual.museum;imported=importNativeFossil(controller,factory);
        const auto frozenState=captureFossil(*imported.game,imported.sidebarActor,imported.scoreTag,imported.campaign).state;
        const auto random=imported.game->randomPreview();for(unsigned i=0;i<30;++i) { imported.game->update(); }
        expect(captureFossil(*imported.game,imported.sidebarActor,imported.scoreTag,imported.campaign).state==frozenState &&
            imported.game->randomPreview()==random,"Open imported Museum advanced flash/swap or consumed RNG");
    }
}
}
int main(int argc,char** argv) {
    try {
        expect(argc>=2 && argc<=4,"Expected build directory, optional original data directory and optional historical version1 snapshot");
        const auto directory=std::filesystem::u8path(argv[1])/("fossil-snapshot-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        std::filesystem::create_directories(directory);struct Cleanup { std::filesystem::path path;~Cleanup() { std::error_code e;std::filesystem::remove_all(path,e); } } cleanup{directory};
        initialRounds();effectsAndTransition(FossilMode::Strategic);effectsAndTransition(FossilMode::Panic);actorsAndCrushing();chargeControllers();envelope(directory);
        if(argc>=3) { nativeSaves(ImageLoader(std::filesystem::u8path(argv[2]))); }
        if(argc==4) {
            const auto path=std::filesystem::u8path(argv[3]);const auto original=read(path);const auto historical=readFossil(path);
            expect(historical.stateVersion==1,"Historical fixture is not the previous version1 format");auto old=restoreFossil(historical);
            expect(captureFossil(*old.game,old.sidebarActor,old.scoreTag,old.campaign,1).state==historical.state,"Historical version1 payload changed while reading/re-encoding");
            auto upgraded=restoreFossil(captureFossil(*old.game,old.sidebarActor,old.scoreTag,old.campaign));
            for(unsigned i=0;i<20;++i) { old.game->update();upgraded.game->update();same(*old.game,old.sidebarActor,old.scoreTag,old.campaign,upgraded); }
            expect(read(path)==original,"Historical version1 fixture was modified");
        }
        std::cout<<"Fossil snapshot checks passed\n";return 0;
    } catch(const std::exception& e) { std::cerr<<e.what()<<'\n';return 1; }
}
