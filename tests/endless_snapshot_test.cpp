#include "endless_snapshot.h"
#include "stomped_snapshot.h"
#include "time_trial_snapshot.h"
#include "native_endless_fixture.h"
#include <chrono>
#include <fstream>
#include <iostream>

namespace {
void expect(bool v,const char* text) { if(!v) { throw std::runtime_error(text); } }
template<class F> void reject(F action,const char* text) { bool failed=false;try { action(); } catch(const std::exception&) { failed=true; }expect(failed,text); }
std::vector<std::uint8_t> read(const std::filesystem::path& path) { std::ifstream in(path,std::ios::binary);return {std::istreambuf_iterator<char>(in),{}}; }
void write(const std::filesystem::path& path,const std::vector<std::uint8_t>& bytes) { std::ofstream out(path,std::ios::binary);out.write(reinterpret_cast<const char*>(bytes.data()),std::streamsize(bytes.size())); }
void restamp(std::vector<std::uint8_t>& bytes) {
    std::uint64_t value=14695981039346656037ull;for(std::size_t i=0;i<bytes.size()-8;++i) { value=(value^bytes[i])*1099511628211ull; }
    for(unsigned i=0;i<8;++i) { bytes[bytes.size()-8+i]=std::uint8_t(value>>(i*8)); }
}
void tick(EndlessRuntime& game,ComboAnnouncements& actor) {
    if(game.paused()) { return; }
    actor.update([](unsigned) {},[&] { return game.visualRandom()->Next(); },[&] { return game.beginThunderbolt(); });game.update();
}
void same(const EndlessRuntime& game,const std::shared_ptr<ComboAnnouncements>& actor,std::int32_t tag,const RestoredEndless& other) {
    expect(game.aimPoint()==other.game->aimPoint(),"Snapshot lost the actual aim point");
    expect(captureEndless(game,actor,tag).state==captureEndless(*other.game,other.sidebarActor,other.scoreTag).state,
        "Exact Endless simulation, scene, Sidebar, tag or RNG state did not round-trip");
}
void roundtrip(int difficulty,unsigned elapsed) {
    EndlessRuntime game(difficulty,817232);auto actor=std::make_shared<ComboAnnouncements>();actor->enableBlink();actor->show();actor->request(3);
    for(unsigned i=0;i<elapsed;++i) { tick(game,*actor); }
    if(elapsed>100) { game.aim(263,20);expect(game.click().accepted,"Round-trip fixture did not launch");for(int i=0;i<11;++i) { tick(game,*actor); } }
    auto restored=restoreEndless(captureEndless(game,actor,-1234));same(game,actor,-1234,restored);
    expect(actor.get()!=restored.sidebarActor.get() && game.visualRandom()!=restored.game->visualRandom(),"Restore retained aliases to original simulation");
    for(unsigned i=0;i<160;++i) {
        if(i%73==0) { const int x=120+int(i%270);game.aim(x,20);restored.game->aim(x,20);expect(game.click().accepted==restored.game->click().accepted,"Restored input gate diverged"); }
        tick(game,*actor);tick(*restored.game,*restored.sidebarActor);same(game,actor,-1234,restored);
    }
}
void matchEffects() {
    EndlessRuntime game(2,3391);auto actor=std::make_shared<ComboAnnouncements>();actor->enableBlink();actor->show(1);
    game.clearScriptedGrid();game.editField().grid.originY=-11;game.editField().grid.lastRow=5;game.editMotion().setReady(true);
    game.editField().descent.setRate(0);game.placeScriptedEgg({0,0},2);game.placeScriptedEgg({4,0},1,6);game.placeScriptedEgg({5,0},1,8);game.placeScriptedEgg({4,1},3);
    game.setScriptedHatch({4,0},1400);game.editField().dynamites.replace({5,0},[] { return 7u; });
    game.shots().reset(QueuedEgg{1,0},QueuedEgg{2,0});int pointer=-1;
    for(int x=100;x<=400;++x) {
        auto candidate=EggFlight::launch(250,EggFlight::aimAngle(250,x,30),1);const auto landing=candidate.predictLanding(game.field().grid,306);
        if(!landing) { continue; }auto grid=game.field().grid;grid.cells[std::size_t(landing->column*100+landing->row)]=1;
        grid.lastRow=std::max(grid.lastRow,float(landing->row));if(resolveEggMatch(grid,*landing,1).matched.size()==3) { pointer=x;break; }
    }
    expect(pointer>=0,"No genuine snapshot match trajectory");game.aim(pointer,30);expect(game.click().accepted,"Match shot was rejected");
    for(int i=0;i<170 && game.impacts().empty();++i) { tick(game,*actor); }
    expect(game.score()>0 && !game.shells().empty() && !game.debris().hatchlings.empty() && !game.explosions().empty() &&
        !game.scorePopups().empty() && game.bonuses().collections().size()==2,"Real match did not create its score, marked-egg, dynamite and bonus effects");
    auto restored=restoreEndless(captureEndless(game,actor,881));same(game,actor,881,restored);
    for(int i=0;i<90;++i) {
        tick(game,*actor);tick(*restored.game,*restored.sidebarActor);same(game,actor,881,restored);
        if(i==29) {
            expect((game.bonusMask()&32)!=0 && game.field().width>306,"Restored bonus did not activate and widen the field");
            restored=restoreEndless(captureEndless(game,actor,881));same(game,actor,881,restored);
        }
    }
    expect(game.whirleys().empty(),"Fixture unexpectedly advanced the long Kroney clock");
}
void actorsAndTransforms() {
    EndlessRuntime game(2,819);auto actor=std::make_shared<ComboAnnouncements>();actor->show(1);
    game.aimScripted(250,123);game.shots().loadedSparkForDraw()=1.5f;
    game.beginScriptedCharge(4,7);for(int i=0;i<31;++i) { game.update(); }
    auto restored=restoreEndless(captureEndless(game,actor,17));
    expect(restored.game->activeChargeSwap() && restored.game->aimPoint()==std::make_pair(250,123),"In-progress swap or pointer was not restored");
    for(int i=0;i<100;++i) { game.update();restored.game->update();same(game,actor,17,restored); }
    expect(!game.activeChargeSwap() && game.shots().loaded()->type()==4,"Restored charge swap failed to finish");
    expect(game.beginThunderbolt(),"Could not start real Thunderbolt");for(int i=0;i<19;++i) { game.update(); }
    restored=restoreEndless(captureEndless(game,actor,17));const auto frozen=game.ticks();
    for(int i=0;i<157;++i) { game.update();restored.game->update();same(game,actor,17,restored); }
    expect(!game.activeBombFlash() && game.ticks()==frozen && game.shots().loaded()->type()==0,"Restored Thunderbolt did not expire on its native update");
    for(int i=0;i<7;++i) { actor->update([](unsigned) {}); }expect(actor->request(7),"Could not queue highest actor speech");
    for(unsigned i=0;i<50+ComboAnnouncements::duration(7);++i) { actor->update([](unsigned) {}); }
    expect(actor->mouthFinished(),"No pending actor completion latch");restored=restoreEndless(captureEndless(game,actor,18));
    expect(restored.sidebarActor->mouthFinished(),"Pending actor completion latch was lost");
    unsigned reward=0;restored.sidebarActor->update([](unsigned) {},[] { return 0u; },[&] { ++reward;return false; });
    expect(reward==1&&restored.sidebarActor->mouthFinished(),"Restored pending actor failed to retry its reward");
    // A real short Kroney cycle creates a moving Whirley, which keeps its own bounds/phase.
    game.editKroney().setDuration(.1f);game.aim(250,40);expect(game.click().accepted,"Kroney fixture did not start");
    for(int i=0;i<110&&game.whirleys().empty();++i) { game.update(); }
    expect(!game.whirleys().empty(),"Native Kroney clock did not create Whirley");
    restored=restoreEndless(captureEndless(game,actor,19));
    for(int i=0;i<80;++i) { game.update();restored.game->update();same(game,actor,19,restored); }
}
void crushing() {
    EndlessRuntime game(2,99);auto actor=std::make_shared<ComboAnnouncements>();game.editMotion().setReady(true);
    game.clearScriptedGrid();game.editField().grid.originY=412;game.editField().grid.lastRow=0;game.placeScriptedEgg({4,0},3);
    game.shots().reset(QueuedEgg{1,0},{});game.aim(250,40);expect(game.click().accepted,"Loss fixture did not start");
    for(int i=0;i<400&&game.motion().phase()==EndlessMotion::Phase::Playing;++i) { game.update(); }
    expect(game.motion().phase()==EndlessMotion::Phase::Crushing,"Native danger did not begin crushing");
    auto restored=restoreEndless(captureEndless(game,actor,23));same(game,actor,23,restored);
    game.update();restored.game->update();same(game,actor,23,restored);
    for(int i=0;i<30&&game.motion().phase()!=EndlessMotion::Phase::GameOver;++i) { game.update(); }
    expect(game.motion().phase()==EndlessMotion::Phase::GameOver,"Crushing never reached Game Over");
    reject([&] { captureEndless(game,actor,0); },"Game Over snapshot accepted");
}
void nativeSynthetic(const ImageLoader& resources) {
    const auto sourceBytes=resources.readBinary("SLOT4.SAV",32*1024*1024);
    auto native=NativeEndlessSave::parse(native_endless_fixture::encode(native_endless_fixture::make(resources)));
    auto imported=importNativeEndless(native);expect(imported.game->difficulty()==2&&imported.game->score()==1250&&imported.game->gameTime()==12345&&
        imported.game->aimPoint()==std::make_pair(250,40)&&!imported.game->paused(),"Synthetic native Endless basic mapping changed");
    auto again=restoreEndless(captureEndless(*imported.game,imported.sidebarActor,imported.scoreTag));
    for(int i=0;i<180;++i) { tick(*imported.game,*imported.sidebarActor);tick(*again.game,*again.sidebarActor);same(*imported.game,imported.sidebarActor,imported.scoreTag,again); }
    for(unsigned rank : {0u,1u}) {
        auto birds=native;birds.common.game.words[612]=rank;birds.whirleys={native_endless_fixture::whirley(),native_endless_fixture::whirley(6)};
        birds.whirleys[0].words[40]=rank?0:1;birds.whirleys[0].words[76]=0x9abcde00;
        birds.whirleys[1].words[40]=rank?0:1;birds.whirleys[1].words[76]=0xfedcba01;
        imported=importNativeEndless(birds);EggRandom expected(native.common.selectionSeed,native.common.selectionSeed);
        for(int i=0;i<2;++i) { expected.fallback();expected.fallback();if(rank) { expected.fallback(); } }
        const auto selection=expected.range(20),visual=expected.fallback();
        expect(imported.game->randomPreview()==std::make_pair(selection,visual),"Native Whirley load used saved bird rank instead of current game rank for constructor MT");
        expect(imported.game->whirleys().size()==2&&!imported.game->whirleys()[0].shotPending()&&imported.game->whirleys()[1].shotPending()&&
            imported.game->whirleys()[1].eggType()==6&&imported.game->whirleys()[0].frame()==3.5f&&imported.game->whirleys()[0].collisionBounds().left==217,
            "Native Whirley fields, implicit collision bounds or low-byte pending state changed");
        again=restoreEndless(captureEndless(*imported.game,imported.sidebarActor,imported.scoreTag));
        for(int i=0;i<30;++i) { tick(*imported.game,*imported.sidebarActor);tick(*again.game,*again.sidebarActor);same(*imported.game,imported.sidebarActor,imported.scoreTag,again); }
        expect(imported.game->whirleysShot()==4,"Native pending Whirley hit was not processed after load");
    }
    auto transformed=native;auto& c=transformed.common;c.sling.words[2724]=1;c.sling.words[2732]=20;c.loaded->spark=1.25f;c.loaded->bonus=7;
    c.replacing=NativeSavedEgg{3,4,0,0,0};c.flash=NativeSaveFields{};c.flash->words={{12,30},{16,0},{20,8},{24,2}};
    c.game.words[304]=1;native_endless_fixture::gridWord(c.grid,12,326);c.grid.serializedTail[29]=1;
    imported=importNativeEndless(transformed);
    expect(imported.game->motion().phase()==EndlessMotion::Phase::Crushing&&imported.game->activeChargeSwap()&&imported.game->activeBombFlash()&&
        imported.game->shots().loaded()->type()==0&&imported.game->shots().loaded()->bonus()==0&&imported.game->shots().loadedSpark()==1.25f&&
        imported.game->shots().loaded()->x()==c.loaded->x&&imported.game->shots().loaded()->y()==c.loaded->y,
        "Native flash did not clear type/bonus in place or rejected its supported swap/crushing combination");
    again=restoreEndless(captureEndless(*imported.game,imported.sidebarActor,imported.scoreTag));
    for(int i=0;i<31;++i) { imported.game->update();again.game->update();same(*imported.game,imported.sidebarActor,imported.scoreTag,again); }
    expect(!imported.game->activeBombFlash()&&imported.game->ticks()==0,"Native loaded Thunderbolt did not keep common simulation frozen through expiry");
    auto effects=native;auto& e=effects.common;e.game.words[264]=20;e.game.words[300]=32;
    NativeSaveFields bonus;bonus.words={{8,20},{16,6},{20,20},{24,500},{32,1},{36,0},{40,32}};native_fixture::number(bonus,28,65);e.effects.push_back(bonus);
    NativeSavedObject hatch;hatch.kind=7;hatch.fields.words={{20,0},{24,0}};native_fixture::number(hatch.fields,4,120);native_fixture::number(hatch.fields,8,651);
    native_fixture::number(hatch.fields,28,0);native_fixture::number(hatch.fields,32,.4f);e.scene.push_back(hatch);
    NativeSavedObject popup;popup.kind=6;popup.fields.words={{20,2},{24,1},{28,4},{32,150}};popup.fields.strings={{16,"50"}};
    native_fixture::number(popup.fields,4,250);native_fixture::number(popup.fields,8,100);native_fixture::number(popup.fields,36,.5f);e.popups.push_back(popup);
    imported=importNativeEndless(effects);
    expect(imported.game->pendingBonus()==20&&imported.game->bonusMask()==32&&imported.game->bonuses().effects()[0].radius==65&&
        imported.game->scorePopups().size()==1&&imported.game->debris().hatchlings.size()==1,"Native bonuses, pending reward, scene and late popup were not imported");
    again=restoreEndless(captureEndless(*imported.game,imported.sidebarActor,imported.scoreTag));
    tick(*imported.game,*imported.sidebarActor);tick(*again.game,*again.sidebarActor);same(*imported.game,imported.sidebarActor,imported.scoreTag,again);
    expect(imported.game->rewardsIssued()==1&&imported.game->pendingBonus()==20&&imported.game->field().width==307,"Loaded reward or width phase did not continue after Update");
    auto recoil=native;recoil.common.game.words[312]=std::uint32_t(-21);recoil.common.game.words[316]=13;
    imported=importNativeEndless(recoil);again=restoreEndless(captureEndless(*imported.game,imported.sidebarActor,imported.scoreTag));
    expect(imported.game->recoilX()==-21&&again.game->recoilX()==-21,"Native or port save lost X recoil");
    expect(imported.game->takeDrawOffset()==std::make_pair(-21,13)&&again.game->takeDrawOffset()==std::make_pair(-21,13)&&
        imported.game->recoilX()==-10&&imported.game->recoilY()==6,"Draw did not damp both saved recoil coordinates toward zero");same(*imported.game,imported.sidebarActor,imported.scoreTag,again);
    effects.common.game.words[312]=std::uint32_t(-21);imported=importNativeEndless(effects);const auto rng=imported.game->randomPreview();imported.game->takeDrawOffset();
    expect(imported.game->recoilX()==-21&&imported.game->randomPreview()!=rng,"Geometry shake consumed stored X recoil or failed to consume its own MT draws");
    auto loop=native;native_fixture::number(loop.kroney,24,4);loop.common.flash=NativeSaveFields{};loop.common.flash->words={{12,30},{16,1},{20,8},{24,2}};
    imported=importNativeEndless(loop);expect(!imported.game->kroney().soundLoopDesired(),"Native import invented an unsaved sound-loop instance");
    for(int i=0;i<31;++i) { imported.game->update();expect(!imported.game->kroney().soundLoopDesired(),"Frozen loaded flash enabled the native Kroney loop before its first ordinary Update"); }
    imported.game->update();expect(imported.game->kroney().soundLoopDesired(),"First ordinary Kroney Update did not enable the strict3..5 loop");
    for(unsigned kind=0;kind<5;++kind) { auto bad=native;
        if(kind==0) { bad.common.game.words[305]=1; }if(kind==1) { bad.common.game.words[306]=1; }if(kind==2) { bad.common.game.words[128]=1; }
        if(kind==3) { bad.common.game.words[108]=1; }if(kind==4) { bad.descent.words[24]=99; }
        reject([&] { importNativeEndless(bad); },"Unsupported native Endless state accepted");
    }
    expect(resources.readBinary("SLOT4.SAV",32*1024*1024)==sourceBytes,"Synthetic Endless importer changed the supplied Stomped save");
}

}
int main(int argc,char** argv) {
    try {
        expect(argc==2||argc==3,"Expected build directory and optional original data directory");
        const auto directory=std::filesystem::u8path(argv[1])/("endless-snapshot-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        std::filesystem::create_directories(directory);struct Cleanup { std::filesystem::path path;~Cleanup() { std::error_code e;std::filesystem::remove_all(path,e); } } cleanup{directory};
        for(int skill=1;skill<=3;++skill) { for(unsigned elapsed:{0u,1u,137u}) { roundtrip(skill,elapsed); } }matchEffects();actorsAndTransforms();crushing();
        EndlessRuntime game(2,819);auto actor=std::make_shared<ComboAnnouncements>();actor->enableBlink();actor->show();
        expect(game.aimPoint()==std::make_pair(250,0),"Fresh Endless pointer changed");game.aim(250,123);game.setPaused(true);
        EndlessShotGates gates;gates.dialog340=true;gates.countdown336=1;gates.inputBlocked580=1;game.setGates(gates);game.continueWidthPhase(true);
        auto snapshot=captureEndless(game,actor,INT32_MIN);auto restored=restoreEndless(snapshot);
        expect(restored.game->paused()&&restored.game->widthPhase()&&restored.game->aimPoint()==std::make_pair(250,123)&&restored.scoreTag==INT32_MIN&&
            !restored.game->scriptGates().dialog340&&!restored.game->scriptGates().countdown336&&!restored.game->scriptGates().inputBlocked580,
            "Pause, width phase, pointer, score tag or transient gates restored incorrectly");
        const auto path=directory/"slot.dsv";snapshot.description="Endless test";snapshot.thumbnail=Image{60,60,std::vector<std::uint32_t>(3600,0xff198753u)};
        saveEndless(path,snapshot);auto loaded=readEndless(path);auto valid=read(path);
        expect(std::string(valid.begin(),valid.begin()+8)=="DYNEND01"&&valid[8]==1&&loaded.stateVersion==1&&loaded.state==snapshot.state&&
            loaded.description==snapshot.description&&loaded.thumbnail->pixels==snapshot.thumbnail->pixels,"Endless envelope/preview did not round-trip");
        reject([&] { readStomped(path); },"Endless accepted as Stomped");reject([&] { readTimeTrial(path); },"Endless accepted as Time Trial");
        for(unsigned kind=0;kind<5;++kind) { auto damaged=valid;
            if(kind==0) { damaged.resize(10); }if(kind==1) { damaged[40]^=1; }if(kind==2) { damaged[8]=2;restamp(damaged); }
            if(kind==3) { damaged[0]='X';restamp(damaged); }if(kind==4) { damaged.insert(damaged.end()-8,0);restamp(damaged); }
            write(path,damaged);reject([&] { readEndless(path); },"Malformed Endless envelope accepted");
        }
        write(path,valid);auto malformed=snapshot;malformed.state.push_back(0);
        reject([&] { restoreEndless(malformed); },"Trailing simulation bytes accepted");reject([&] { saveEndless(path,malformed); },"Invalid simulation written");expect(read(path)==valid,"Invalid state damaged existing slot");
        malformed=snapshot;malformed.difficulty=1;reject([&] { restoreEndless(malformed); },"Conflicting difficulty accepted");
        malformed=snapshot;malformed.state.resize(11);reject([&] { restoreEndless(malformed); },"Truncated state accepted");
        malformed=snapshot;malformed.description=std::string(20,'x');reject([&] { saveEndless(path,malformed); },"Oversized description accepted");
        malformed=snapshot;malformed.thumbnail=Image{1,1,{0}};reject([&] { saveEndless(path,malformed); },"Invalid thumbnail accepted");
        std::filesystem::create_directory(path.u8string()+".tmp");reject([&] { saveEndless(path,snapshot); },"Blocked atomic replacement succeeded");expect(read(path)==valid,"Failed replacement damaged existing slot");
        EndlessRuntime tutorial(2,0,true);reject([&] { captureEndless(tutorial,actor,0); },"Tutorial accepted");reject([&] { captureEndless(game,{},0); },"Absent shared Sidebar accepted");
        if(argc==3) { nativeSynthetic(ImageLoader(std::filesystem::u8path(argv[2]))); }
        std::cout<<"Endless snapshot checks passed\n";return 0;
    } catch(const std::exception& e) { std::cerr<<e.what()<<'\n';return 1; }
}
