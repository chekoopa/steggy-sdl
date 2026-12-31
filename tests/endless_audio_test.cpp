#include "endless_runtime.h"
#include "audio_sink.h"
#include <algorithm>
#include <iostream>
#include <set>
#include <stdexcept>

namespace {
void expect(bool v,const char* text) { if(!v) { throw std::runtime_error(text); } }
struct Audio : AudioSink {
    std::vector<std::string> events;
    std::vector<std::pair<SoundLoop,bool>> loops;
    std::function<void(const char*)> observe;
    void sound(const char* name) override { events.emplace_back(name);if(observe) { observe(name); } }
    void loop(SoundLoop which,bool active) override { loops.emplace_back(which,active); }
    std::size_t count(const char* name) const { return std::size_t(std::count(events.begin(),events.end(),name)); }
    bool active(SoundLoop which) const { for(auto i=loops.rbegin();i!=loops.rend();++i) { if(i->first==which) { return i->second; } }return false; }
};
const char* voice(unsigned frame) { constexpr const char* names[]={"","fireinthehole","charge","kaboom","blastit"};expect(frame>=1 && frame<=4,"Invalid Tank voice frame");return names[frame]; }
std::size_t voices(const Audio& a) { return a.count("fireinthehole")+a.count("charge")+a.count("kaboom")+a.count("blastit"); }
bool sameRandom(EggRandom a,EggRandom b) { for(unsigned i=0;i<64;++i) { if(a.range(20)!=b.range(20) || a.fallback()!=b.fallback()) { return false; } }return true; }
void same(const EndlessRuntime& a,const EndlessRuntime& b) {
    expect(sameRandom(a.randomState(),b.randomState()) && a.ticks()==b.ticks() && a.gameTime()==b.gameTime() && a.score()==b.score() &&
        a.comboIndex()==b.comboIndex() && a.bestCombo()==b.bestCombo() && a.scoreRank()==b.scoreRank(),"Audio binding changed RNG, time or scoring");
    expect(a.field().grid.cells==b.field().grid.cells && a.field().grid.originY==b.field().grid.originY &&
        a.field().grid.lastRow==b.field().grid.lastRow && a.field().grid.serializedTail==b.field().grid.serializedTail &&
        a.field().width==b.field().width && a.field().descent.rate()==b.field().descent.rate(),"Audio binding changed the field");
    expect(a.tank().pose()==b.tank().pose() && a.tank().wordFrame()==b.tank().wordFrame() && a.tank().mouth()==b.tank().mouth() &&
        a.shots().flights().size()==b.shots().flights().size() && a.shots().feeder().bodyOffset()==b.shots().feeder().bodyOffset() &&
        a.bonusMask()==b.bonusMask() && a.bonuses().collections().size()==b.bonuses().collections().size() &&
        a.shells().size()==b.shells().size() && a.explosions().size()==b.explosions().size() && a.debris().hatchlings.size()==b.debris().hatchlings.size() &&
        a.whirleysShot()==b.whirleysShot() && a.scorePopups().size()==b.scorePopups().size(),"Audio binding changed gameplay actors/effects");
    for(std::size_t i=0;i<a.shots().flights().size();++i) { const auto& x=a.shots().flights()[i];const auto& y=b.shots().flights()[i];
        expect(x.id==y.id && x.egg.x()==y.egg.x() && x.egg.y()==y.egg.y() && x.egg.state()==y.egg.state(),"Audio binding changed a projectile"); }
}
void field(EndlessRuntime& game,bool danger=false) {
    game.clearScriptedGrid();game.editMotion().setReady(true);game.setGates({});game.editField().grid.originY=danger?400.f:-11.f;
    game.editField().grid.lastRow=danger?0.f:5.f;game.editField().descent.setRate(0);game.editField().grid.serializedTail[23]=0;
    game.editField().hatchMarks={};game.editKroney().setDuration(100000);game.placeScriptedEgg({0,0},3);
}
int trajectory(const EndlessRuntime& game,unsigned type,unsigned count) {
    for(int x=70;x<=430;++x) {
        const auto landing=EggFlight::launch(250,EggFlight::aimAngle(250,x,30),type).predictLanding(game.field().grid,game.field().width);
        if(!landing) { continue; }auto grid=game.field().grid;grid.cells[std::size_t(landing->column*100+landing->row)]=type;
        grid.lastRow=std::max(grid.lastRow,float(landing->row));if(resolveEggMatch(grid,*landing,type).matched.size()==count) { return x; }
    }throw std::runtime_error("No genuine Endless audio match trajectory");
}
void matchField(EndlessRuntime& game,bool danger=false,bool marked=false,unsigned bonus=0) {
    field(game,danger);for(int col=5;col<=8;++col) { game.placeScriptedEgg({col,0},1); }
    if(marked) { game.setScriptedHatch({6,0},100000000); }
    game.shots().reset(QueuedEgg{1,bonus},QueuedEgg{2,0});game.aim(trajectory(game,1,5),30);
    expect(game.click().flightId.has_value(),"Audio fixture did not launch a real match");
}
void toImpact(EndlessRuntime& a,EndlessRuntime& b) {
    for(unsigned i=0;i<200;++i) { a.update();b.update();same(a,b);if(!a.impacts().empty()) { break; } }
    expect(a.impacts().size()==1 && b.impacts().size()==1,"Audio fixture never reached a real impact");
}
void variantsAndTransientBinding() {
    std::set<unsigned> words;
    for(unsigned seed=1;seed<=96 && words.size()<4;++seed) {
        EndlessRuntime a(2,seed),b(2,seed);Audio audio;a.setAudio(&audio);matchField(a);matchField(b);toImpact(a,b);
        expect(a.tank().pose()==Tank::Pose::Speaking,"Five-egg match did not select Tank speech");const auto word=a.tank().wordFrame();words.insert(word);
        expect(audio.events==std::vector<std::string>{"egglands","breakegg","explosion",voice(word)},"Match SFX were aggregated or selected the wrong synchronous Tank voice");
        const auto count=audio.events.size();a.setPaused(true);b.setPaused(true);for(unsigned i=0;i<6;++i) { a.update();b.update();same(a,b); }
        expect(audio.events.size()==count,"Pause replayed retained impact sounds");a.setPaused(false);b.setPaused(false);
        EndlessShotGates g;g.countdown336=1;a.setGates(g);b.setGates(g);for(unsigned i=0;i<6;++i) { a.update();b.update();same(a,b); }
        expect(audio.events.size()==count,"Countdown replayed retained impact sounds");g={};g.dialog340=true;a.setGates(g);b.setGates(g);
        for(unsigned i=0;i<6;++i) { a.update();b.update();same(a,b); }expect(audio.events.size()==count,"Dialog replayed retained impact sounds");
        a.setGates({});b.setGates({});for(unsigned i=0;i<160;++i) { a.update();b.update();same(a,b); }
        expect(voices(audio)==1,"Speaking updates repeated the one-shot voice");
        a.setAudio(nullptr);a.setAudio(&audio);a.setAudio(&audio);same(a,b);expect(voices(audio)==1,"Sink replacement replayed an old Tank reaction");
    }
    expect(words.size()==4,"Deterministic seed search missed a native Tank voice");
}
void stageBeforeImpact(EndlessRuntime& game,std::size_t index) {
    auto flight=game.shots().flights().at(index).egg;auto grid=game.field().grid;
    for(unsigned i=0;i<200;++i) { const auto previous=flight;flight.update(grid,game.field().width);
        if(flight.state()!=EggFlight::State::Flying) { game.shots().flightsForDraw().at(index).egg=previous;return; } }
    throw std::runtime_error("Actual flight did not approach an impact");
}
void bombsAndDanger() {
    for(bool danger:{false,true}) {
        EndlessRuntime a(2,819),b(2,819);Audio audio;a.setAudio(&audio);
        for(auto* game:{&a,&b}) { field(*game,danger);game->shots().reset(QueuedEgg{0,0},QueuedEgg{2,0});game->aim(250,30);
            expect(game->click().flightId.has_value(),"Bomb fixture did not launch");stageBeforeImpact(*game,0); }
        auto random=a.randomState();random.fallback();random.fallback();if(!danger) { random.fallback(); }
        const auto selection=random.range(20),fallback=random.fallback();a.update();b.update();same(a,b);
        expect(a.impacts().size()==1 && a.impacts().front().state==EggFlight::State::Detonated && a.impacts().front().resolution.bombHits==0 &&
            a.randomPreview()==std::make_pair(selection,fallback),"Bomb danger gate or mandatory forced-phrase MT draw differs");
        if(danger) { expect(a.dangerTicks()>0 && voices(audio)==0 && a.tank().pose()==Tank::Pose::Blink,"Endless danger did not suppress Tank speech"); }
        else { expect(audio.events==std::vector<std::string>{"explosion","kaboom"} && a.tank().wordFrame()==3,"Empty bomb explosion/forced kaboom ordering differs"); }
    }
}
void markedBombTargets() {
    EndlessRuntime a(2,819),b(2,819);Audio audio;a.setAudio(&audio);
    for(auto* game:{&a,&b}) {
        field(*game);game->placeScriptedEgg({4,0},1,8);game->setScriptedHatch({4,0},100000000);game->placeScriptedEgg({5,0},1);
        int pointer=-1;for(int x=100;x<=400;++x) {
            const auto p=EggFlight::launch(250,EggFlight::aimAngle(250,x,30),0).predictLanding(game->field().grid,game->field().width);if(!p) { continue; }
            auto grid=game->field().grid;const auto r=resolveBombBlast(grid,*p);if(r.bombHits==2 && r.matched.size()==2) { pointer=x;break; }
        }
        expect(pointer>=0,"No genuine two-target blast trajectory");game->shots().reset(QueuedEgg{0,0},QueuedEgg{2,0});game->aim(pointer,30);
        expect(game->click().flightId.has_value(),"Marked bomb failed to launch");
    }
    toImpact(a,b);std::vector<std::string> expected{"explosion","kaboom"};const auto& r=a.impacts().front().resolution;
    expect(r.bombHits==2,"Marked bomb did not hit two native targets");
    for(const auto p:r.bombTargets) { expected.emplace_back("explosion");
        const auto egg=std::find_if(r.matched.begin(),r.matched.end(),[&](const auto& e) { return e.position.column==p.column && e.position.row==p.row; });
        if(egg!=r.matched.end()) { if(egg->cell&0x1e00u) { expected.emplace_back("popbonus"); }if(egg->cell&0x100u) { expected.emplace_back("mama1"); } }
    }
    expect(audio.events==expected,"Bomb callbacks did not interleave each target explosion with its own bonus/baby destruction");
}
void simultaneousImpacts() {
    EndlessRuntime a(2,941),b(2,941);Audio audio;a.setAudio(&audio);
    for(auto* game:{&a,&b}) {
        field(*game);game->editField().width=416; // Native Widen range; leave a gap between independently staged targets.
        for(int col=2;col<=5;++col) { game->placeScriptedEgg({col,0},1); }
        for(int col=8;col<=11;++col) { game->placeScriptedEgg({col,0},2); }
        game->shots().reset(QueuedEgg{1,0},QueuedEgg{3,0});game->aim(trajectory(*game,1,5),30);expect(game->click().flightId.has_value(),"First simultaneous shot failed");
        game->shots().load({2,0});game->aim(trajectory(*game,2,5),30);expect(game->click().flightId.has_value(),"Second simultaneous shot failed");
        stageBeforeImpact(*game,0);stageBeforeImpact(*game,1);
    }
    a.update();b.update();same(a,b);
    if(a.impacts().size()!=2 || a.impacts()[0].resolution.matched.size()!=5 || a.impacts()[1].resolution.matched.size()!=5) {
        std::string detail="Same-tick actual impacts="+std::to_string(a.impacts().size());for(const auto& hit:a.impacts()) { detail+=" type"+std::to_string(hit.type)+" matched"+std::to_string(hit.resolution.matched.size())+" dropped"+std::to_string(hit.resolution.detached.size()); }
        throw std::runtime_error(detail);
    }
    expect(audio.events.size()==8 && voices(audio)==2,"Same-tick callbacks lost or replaced a Tank voice");
    for(unsigned i:{0u,4u}) { expect(audio.events[i]=="egglands" && audio.events[i+1]=="breakegg" && audio.events[i+2]=="explosion","Same-tick SFX were aggregated across projectiles"); }
}
void markedPickupAndRewardOrder() {
    EndlessRuntime a(2,819),b(2,819);Audio audio;a.setAudio(&audio);
    audio.observe=[&](const char* name) {
        unsigned eggs=0;for(auto cell:a.field().grid.cells) { if((cell&255)==1) { ++eggs; } }
        if(std::string(name)=="egglands") { expect(eggs==5,"Landing SFX was deferred until after matching"); }
        if(std::string(name)=="breakegg") { expect(eggs==0,"Match SFX ran before actual resolution"); }
    };
    matchField(a,false,true,8);matchField(b,false,true,8);toImpact(a,b);
    expect(audio.events==std::vector<std::string>{"egglands","breakegg","explosion","popbonus","mama1",voice(a.tank().wordFrame())},"Bonus/baby/Tank callback order differs");
    expect(a.debris().hatchlings.size()==1 && a.bonuses().collections().front().ticks==19,"Real marked bonus match did not create its native actors");
    audio.observe={};audio.events.clear();for(unsigned i=0;i<19;++i) { a.update();b.update();same(a,b); }
    expect(audio.events.empty(),"Point bonus activated during transit/arrival");a.update();b.update();same(a,b);
    expect(audio.events==std::vector<std::string>{"scoremultiplier"} && a.pointAwards().size()==1,"Point active-list sound was absent, duplicated or late");
    for(auto* game:{&a,&b}) {
        auto& baby=const_cast<EggDebris&>(game->debris()).hatchlings.front();baby.hold=0;baby.y=651;baby.vy=0;
        matchField(*game);stageBeforeImpact(*game,0);
    }
    audio.events.clear();a.update();b.update();same(a,b);
    expect(a.debris().hatchlings.empty() && a.rewardsIssued()==1,"Staged actual hatchling did not leave at the native boundary");
    expect(audio.events==std::vector<std::string>{"egglands","breakegg","explosion",voice(a.tank().wordFrame()),"reward"},"Reward did not follow all same-tick projectile callbacks");
    a.update();b.update();same(a,b);expect(audio.count("reward")==1,"Expired hatchling repeated its reward sound");
}
void realMultiplier() {
    EndlessRuntime a(2,418),b(2,418);Audio audio;a.setAudio(&audio);matchField(a,false,false,2);matchField(b,false,false,2);toImpact(a,b);
    for(unsigned i=0;i<20;++i) { a.update();b.update();same(a,b); }expect(a.bonusMask()==2,"Real Double pickup did not activate");
    audio.events.clear();matchField(a);matchField(b);toImpact(a,b);
    expect(audio.events==std::vector<std::string>{"egglands","breakegg","explosion","scoremultiplier",voice(a.tank().wordFrame())},"Multiplier match sound was not between common explosion and per-egg/Tank callbacks");
}
void loopsAndSuspension() {
    EndlessRuntime a(2,573),b(2,573);Audio audio;a.setAudio(&audio);matchField(a,false,false,6);matchField(b,false,false,6);toImpact(a,b);
    for(unsigned i=0;i<20;++i) { a.update();b.update();same(a,b); }
    expect((a.bonusMask()&32) && audio.active(SoundLoop::Grind),"Actual Widen effect did not request Grind");
    const auto oneShots=audio.events.size();a.setPaused(true);b.setPaused(true);expect(!audio.active(SoundLoop::Grind),"Manual pause did not stop Grind");
    a.suspendAudio(true);a.setPaused(false);b.setPaused(false);expect(!audio.active(SoundLoop::Grind),"Owner suspension lost priority over unpause");
    a.suspendAudio(false);expect(audio.active(SoundLoop::Grind),"Resuming audio lost desired Grind");
    EndlessShotGates g;g.countdown336=1;a.setGates(g);b.setGates(g);expect(!audio.active(SoundLoop::Grind),"Countdown did not stop Grind");
    a.setGates({});b.setGates({});expect(audio.active(SoundLoop::Grind),"Clearing countdown did not restore Grind");
    a.setResultsAudio(true);a.setPaused(true);b.setPaused(true);expect(audio.active(SoundLoop::Grind),"Results manual pause stopped the frozen native desired loop");
    a.suspendAudio(true);expect(!audio.active(SoundLoop::Grind),"Results owner suspension failed");a.suspendAudio(false);expect(audio.active(SoundLoop::Grind),"Results owner resume lost desired loop");
    a.setAudio(nullptr);expect(!audio.active(SoundLoop::Grind) && !audio.active(SoundLoop::TickTock),"Detaching sink leaked old loops");
    Audio replacement;a.setAudio(&replacement);expect(replacement.active(SoundLoop::Grind) && replacement.events.empty(),"New sink failed loop synchronization or replayed one-shots");
    a.setResultsAudio(false);expect(!replacement.active(SoundLoop::Grind),"Leaving results ignored manual pause");same(a,b);
    expect(audio.events.size()==oneShots,"Passive binding/pause/focus callbacks replayed SFX");
    expect(std::none_of(audio.loops.begin(),audio.loops.end(),[](auto p) { return p.first==SoundLoop::Rumble; }),"Endless used the Stomped Rumble loop");a.setAudio(nullptr);
    for(float seconds:{3.f,4.f,5.f}) {
        EndlessRuntime clock(2,612);Audio recorded;clock.setAudio(&recorded);clock.editKroney().setDuration(seconds);
        for(unsigned i=0;i<49;++i) { clock.update(); }
        expect(!clock.started() && recorded.active(SoundLoop::TickTock)==(seconds==4.f),"TickTock lost strict3<remaining<5 or invented a started gate");clock.setAudio(nullptr);
    }
}
void realWhirleyAndClock() {
    EndlessRuntime a(2,12345),b(2,12345);Audio audio;a.setAudio(&audio);
    for(auto* game:{&a,&b}) { field(*game);game->clearScriptedGrid();game->editField().grid.lastRow=0;game->editField().grid.originY=-100;
        game->shots().reset({},{});expect(game->click().accepted,"Empty accepted click did not start Kroney");game->editKroney().setDuration(4.01f); }
    for(unsigned i=0;i<800 && a.whirleys().empty();++i) { a.update();b.update();same(a,b); }
    expect(a.whirleys().size()==1 && audio.count("whirleysiren")==1 && audio.count("xwhirleyscoming1")==1 &&
        audio.count("xwhirleyscoming2")==0,"Real Kroney siren/alarm/spawn callbacks differ");
    a.editKroney().setDuration(100000);b.editKroney().setDuration(100000);
    for(unsigned i=0;i<100 && a.whirleys().front().y()>380;++i) { a.update();b.update();same(a,b); }
    expect(a.whirleys().front().y()<380,"Whirley did not arrive");
    for(auto* game:{&a,&b}) { game->stopFirstTutorialWhirley();game->update();game->shots().reset(QueuedEgg{2,7},QueuedEgg{3,0}); }
    audio.events.clear();
    for(unsigned i=0;i<250 && !a.whirleysShot();++i) {
        if(a.shots().loaded() && a.shots().flights().empty()) { const auto p=a.whirleys().front().carryCenter();a.aim(p.x,p.y);b.aim(p.x,p.y);
            expect(a.click().flightId && b.click().flightId,"Real Whirley shot did not launch"); }
        a.update();b.update();same(a,b);
    }
    expect(a.whirleysShot()==1 && audio.events==std::vector<std::string>{"breakegg","whirleyhit"},"Intercepted projectile/carried-egg SFX were reordered or retained stripped bonus flags");
    for(unsigned i=0;i<100 && !a.whirleys().empty();++i) { a.update();b.update();same(a,b); }
    expect(a.whirleys().empty() && audio.count("whirleyhit")==1,"Departure repeated Whirley hit audio");a.setAudio(nullptr);
    EndlessRuntime clock(2,411);Audio alarms;clock.setAudio(&alarms);field(clock);clock.shots().reset({},{});clock.click();clock.editKroney().setDuration(0.05f);
    for(unsigned i=0;i<250 && !alarms.count("xwhirleyscoming2");++i) { clock.update(); }
    expect(alarms.count("xwhirleyscoming1")==1 && alarms.count("xwhirleyscoming2")==1,"Kroney did not alternate the native alarm voices");clock.setAudio(nullptr);
}
void crushingMasksFlags() {
    EndlessRuntime a(2,813),b(2,813);Audio audio;a.setAudio(&audio);
    for(auto* game:{&a,&b}) { field(*game,true);game->placeScriptedEgg({4,0},2,8);game->setScriptedHatch({4,0},100000000);game->shots().reset({},{});game->click(); }
    for(unsigned i=0;i<326;++i) { a.update();b.update();same(a,b); }
    expect(a.motion().phase()==EndlessMotion::Phase::Crushing && audio.count("aooga")==1,"Natural danger transition/latch callback differs");
    audio.events.clear();a.update();b.update();same(a,b);
    expect(!a.crushedEggs().empty() && audio.events==std::vector<std::string>{"breakegg"} && a.debris().hatchlings.empty() &&
        a.bonuses().collections().empty(),"Crush callback was per-cell or preserved masked baby/bonus audio");
}
}
int main() {
    try { variantsAndTransientBinding();bombsAndDanger();markedBombTargets();simultaneousImpacts();markedPickupAndRewardOrder();
        realMultiplier();loopsAndSuspension();realWhirleyAndClock();crushingMasksFlags();
        std::cout<<"Endless synchronous SFX order, four Tank variants, real pickups/baby/bomb/Whirley, loops/lifecycle and bound/unbound RNG passed\n";return 0;
    } catch(const std::exception& e) { std::cerr<<e.what()<<'\n';return 1; }
}
