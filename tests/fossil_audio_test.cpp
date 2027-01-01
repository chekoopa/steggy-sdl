#include "fossil_runtime.h"
#include "audio_sink.h"
#include <algorithm>
#include <iostream>
#include <set>
#include <stdexcept>

namespace {
void expect(bool v,const char* text) { if(!v) { throw std::runtime_error(text); } }
struct Audio : AudioSink {
    std::vector<std::string> events;std::vector<std::pair<SoundLoop,bool>> loops;std::function<void(const char*)> observe;
    void sound(const char* name) override { events.emplace_back(name);if(observe) { observe(name); } }
    void loop(SoundLoop kind,bool active) override { loops.emplace_back(kind,active); }
    std::size_t count(const char* name) const { return std::size_t(std::count(events.begin(),events.end(),name)); }
    bool active(SoundLoop kind) const { for(auto i=loops.rbegin();i!=loops.rend();++i) { if(i->first==kind) { return i->second; } }return false; }
};
FossilFragmentMask mask() { return {1,1,{0}}; }
bool sameRandom(EggRandom a,EggRandom b) { for(unsigned i=0;i<64;++i) { if(a.range(20)!=b.range(20)||a.fallback()!=b.fallback()) { return false; } }return true; }
void same(const FossilRuntime& a,const FossilRuntime& b) {
    expect(sameRandom(a.randomState(),b.randomState())&&a.ticks()==b.ticks()&&a.gameTime()==b.gameTime()&&a.score()==b.score()&&a.comboIndex()==b.comboIndex()&&a.bestCombo()==b.bestCombo(),"Audio binding changed Fossil RNG, clocks or scoring");
    expect(a.field().grid.cells==b.field().grid.cells&&a.field().grid.originY==b.field().grid.originY&&a.field().grid.lastRow==b.field().grid.lastRow&&a.field().grid.serializedTail==b.field().grid.serializedTail&&a.field().config.width==b.field().config.width,
        "Audio binding changed the Fossil field");
    expect(a.tank().pose()==b.tank().pose()&&a.tank().mouth()==b.tank().mouth()&&a.tank().idleTicks()==b.tank().idleTicks()&&a.shots().flights().size()==b.shots().flights().size()&&a.shots().feeder().bodyOffset()==b.shots().feeder().bodyOffset()&&
        a.bonusMask()==b.bonusMask()&&a.bonuses().collections().size()==b.bonuses().collections().size()&&a.debris().hatchlings.size()==b.debris().hatchlings.size()&&a.scorePopups().size()==b.scorePopups().size()&&a.collectionTicks()==b.collectionTicks(),"Audio binding changed Fossil actors or collection");
}
const char* voice(unsigned frame) { constexpr const char* names[]={"","fireinthehole","charge","kaboom","blastit"};expect(frame>=1&&frame<=4,"Invalid native Tank word");return names[frame]; }
std::size_t voices(const Audio& a) { return a.count("fireinthehole")+a.count("charge")+a.count("kaboom")+a.count("blastit"); }
void field(FossilRuntime& game,bool danger=false) {
    game.clearScriptedGrid();game.setScriptedReady(true);game.setGates({});game.editField().grid.originY=danger?400.f:-20.f;game.editField().grid.lastRow=0;
    game.editField().grid.serializedTail[23]=0;game.editKroney().setDuration(100000);game.editMotion().setImpulse(0);game.placeScriptedEgg({0,0},3);
}
int trajectory(const FossilRuntime& game,unsigned type,unsigned matched,unsigned dropped=0,unsigned bombHits=0) {
    for(int x=70;x<=430;++x) {
        const auto p=EggFlight::launch(250,EggFlight::aimAngle(250,x,30),type).predictLanding(game.field().grid,game.field().config.width);if(!p) { continue; }auto grid=game.field().grid;EggResolution r;
        if(type==0) { r=resolveBombBlast(grid,*p); }else { grid.cells[std::size_t(p->column*100+p->row)]=type;grid.lastRow=std::max(grid.lastRow,float(p->row));r=resolveEggMatch(grid,*p,type); }
        if(r.matched.size()==matched&&r.detached.size()==dropped&&r.bombHits==bombHits) { return x; }
    }throw std::runtime_error("No real Fossil audio trajectory");
}
void launchMatch(FossilRuntime& game,bool baby=false,unsigned bonus=0,unsigned count=5) {
    field(game);for(unsigned col=2;col<count+1;++col) { game.placeScriptedEgg({int(col),0},1); }if(baby) { game.setScriptedHatch({3,0},100000000); }
    game.shots().reset(QueuedEgg{1,bonus},QueuedEgg{2,0});game.aim(trajectory(game,1,count),30);expect(game.click().flightId.has_value(),"Audio fixture did not launch actual match");
}
void impact(FossilRuntime& a,FossilRuntime& b) {
    for(unsigned i=0;i<200;++i) { a.update();b.update();same(a,b);if(!a.impacts().empty()) { break; } }expect(a.impacts().size()==1&&b.impacts().size()==1,"Paired audio fixture did not reach actual impact");
}
void stageBeforeImpact(FossilRuntime& game,std::size_t index) {
    auto flight=game.shots().flights().at(index).egg;auto grid=game.field().grid;
    for(unsigned i=0;i<200;++i) { const auto previous=flight;flight.update(grid,game.field().config.width);if(flight.state()!=EggFlight::State::Flying) { game.shots().flightsForDraw().at(index).egg=previous;return; } }
    throw std::runtime_error("Actual Fossil projectile never approached impact");
}
void variantsAndBinding() {
    for(const auto mode:{FossilMode::Strategic,FossilMode::Panic}) {
        std::set<unsigned> words;
        for(unsigned seed=1;seed<=96&&words.size()<4;++seed) {
            FossilRuntime a(initialFossilRound(mode),mask(),seed),b(initialFossilRound(mode),mask(),seed);Audio audio;a.setAudio(&audio);launchMatch(a);launchMatch(b);impact(a,b);
            expect(a.tank().pose()==Tank::Pose::Speaking,"Actual five-egg Fossil match did not select Tank speech");const auto word=a.tank().wordFrame();words.insert(word);
            expect(audio.events==std::vector<std::string>{"egglands","breakegg","explosion",voice(word)},"Fossil match SFX were aggregated or chose another Tank voice");const auto count=audio.events.size();
            a.setPaused(true);b.setPaused(true);for(unsigned i=0;i<6;++i) { a.update();b.update();same(a,b); }a.setPaused(false);b.setPaused(false);
            EndlessShotGates g;g.countdown336=1;a.setGates(g);b.setGates(g);for(unsigned i=0;i<6;++i) { a.update();b.update();same(a,b); }
            expect(audio.events.size()==count,"Pause/countdown replayed retained impact sounds");a.setGates({});b.setGates({});for(unsigned i=0;i<160;++i) { a.update();b.update();same(a,b); }
            a.setAudio(nullptr);a.setAudio(&audio);a.setAudio(&audio);expect(voices(audio)==1,"Speaking updates or attaching a sink replayed a Tank reaction");same(a,b);a.setAudio(nullptr);
        }expect(words.size()==4,"Deterministic Fossil seed search missed a native Tank voice");
    }
    FossilRuntime a(initialFossilRound(FossilMode::Strategic),mask(),612),b(initialFossilRound(FossilMode::Strategic),mask(),612);Audio audio;a.setAudio(&audio);
    for(auto* game:{&a,&b}) { field(*game);game->placeScriptedEgg({4,0},1);game->placeScriptedEgg({5,0},1);game->shots().reset(QueuedEgg{2,0},QueuedEgg{3,0});game->aim(trajectory(*game,2,0),30);expect(game->click().flightId.has_value(),"Miss fixture did not launch"); }
    impact(a,b);expect(audio.events==std::vector<std::string>{"egglands"},"Ordinary miss played match/destruction/voice sounds");a.setAudio(nullptr);
}
void pickupsAndMultiplier() {
    FossilRuntime a(initialFossilRound(FossilMode::Strategic),mask(),819),b(initialFossilRound(FossilMode::Strategic),mask(),819);Audio audio;a.setAudio(&audio);
    audio.observe=[&](const char* name) { const auto count=std::count_if(a.field().grid.cells.begin(),a.field().grid.cells.end(),[](auto word) { return (word&255)==1; });
        if(std::string(name)=="egglands") { expect(count==5,"Landing SFX was deferred past resolution or preceded native SetCell"); }if(std::string(name)=="breakegg") { expect(count==0,"Match SFX preceded actual resolution"); } };
    launchMatch(a,true,8);launchMatch(b,true,8);impact(a,b);expect(audio.events==std::vector<std::string>{"egglands","breakegg","explosion","popbonus","mama1",voice(a.tank().wordFrame())},"Fossil bonus/baby/Tank order differs");
    audio.observe={};audio.events.clear();for(unsigned i=0;i<19;++i) { a.update();b.update();same(a,b); }expect(audio.events.empty(),"Point activation sounded during transit");a.update();b.update();same(a,b);
    expect(audio.events==std::vector<std::string>{"scoremultiplier"}&&a.pointAwards().size()==1,"Native point activation was absent, repeated or late");a.setAudio(nullptr);
    FossilRuntime c(initialFossilRound(FossilMode::Strategic),mask(),418),d(initialFossilRound(FossilMode::Strategic),mask(),418);Audio multiplied;c.setAudio(&multiplied);launchMatch(c,false,2);launchMatch(d,false,2);impact(c,d);
    for(unsigned i=0;i<20;++i) { c.update();d.update();same(c,d); }expect(c.bonusMask()==2,"Actual Double pickup did not activate");multiplied.events.clear();launchMatch(c);launchMatch(d);impact(c,d);
    expect(multiplied.events==std::vector<std::string>{"egglands","breakegg","explosion","scoremultiplier",voice(c.tank().wordFrame())},"Fossil multiplier sound did not precede per-cell/Tank callbacks");c.setAudio(nullptr);
}
void bombsAndSceneOrder() {
    for(const auto mode:{FossilMode::Strategic,FossilMode::Panic}) {
        FossilRuntime a(initialFossilRound(mode),mask(),819),b(initialFossilRound(mode),mask(),819);Audio audio;a.setAudio(&audio);
        for(auto* game:{&a,&b}) {
            field(*game);game->placeScriptedEgg({4,0},1,8);game->placeScriptedEgg({5,0},1);game->setScriptedHatch({4,0},100000000);
            game->editField().grid.cells[301]=50;game->editField().grid.cells[302]=51;game->editField().grid.lastRow=2;
            game->shots().reset(QueuedEgg{0,0},QueuedEgg{2,0});game->aim(trajectory(*game,0,2,2,4),30);expect(game->click().flightId.has_value(),"Marked special-target bomb did not launch");
        }
        impact(a,b);std::vector<std::string> expected{"explosion","kaboom"};const auto& r=a.impacts().front().resolution;
        for(const auto p:r.bombTargets) { expected.emplace_back("explosion");const auto egg=std::find_if(r.matched.begin(),r.matched.end(),[&](const auto& e) { return e.position.column==p.column&&e.position.row==p.row; });
            if(egg!=r.matched.end()) { if(egg->cell&0x1e00u) { expected.emplace_back("popbonus"); }if(egg->cell&0x100u) { expected.emplace_back("mama1"); } }
        }
        expect(audio.events==expected&&a.fallingEggs().size()==2&&a.debris().hatchlings.size()==1,"Bomb per-target audio omitted special50/51 or reordered bonus/baby callbacks");
        for(auto* game:{&a,&b}) { auto& baby=const_cast<EggDebris&>(game->debris()).hatchlings.front();baby.hold=0;baby.y=651;baby.vy=0;launchMatch(*game);stageBeforeImpact(*game,0); }
        audio.events.clear();a.update();b.update();same(a,b);
        expect(a.rewardsIssued()==1&&audio.events==std::vector<std::string>{"egglands","breakegg","explosion",voice(a.tank().wordFrame()),"reward"},"Old hatchling reward preceded same-tick projectile callbacks");a.setAudio(nullptr);
    }
    FossilRuntime a(initialFossilRound(FossilMode::Strategic),mask(),941),b(initialFossilRound(FossilMode::Strategic),mask(),941);Audio audio;a.setAudio(&audio);
    for(auto* game:{&a,&b}) {
        field(*game);game->editField().config.width=416;
        for(int col=2;col<=5;++col) { game->placeScriptedEgg({col,0},1); }for(int col=8;col<=11;++col) { game->placeScriptedEgg({col,0},2); }
        game->shots().reset(QueuedEgg{1,0},QueuedEgg{3,0});game->aim(trajectory(*game,1,5),30);expect(game->click().flightId.has_value(),"First same-tick shot failed");
        game->shots().load({2,0});game->aim(trajectory(*game,2,5),30);expect(game->click().flightId.has_value(),"Second same-tick shot failed");stageBeforeImpact(*game,0);stageBeforeImpact(*game,1);
    }
    a.update();b.update();same(a,b);expect(a.impacts().size()==2&&audio.events.size()==8&&voices(audio)==2,"Same-tick Fossil matches lost synchronous voice events");
    for(unsigned i:{0u,4u}) { expect(audio.events[i]=="egglands"&&audio.events[i+1]=="breakegg"&&audio.events[i+2]=="explosion","Projectile audio was aggregated across two impacts"); }a.setAudio(nullptr);
}
void fragmentAndWidth() {
    for(const auto mode:{FossilMode::Strategic,FossilMode::Panic}) {
        FossilRuntime game(initialFossilRound(mode),mask(),772);Audio audio;game.setAudio(&audio);field(game);
        game.placeScriptedEgg({4,0},1);game.placeScriptedEgg({5,0},1);game.editField().grid.cells[301]=50;game.editField().grid.cells[302]=51;game.editField().grid.lastRow=2;
        game.shots().reset(QueuedEgg{1,0},QueuedEgg{3,0});game.aim(trajectory(game,1,3,2),30);expect(game.click().flightId.has_value(),"Fragment support shot failed");
        for(unsigned i=0;i<300&&!game.fragmentCollected();++i) { game.update(); }
        expect(game.fragmentCollected()&&game.collectionAlpha()==5&&game.collectionTicks()==0&&audio.count("chime")==1&&audio.count("inchypop")==0,"Fallen fragment callback or collection Update1 sounded incorrectly");
        const auto initialScore=game.score();audio.events.clear();audio.observe=[&](const char* name) { if(std::string(name)=="inchypop"&&game.collectionTicks()==200) { expect(game.score()>initialScore&&game.collectionBonusAwarded(),"Hold200 sound preceded native score callback"); } };
        for(unsigned collectionUpdate=2;collectionUpdate<=451;++collectionUpdate) {
            const auto before=audio.count("inchypop");game.update();const bool pop=collectionUpdate==101||collectionUpdate==141||collectionUpdate==181||collectionUpdate==251;
            expect(audio.count("inchypop")==before+unsigned(pop),"Collection hold sound differs from Updates101/141/181/251");
        }
        expect(game.collectionTicks()==400&&game.takeMuseumRequest()&&audio.count("inchypop")==4&&audio.count("chime")==0,"Collection Museum boundary repeated chime/hold audio");
        audio.observe={};const auto generation=game.roundGeneration();game.advanceFragment(fossilRound(mode,1,3),mask());unsigned widthSteps=0;
        while(game.roundGeneration()==generation&&widthSteps<1000) { const auto width=game.field().config.width;game.update();if(game.field().config.width!=width) { expect(audio.active(SoundLoop::Grind),"Native width step did not retain Grind"); }++widthSteps; }
        expect(game.roundGeneration()==generation+1&&!audio.active(SoundLoop::Grind)&&audio.count("chime")==0,"Round commit did not stop Grind or replayed collection audio");game.setAudio(nullptr);
    }
}
void loopsClocksAndLoss() {
    FossilRuntime a(initialFossilRound(FossilMode::Strategic),mask(),573),b(initialFossilRound(FossilMode::Strategic),mask(),573);Audio audio;a.setAudio(&audio);
    launchMatch(a,false,6);launchMatch(b,false,6);impact(a,b);for(unsigned i=0;i<20;++i) { a.update();b.update();same(a,b); }
    expect((a.bonusMask()&32)&&!audio.active(SoundLoop::Grind),"Fossil geometry loop sampled the new mask before native top stage");a.update();b.update();same(a,b);expect(audio.active(SoundLoop::Grind),"Old-mask geometry did not start Grind next tick");
    const auto oneShots=audio.events.size();a.setPaused(true);b.setPaused(true);expect(!audio.active(SoundLoop::Grind),"Manual pause did not silence Grind");a.suspendAudio(true);a.setPaused(false);b.setPaused(false);expect(!audio.active(SoundLoop::Grind),"Unpause bypassed owner suspension");
    a.suspendAudio(false);expect(audio.active(SoundLoop::Grind),"Owner resume lost desired Grind");EndlessShotGates g;g.countdown336=1;a.setGates(g);b.setGates(g);expect(!audio.active(SoundLoop::Grind),"Countdown did not silence Grind");a.setGates({});b.setGates({});
    a.setMuseumActive(true);b.setMuseumActive(true);const auto time=a.ticks();for(unsigned i=0;i<10;++i) { a.update();b.update();same(a,b); }expect(a.ticks()==time&&audio.active(SoundLoop::Grind),"Museum changed native retained loop or gameplay clocks");a.setMuseumActive(false);b.setMuseumActive(false);
    a.setResultsAudio(true);a.setPaused(true);b.setPaused(true);expect(audio.active(SoundLoop::Grind),"Results manual pause stopped retained Grind");a.suspendAudio(true);expect(!audio.active(SoundLoop::Grind),"Results owner suspension failed");a.suspendAudio(false);
    a.setAudio(nullptr);expect(!audio.active(SoundLoop::Grind)&&!audio.active(SoundLoop::TickTock),"Sink teardown leaked instances");Audio replacement;a.setAudio(&replacement);expect(replacement.active(SoundLoop::Grind)&&replacement.events.empty(),"Replacement sink replayed SFX or lost retained loop");a.setResultsAudio(false);expect(!replacement.active(SoundLoop::Grind),"Leaving results ignored pause");same(a,b);expect(audio.events.size()==oneShots,"Passive output lifecycle replayed SFX");
    expect(std::none_of(audio.loops.begin(),audio.loops.end(),[](auto p) { return p.first==SoundLoop::Rumble; }),"Fossil invented a Rumble stage");a.setAudio(nullptr);
    for(float seconds:{3.f,4.f,5.f}) { FossilRuntime clock(initialFossilRound(FossilMode::Strategic),mask(),612);Audio recorded;clock.setAudio(&recorded);clock.editKroney().setDuration(seconds);for(unsigned i=0;i<49;++i) { clock.update(); }
        expect(!clock.shots().started()&&recorded.active(SoundLoop::TickTock)==(seconds==4.f),"Fossil TickTock boundary or first-shot gate differs");clock.setAudio(nullptr); }
    for(const auto mode:{FossilMode::Strategic,FossilMode::Panic}) { FossilRuntime clock(initialFossilRound(mode),mask(),411);Audio alarms;clock.setAudio(&alarms);field(clock);clock.shots().reset({},{});expect(clock.click().accepted,"Empty clock-start click failed");clock.editKroney().setDuration(4.01f);
        for(unsigned i=0;i<800&&!clock.kroneyEvents().elapsed;++i) { clock.update(); }
        expect(clock.kroneyEvents().elapsed&&alarms.count("whirleysiren")==1&&alarms.count("xtimesrunningout")==1&&alarms.count(mode==FossilMode::Panic?"speedup":"footfall")==1,"Fossil Kroney siren/alternate alarm/elapsed callback differs");clock.setAudio(nullptr); }
    FossilRuntime loss(initialFossilRound(FossilMode::Strategic),mask(),813);Audio warning;loss.setAudio(&warning);field(loss,true);loss.placeScriptedEgg({4,0},2,8);loss.setScriptedHatch({4,0},100000000);loss.shots().reset({},{});
    loss.update();expect(!loss.shots().started()&&warning.count("aooga")==1,"Fossil warning invented a first-shot gate");for(unsigned i=1;i<326;++i) { loss.update(); }
    expect(loss.phase()==FossilRuntime::Phase::Crushing&&warning.count("aooga")==1,"Natural warning/loss threshold differs");warning.events.clear();loss.update();
    expect(!loss.crushedEggs().empty()&&warning.events==std::vector<std::string>{"breakegg"}&&loss.bonuses().collections().empty()&&loss.debris().hatchlings.empty(),"Crush did not strip bonus/baby before its single batch sound");loss.setAudio(nullptr);
}
}
int main() {
    try { variantsAndBinding();pickupsAndMultiplier();bombsAndSceneOrder();fragmentAndWidth();loopsClocksAndLoss();std::cout<<"Fossil real impacts, Tank variants, baby/bomb/point/collection audio order, native loops and bound/unbound RNG passed\n";return 0; }
    catch(const std::exception& e) { std::cerr<<e.what()<<'\n';return 1; }
}

