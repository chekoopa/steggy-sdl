#include "time_trial_snapshot.h"
#include "native_time_trial_save.h"
#include "stomped_snapshot.h"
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
void tick(TimeTrialRuntime& game,ComboAnnouncements& actor) {
    if(game.paused()) { return; }
    actor.update([](unsigned) {},[&] { return game.visualRandom()->Next(); });game.update();
}
void same(const TimeTrialRuntime& game,const std::shared_ptr<ComboAnnouncements>& actor,std::int32_t tag,const RestoredTimeTrial& other) {
    expect(game.aimPoint()==other.game->aimPoint(),"Snapshot lost the actual aim point");
    expect(captureTimeTrial(game,actor,tag).state==captureTimeTrial(*other.game,other.sidebarActor,other.scoreTag).state,
        "Exact simulation, scene, Sidebar, tag or RNG state did not round-trip");
}
void roundtrip(int difficulty,unsigned elapsed) {
    TimeTrialRuntime game(difficulty,817232);auto actor=std::make_shared<ComboAnnouncements>();actor->enableBlink();actor->show();actor->request(3);
    for(unsigned i=0;i<elapsed;++i) { tick(game,*actor); }
    if(elapsed>100) { game.recordRowsDraw();game.aim(263,20);expect(game.click().accepted,"Round-trip fixture did not launch");for(int i=0;i<11;++i) { tick(game,*actor); } }
    const auto snapshot=captureTimeTrial(game,actor,-1234);auto restored=restoreTimeTrial(snapshot);same(game,actor,-1234,restored);
    expect(actor.get()!=restored.sidebarActor.get() && game.visualRandom()!=restored.game->visualRandom(),"Restore retained aliases to original simulation");
    for(unsigned i=0;i<600;++i) {
        if(i%73==0) { const int x=120+int(i%270);game.aim(x,20);restored.game->aim(x,20);expect(game.click().accepted==restored.game->click().accepted,"Restored input gate diverged"); }
        tick(game,*actor);tick(*restored.game,*restored.sidebarActor);same(game,actor,-1234,restored);
    }
}
void matchEffects() {
    TimeTrialRuntime game(2,3391);auto actor=std::make_shared<ComboAnnouncements>();actor->enableBlink();actor->show(1);
    game.clearScriptedGrid();game.editField().grid.originY=31;game.editField().grid.lastRow=1;game.editMotion().setReady(true);
    game.placeScriptedEgg({0,0},2);game.placeScriptedEgg({6,0},1);game.placeScriptedEgg({7,0},1);game.placeScriptedEgg({6,1},3);
    expect(game.editField().hatchMarks.mark(game.editField().grid,{6,0},1400),"Fixed native hatch marker was not created");
    game.editField().dynamites.replace({7,0},[] { return 7u; });
    game.shots().reset(QueuedEgg{1,0},QueuedEgg{2,0});int pointer=-1;
    for(int x=100;x<=400;++x) {
        const auto candidate=EggFlight::launch(250,EggFlight::aimAngle(250,x,30),1);const auto landing=candidate.predictLanding(game.field().grid,416);
        if(!landing) { continue; }auto grid=game.field().grid;grid.cells[std::size_t(landing->column*100+landing->row)]=1;
        grid.lastRow=std::max(grid.lastRow,float(landing->row));if(resolveEggMatch(grid,*landing,1).matched.size()==3) { pointer=x;break; }
    }
    expect(pointer>=0,"No genuine snapshot match trajectory");
    auto marked=restoreTimeTrial(captureTimeTrial(game,actor,881));same(game,actor,881,marked);
    expect(marked.game->field().hatchMarks.objects().size()==1 && marked.game->field().dynamites.count()==1,"Grid marker or dynamite was dropped");
    game.aim(pointer,30);expect(game.click().accepted,"Match shot was rejected");
    for(int i=0;i<170 && game.impacts().empty();++i) { tick(game,*actor); }
    expect(!game.won() && game.eggsBroken()==28 && !game.shells().empty() && !game.debris().hatchlings.empty() &&
        !game.explosions().empty(),"Real match did not create shell, hatchling and dynamite effects");
    auto restored=restoreTimeTrial(captureTimeTrial(game,actor,881));same(game,actor,881,restored);
    for(int i=0;i<220;++i) { tick(game,*actor);tick(*restored.game,*restored.sidebarActor);same(game,actor,881,restored); }
    game.clearScriptedGrid();game.editField().grid.lastRow=0;game.update();expect(game.won(),"No real empty-field win");
    reject([&] { captureTimeTrial(game,actor,0); },"Won Time Trial was saved");
}
void pendingMouth(const std::filesystem::path& directory) {
    TimeTrialRuntime game(2,819);auto actor=std::make_shared<ComboAnnouncements>();actor->show(1);
    for(int i=0;i<7;++i) { actor->update([](unsigned) {}); }expect(actor->request(7),"Could not queue highest actor speech");
    for(unsigned i=0;i<50+ComboAnnouncements::duration(7)-1;++i) { actor->update([](unsigned) {}); }
    expect(actor->speaking()&&!actor->mouthFinished(),"Legacy mouth fixture did not stop before completion");
    const auto legacy=captureTimeTrial(game,actor,74,1);const auto path=directory/"actor-legacy.dsv";saveTimeTrial(path,legacy);
    const auto loaded=readTimeTrial(path);auto old=restoreTimeTrial(loaded);
    expect(loaded.stateVersion==1&&read(path)[8]==1&&!old.sidebarActor->mouthFinished()&&old.sidebarActor->speaking(),"Time Trial version1 did not restore old ongoing mouth state");
    old.sidebarActor->update([](unsigned) {});actor->update([](unsigned) {});
    expect(old.sidebarActor->mouthFinished()&&actor->mouthFinished(),"Legacy ongoing mouth failed to complete on a future update");
    const auto snapshot=captureTimeTrial(game,actor,74);saveTimeTrial(path,snapshot);auto current=readTimeTrial(path);auto restored=restoreTimeTrial(current);
    expect(current.stateVersion==2&&read(path)[8]==2&&current.state.size()==legacy.state.size()+1&&restored.sidebarActor->mouthFinished()&&restored.sidebarActor->caption()==7,
        "Time Trial version2 lost completion latch or changed unrelated legacy fields");
    reject([&] { captureTimeTrial(game,actor,74,1); },"Time Trial version1 silently discarded a pending completion");
    unsigned rewards=0,voices=0;
    for(int i=0;i<3;++i) { restored.sidebarActor->update([&](unsigned) { ++voices; },[] { return 0u; },[&] { ++rewards;return false; }); }
    expect(rewards==3&&voices==0&&restored.sidebarActor->mouthFinished()&&restored.sidebarActor->caption()==0,"Restored completion did not retry deferred reward without repeating voice");
    restored=restoreTimeTrial(captureTimeTrial(*restored.game,restored.sidebarActor,restored.scoreTag));
    restored.sidebarActor->update([&](unsigned) { ++voices; },[] { return 0u; },[&] { ++rewards;return true; });
    restored.sidebarActor->update([&](unsigned) { ++voices; },[] { return 0u; },[&] { ++rewards;return true; });
    expect(rewards==4&&voices==0&&!restored.sidebarActor->mouthFinished(),"Successful restored reward was repeated or latch survived");
    actor=std::make_shared<ComboAnnouncements>();actor->show(1);for(int i=0;i<7;++i) { actor->update([](unsigned) {}); }actor->request(1);
    for(unsigned i=0;i<50+ComboAnnouncements::duration(1);++i) { actor->update([](unsigned) {}); }
    restored=restoreTimeTrial(captureTimeTrial(game,actor,75));expect(restored.sidebarActor->mouthFinished(),"Lower-rank completion latch was not serialized");
    restored.sidebarActor->update([](unsigned) {},[] { return 0u; },[&] { ++rewards;return true; });
    expect(!restored.sidebarActor->mouthFinished()&&restored.sidebarActor->caption()==0&&rewards==4,"Lower-rank completion called the reward or failed to hide");
}
}
int main(int argc,char** argv) {
    try {
        expect(argc==2 || argc==3,"Expected build directory and optional original data directory");
        const auto directory=std::filesystem::u8path(argv[1])/("time-trial-snapshot-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        std::filesystem::create_directories(directory);struct Cleanup { std::filesystem::path path;~Cleanup() { std::error_code e;std::filesystem::remove_all(path,e); } } cleanup{directory};
        for(int skill=1;skill<=3;++skill) { for(unsigned elapsed:{0u,1u,137u}) { roundtrip(skill,elapsed); } }matchEffects();pendingMouth(directory);
        TimeTrialRuntime game(2,819);auto actor=std::make_shared<ComboAnnouncements>();actor->enableBlink();actor->show();
        expect(game.aimPoint()==std::make_pair(250,0),"Fresh Time Trial aim point changed");
        game.aim(250,123);game.setPaused(true);
        EndlessShotGates gates;gates.dialog340=true;gates.countdown336=1;gates.inputBlocked580=1;game.setGates(gates);
        auto snapshot=captureTimeTrial(game,actor,INT32_MIN);auto restored=restoreTimeTrial(snapshot);
        expect(restored.game->aimPoint()==std::make_pair(250,123) && restored.game->aimAngle()==0,"Snapshot reconstructed the pointer from its angle");
        expect(restored.game->paused() && restored.scoreTag==INT32_MIN && restored.game->scriptGates().countdown336==0 &&
            !restored.game->scriptGates().dialog340 && !restored.game->scriptGates().inputBlocked580,"Manual pause or unsaved modal gates were restored incorrectly");
        const auto path=directory/"slot.dsv";snapshot.description="Time Trial test";snapshot.thumbnail=Image{60,60,std::vector<std::uint32_t>(3600,0xff198753u)};
        saveTimeTrial(path,snapshot);auto loaded=readTimeTrial(path);auto valid=read(path);
        expect(std::string(valid.begin(),valid.begin()+8)=="DYNTTR01" && valid[8]==2&&loaded.stateVersion==2&&loaded.state==snapshot.state && loaded.description==snapshot.description &&
            loaded.thumbnail->pixels==snapshot.thumbnail->pixels,"Time Trial envelope/preview did not round-trip");
        reject([&] { readStomped(path); },"Time Trial was accepted as a Stomped snapshot");
        auto stomped=directory/"stomped.dsv";saveStomped(stomped,{"default.egg",2,0,{1},11,{}, {}});
        reject([&] { readTimeTrial(stomped); },"Stomped was accepted as a Time Trial snapshot");
        for(unsigned kind=0;kind<5;++kind) {
            auto damaged=valid;
            if(kind==0) { damaged.resize(10); }
            if(kind==1) { damaged[40]^=1; }
            if(kind==2) { damaged[8]=3;restamp(damaged); }
            if(kind==3) { damaged[0]='X';restamp(damaged); }
            if(kind==4) { damaged.insert(damaged.end()-8,0);restamp(damaged); }
            write(path,damaged);reject([&] { readTimeTrial(path); },"Malformed Time Trial envelope accepted");
        }
        write(path,valid);auto malformed=snapshot;malformed.state.push_back(0);
        reject([&] { restoreTimeTrial(malformed); },"Trailing simulation bytes accepted");
        reject([&] { saveTimeTrial(path,malformed); },"Invalid simulation was written");expect(read(path)==valid,"Invalid state damaged existing slot");
        malformed=snapshot;malformed.difficulty=1;reject([&] { restoreTimeTrial(malformed); },"Conflicting difficulty metadata accepted");
        malformed=snapshot;malformed.state.resize(11);reject([&] { restoreTimeTrial(malformed); },"Truncated simulation accepted");
        malformed=snapshot;malformed.description=std::string(20,'x');reject([&] { saveTimeTrial(path,malformed); },"Oversized description accepted");
        malformed=snapshot;malformed.thumbnail=Image{1,1,{0}};reject([&] { saveTimeTrial(path,malformed); },"Invalid thumbnail accepted");
        std::filesystem::create_directory(path.u8string()+".tmp");reject([&] { saveTimeTrial(path,snapshot); },"Blocked atomic replacement succeeded");
        expect(read(path)==valid,"Failed atomic replacement damaged existing slot");
        TimeTrialRuntime tutorial(2,0,true);reject([&] { captureTimeTrial(tutorial,actor,0); },"Tutorial snapshot accepted");
        reject([&] { captureTimeTrial(game,{},0); },"Absent shared Sidebar accepted");
        if(argc==3) {
            const auto native=NativeTimeTrialSave::parse(read(std::filesystem::u8path(argv[2])/"SLOT0.SAV"));
            auto imported=importNativeTimeTrial(native);const auto& source=native.common;const auto& g=source.game;
            expect(imported.game->field().grid.cells==source.grid.cells && imported.game->field().grid.originY==source.grid.originY &&
                imported.game->field().grid.lastRow==source.grid.lastRow && imported.game->field().dynamites.count()==source.grid.attachments.size(),
                "Native finite grid or reconstructed dynamites changed");
            expect(imported.scoreTag==g.integer(576) && imported.game->gameTime()==unsigned(g.integer(460)) && imported.game->elapsedTicks()==g.integer(568) &&
                imported.game->eggsBroken()==unsigned(g.integer(584)) && imported.game->eggsDropped()==unsigned(g.integer(588)) &&
                imported.game->maximumRows()==unsigned(g.integer(592)) && imported.game->motion().entryTarget()==g.integer(260) &&
                imported.game->ready()==g.flag(256) && imported.game->started()==g.flag(176) && !imported.game->paused(),"Native Time Trial member mapping changed");
            expect(imported.game->aimPoint()==std::make_pair(source.sling.integer(2636),source.sling.integer(2640)),"Native aim point was reset or read from the wrong sling offsets");
            expect(imported.game->shots().loaded()->type()==source.loaded->type && imported.game->shots().loaded()->x()==source.loaded->x &&
                imported.game->shots().loaded()->y()==source.loaded->y && imported.game->shots().feeder().held()->egg.type==source.held->type,
                "Native loaded or held charge was reselected/repositioned");
            const auto port=captureTimeTrial(*imported.game,imported.sidebarActor,imported.scoreTag);auto again=restoreTimeTrial(port);
            for(unsigned i=0;i<350;++i) {
                if(i%79==0) { imported.game->aim(200,20);again.game->aim(200,20);imported.game->click();again.game->click(); }
                tick(*imported.game,*imported.sidebarActor);tick(*again.game,*again.sidebarActor);same(*imported.game,imported.sidebarActor,imported.scoreTag,again);
            }
            for(unsigned kind=0;kind<5;++kind) { auto invalid=native;
                if(kind==0) { invalid.common.game.words[305]=1; }
                if(kind==1) { invalid.common.game.words[104]=490; }
                if(kind==2) { invalid.common.game.words[128]=1; }
                if(kind==3) { invalid.common.replacing=NativeSavedEgg{}; }
                if(kind==4) { invalid.common.game.words[568]=42; }
                reject([&] { importNativeTimeTrial(invalid); },"Unsupported native Time Trial state was accepted");
            }
        }
        std::cout<<"Time Trial snapshot checks passed\n";return 0;
    } catch(const std::exception& e) { std::cerr<<e.what()<<'\n';return 1; }
}
