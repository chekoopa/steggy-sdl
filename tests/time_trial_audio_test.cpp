#include "time_trial_runtime.h"
#include "time_trial_snapshot.h"
#include "audio_sink.h"
#include "native_time_trial_save.h"
#include <algorithm>
#include <array>
#include <iostream>
#include <set>
#include <stdexcept>
namespace {
void expect(bool v,const char* s) { if(!v) { throw std::runtime_error(s); } }
struct Audio : AudioSink {
    std::vector<std::string> events;
    std::vector<std::pair<SoundLoop,bool>> loops;
    void sound(const char* s) override { events.emplace_back(s); }
    void loop(SoundLoop s,bool on) override { loops.emplace_back(s,on); }
    std::size_t count(const char* s) const { return std::size_t(std::count(events.begin(),events.end(),s)); }
};
const char* voice(unsigned word) {
    constexpr const char* names[]={"","fireinthehole","charge","kaboom","blastit"};
    expect(word>=1&&word<=4,"Invalid native Tank word frame");return names[word];
}
std::size_t voices(const Audio& a) { return a.count("fireinthehole")+a.count("charge")+a.count("kaboom")+a.count("blastit"); }
std::vector<std::uint8_t> state(const TimeTrialRuntime& game) { return captureTimeTrial(game,std::make_shared<ComboAnnouncements>(),0).state; }
void same(const TimeTrialRuntime& a,const TimeTrialRuntime& b) { expect(state(a)==state(b)&&a.randomPreview()==b.randomPreview(),"Attaching audio changed simulation or either RNG stream"); }
void field(TimeTrialRuntime& game,bool danger=false) {
    game.clearScriptedGrid();game.editMotion().setReady(true);game.setGates({});
    game.editField().grid.originY=danger?300:31;game.editField().grid.lastRow=0;
    game.placeScriptedEgg({0,0},3); // Keep the game unfinished for exact snapshots.
}
int trajectory(const TimeTrialRuntime& game,unsigned type,unsigned count) {
    for(int x=70;x<=430;++x) {
        const auto landing=EggFlight::launch(250,EggFlight::aimAngle(250,x,30),type).predictLanding(game.field().grid,416);
        if(!landing) { continue; }auto grid=game.field().grid;
        grid.cells[std::size_t(landing->column*100+landing->row)]=type;grid.lastRow=std::max(grid.lastRow,float(landing->row));
        if(resolveEggMatch(grid,*landing,type).matched.size()==count) { return x; }
    }throw std::runtime_error("No genuine audio-fixture match trajectory");
}
void matchField(TimeTrialRuntime& game,bool danger=false,bool marked=false) {
    field(game,danger);for(int col=5;col<=8;++col) { game.placeScriptedEgg({col,0},1); }
    if(marked) { expect(game.editField().hatchMarks.mark(game.editField().grid,{6,0},1400),"Audio fixture failed native hatch marker"); }
    game.shots().reset(QueuedEgg{1,0},QueuedEgg{2,0});game.aim(trajectory(game,1,5),30);
    expect(game.click().flightId.has_value(),"Audio fixture did not launch actual match flight");
}
void toImpact(TimeTrialRuntime& a,TimeTrialRuntime& b) {
    for(int i=0;i<180&&a.impacts().empty();++i) { a.update();b.update();same(a,b); }
    expect(a.impacts().size()==1&&b.impacts().size()==1,"Actual audio fixture never reached exactly one impact");
}
void variantsAndRestore() {
    std::set<unsigned> words;
    for(unsigned seed=1;seed<=96&&words.size()<4;++seed) {
        TimeTrialRuntime a(2,seed),b(2,seed);Audio audio;a.setAudio(&audio);matchField(a);matchField(b);toImpact(a,b);
        expect(a.impacts()[0].resolution.matched.size()==5&&a.tank().pose()==Tank::Pose::Speaking,"Five-egg match failed to select native Tank speech");
        const auto word=a.tank().wordFrame();words.insert(word);
        expect(audio.events==std::vector<std::string>{"egglands","breakegg","explosion",voice(word)},"Match callback SFX order or selected Tank voice differs from native");
        auto restored=restoreTimeTrial(captureTimeTrial(a,std::make_shared<ComboAnnouncements>(),77));Audio restoredAudio;
        restored.game->setAudio(&restoredAudio);restored.game->setAudio(&restoredAudio);
        expect(restoredAudio.events.empty(),"Restoring or attaching audio replayed persistent Tank speech");same(a,*restored.game);
        const auto count=audio.events.size();a.setPaused(true);b.setPaused(true);restored.game->setPaused(true);
        for(int i=0;i<6;++i) { a.update();b.update();restored.game->update(); }
        expect(audio.events.size()==count&&restoredAudio.events.empty(),"Paused reaction replayed an impact sound");
        a.setPaused(false);b.setPaused(false);restored.game->setPaused(false);
        EndlessShotGates gate;gate.countdown336=1;a.setGates(gate);b.setGates(gate);restored.game->setGates(gate);
        for(int i=0;i<6;++i) { a.update();b.update();restored.game->update(); }
        expect(audio.events.size()==count&&restoredAudio.events.empty(),"Countdown gate replayed retained impact sound");
        a.setGates({});b.setGates({});restored.game->setGates({});
        for(int i=0;i<160;++i) { a.update();b.update();restored.game->update();same(a,b);same(a,*restored.game); }
        expect(voices(audio)==1&&voices(restoredAudio)==0,"Persistent speaking/update replayed its one-shot Tank voice");
        a.setAudio(nullptr);a.setAudio(&audio);expect(voices(audio)==1,"Reattaching sound sink replayed native speech");
    }expect(words.size()==4,"Deterministic seed search did not cover all four native Tank variants");
}
void dangerSpeech() {
    TimeTrialRuntime a(2,819),b(2,819);Audio audio;a.setAudio(&audio);matchField(a,true);matchField(b,true);toImpact(a,b);
    expect(a.dangerTicks()>0&&a.tank().pose()==Tank::Pose::Speaking&&voices(audio)==1,"Time Trial danger suppressed normal Tank reaction");
    for(int i=0;i<200;++i) { a.update();b.update();same(a,b); }
    expect(audio.loops.empty(),"Time Trial emitted Endless panic sound loops");
}
void stageBeforeImpact(TimeTrialRuntime& game,std::size_t index) {
    auto flight=game.shots().flights().at(index).egg;auto grid=game.field().grid;
    for(unsigned i=0;i<180;++i) {
        const auto previous=flight;flight.update(grid,416);
        if(flight.state()!=EggFlight::State::Flying) { game.shots().flightsForDraw().at(index).egg=previous;return; }
    }throw std::runtime_error("Flight staging never approached an actual impact");
}
void bombDrawAndOrder() {
    TimeTrialRuntime a(2,819),b(2,819);Audio audio;a.setAudio(&audio);
    for(auto* game:{&a,&b}) {
        field(*game);game->shots().reset(QueuedEgg{0,0},QueuedEgg{2,0});game->aim(250,30);
        expect(game->click().flightId.has_value(),"Bomb fixture did not launch actual bomb");stageBeforeImpact(*game,0);
    }
    auto random=a.randomState();random.fallback();random.fallback();random.fallback();
    const auto selection=random.range(20);const auto fallback=random.fallback();a.update();b.update();same(a,b);
    expect(a.impacts().size()==1&&a.impacts()[0].state==EggFlight::State::Detonated&&a.impacts()[0].resolution.bombHits==0,"Empty blast did not follow actual bomb flight");
    expect(a.randomPreview()==std::make_pair(selection,fallback),"Bomb failed mandatory Tank draw after two idle-eye MT draws");
    expect(audio.events==std::vector<std::string>{"explosion","kaboom"}&&a.tank().wordFrame()==3,"Bomb sound order or forced native kaboom phrase differs");
}
void occupiedBombTargets() {
    TimeTrialRuntime a(2,819),b(2,819);Audio audio;a.setAudio(&audio);
    for(auto* game:{&a,&b}) {
        field(*game);game->placeScriptedEgg({6,0},1);game->placeScriptedEgg({7,0},2);game->placeScriptedEgg({5,0},4);
        for(const auto p:{EggCellPosition{6,0},EggCellPosition{7,0}}) {
            expect(game->editField().hatchMarks.mark(game->editField().grid,p,1400),"Occupied bomb fixture could not mark a real target");
        }
        game->shots().reset(QueuedEgg{0,0},QueuedEgg{2,0});game->aim(250,30);
        expect(game->click().flightId.has_value(),"Occupied bomb fixture did not launch");stageBeforeImpact(*game,0);
    }
    const auto original=a.field().grid;a.update();b.update();same(a,b);
    expect(a.impacts().size()==1&&a.impacts()[0].resolution.bombHits>=2,"Bomb fixture missed occupied targets");
    const auto& resolution=a.impacts()[0].resolution;std::vector<std::string> expected{"explosion","kaboom"};unsigned marked=0;
    for(const auto p:resolution.bombTargets) { expected.emplace_back("explosion");if(original.cell(p.column,p.row)&0x100u) { expected.emplace_back("mama1");++marked; } }
    expect(marked==2&&audio.events==expected,"Occupied bomb target explosion did not precede its own mama/debris callback");
    expect(a.explosions().size()==resolution.bombTargets.size()+1&&a.shells().size()>=8,"Bomb target fixture lost its actual flashes/shells");
    expect(a.explosions()[1].drawOrder<a.shells()[0].drawOrder&&a.explosions()[2].drawOrder>a.shells()[3].drawOrder,"Bomb target scene order batches all flashes ahead of target debris");
    const auto count=audio.events.size();a.setPaused(true);b.setPaused(true);a.update();b.update();same(a,b);
    expect(audio.events.size()==count,"Paused bomb impact repeated occupied-target sounds");
}
void simultaneousImpacts() {
    TimeTrialRuntime a(2,941),b(2,941);Audio audio;a.setAudio(&audio);
    for(auto* game:{&a,&b}) {
        field(*game);for(int col=2;col<=5;++col) { game->placeScriptedEgg({col,0},1); }
        for(int col=8;col<=11;++col) { game->placeScriptedEgg({col,0},2); }
        game->shots().reset(QueuedEgg{1,0},QueuedEgg{3,0});game->aim(trajectory(*game,1,5),30);
        expect(game->click().flightId.has_value(),"First simultaneous shot was rejected");
        game->shots().load({2,0});game->aim(trajectory(*game,2,5),30);expect(game->click().flightId.has_value(),"Second simultaneous shot was rejected");
        stageBeforeImpact(*game,0);stageBeforeImpact(*game,1);
    }
    a.update();b.update();same(a,b);
    expect(a.impacts().size()==2&&a.impacts()[0].resolution.matched.size()==5&&a.impacts()[1].resolution.matched.size()==5,"Same-tick flight fixture did not resolve both real matches");
    expect(audio.events.size()==8&&voices(audio)==2,"Same-tick impacts lost or replaced a Tank voice callback");
    for(unsigned i:{0u,4u}) { expect(audio.events[i]=="egglands"&&audio.events[i+1]=="breakegg"&&audio.events[i+2]=="explosion","Same-tick impact sound ordering was aggregated across projectiles"); }
}
void markedRewardOrder() {
    TimeTrialRuntime a(2,819),b(2,819);Audio audio;a.setAudio(&audio);matchField(a,false,true);matchField(b,false,true);toImpact(a,b);
    expect(audio.events==std::vector<std::string>{"egglands","breakegg","explosion","mama1",voice(a.tank().wordFrame())},"Marked matched egg did not emit mama1 before Tank reaction");
    expect(a.debris().hatchlings.size()==1&&b.debris().hatchlings.size()==1,"Marked real match did not create its native hatchling");
    for(auto* game:{&a,&b}) {
        // Stage the existing, genuinely created hatchling at its natural exit.
        auto& baby=const_cast<EggDebris&>(game->debris()).hatchlings.front();baby.hold=0;baby.y=651;baby.vy=0;
        matchField(*game);stageBeforeImpact(*game,0);
    }
    audio.events.clear();a.update();b.update();same(a,b);
    expect(a.impacts().size()==1&&a.debris().hatchlings.empty(),"Reward/impact fixture missed same-tick native exit");
    expect(audio.events==std::vector<std::string>{"egglands","breakegg","explosion",voice(a.tank().wordFrame()),"reward"},"Natural hatchling reward did not follow all same-tick impact callbacks");
    a.update();b.update();same(a,b);expect(audio.count("reward")==1,"Expired hatchling reward repeated on later update");
}
void endingOrder() {
    TimeTrialRuntime game(2,819);Audio audio;game.setAudio(&audio);
    game.clearScriptedGrid();game.editMotion().setReady(true);game.editField().grid.originY=31;game.update();
    expect(game.won()&&game.winTicks()==0&&audio.events.empty(),"Winning tick updated the newborn Inchy");
    for(const unsigned target:{125u,175u}) {
        while(game.winTicks()<target-1) { game.update(); }
        // Stage a genuine projectile at its last flying pose, representing
        // a still-pending flight at the common boundary after victory.
        TimeTrialRuntime source(2,819);matchField(source);stageBeforeImpact(source,0);
        game.editField().grid=source.field().grid;
        game.shots().flightsForDraw().push_back(source.shots().flights().front());
        audio.events.clear();const auto time=game.ticks();const auto random=game.randomPreview();
        game.setPaused(true);game.update();game.setPaused(false);
        EndlessShotGates gate;gate.countdown336=1;game.setGates(gate);game.update();game.setGates({});
        expect(game.ticks()==time&&game.winTicks()==target-1&&game.randomPreview()==random&&audio.events.empty(),"Pause/countdown advanced ending boundary or replayed audio");
        game.update();expect(game.impacts().size()==1&&game.impacts().front().resolution.matched.size()==5,"Staged late flight did not make an actual match");
        expect(game.winTicks()==target&&audio.events==std::vector<std::string>{target==125?"inchypop":"xgameover","egglands","breakegg","explosion",voice(game.tank().wordFrame())},"Ending Inchy did not precede the same-tick projectile callbacks");
        const auto count=audio.events.size();game.setAudio(nullptr);game.setAudio(&audio);expect(audio.events.size()==count,"Rebinding ending audio replayed a cue");
        game.update();expect(audio.events.size()==count,"Ending boundary cue repeated on the following tick");
    }
}
void importedAlert(const std::filesystem::path& data) {
    const ImageLoader resources(data);auto saved=NativeTimeTrialSave::parse(resources.readBinary("slot0.sav",32*1024*1024));
    // Documented field changes to the supplied unfinished native save only.
    saved.common.feeder.words[48]=1;saved.common.feeder.words[52]=1;saved.common.feeder.words[56]=0;saved.common.feeder.words[16]=0;
    saved.common.game.words[176]=1;saved.common.game.words[364]=1;
    auto a=importNativeTimeTrial(saved),b=importNativeTimeTrial(saved);Audio audio;a.game->setAudio(&audio);
    a.game->update();b.game->update();same(*a.game,*b.game);
    expect(audio.events==std::vector<std::string>{"alert"},"Imported active special feeder did not emit exactly one alert callback");
    for(int i=0;i<8;++i) { a.game->update();b.game->update();same(*a.game,*b.game); }
    expect(audio.count("alert")==1,"Imported feeder repeated alert before the native clock window");
    saved.common.game.words[176]=0;saved.common.game.words[364]=0;saved.common.game.words[460]=0;saved.common.game.words[568]=0;
    saved.common.feeder.words[52]=2;
    a=importNativeTimeTrial(saved);b=importNativeTimeTrial(saved);Audio idle;a.game->setAudio(&idle);
    for(int i=0;i<8;++i) { a.game->update();b.game->update();same(*a.game,*b.game); }
    expect(idle.count("alert")==0,"Imported special feeder ignored native started gate");
}
}
int main(int argc,char** argv) {
    try { expect(argc==1||argc==2,"Expected optional original data directory");
        variantsAndRestore();dangerSpeech();bombDrawAndOrder();occupiedBombTargets();simultaneousImpacts();markedRewardOrder();endingOrder();
        if(argc==2) { importedAlert(std::filesystem::u8path(argv[1])); }
        std::cout<<"Time Trial callback SFX order, four Tank voices, bomb RNG, simultaneous impacts and transient audio restore passed\n";return 0;
    } catch(const std::exception& e) { std::cerr<<e.what()<<'\n';return 1; }
}
