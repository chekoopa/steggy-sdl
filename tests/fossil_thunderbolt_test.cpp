#include "fossil_runtime.h"
#include "fossil_snapshot.h"
#include "bomb_flash.h"
#include "audio_sink.h"
#include "inchy_announcer_state.h"
#include <algorithm>
#include <iostream>
#include <stdexcept>

namespace {
void expect(bool v,const char* text) { if(!v) { throw std::runtime_error(text); } }
struct Audio : AudioSink {
    std::vector<std::string> events;
    void sound(const char* name) override { events.emplace_back(name); }
    std::size_t count(const char* name) const { return std::size_t(std::count(events.begin(),events.end(),name)); }
};
bool sameRandom(EggRandom a,EggRandom b) { for(unsigned i=0;i<64;++i) { if(a.range(20)!=b.range(20) || a.fallback()!=b.fallback()) { return false; } }return true; }
void controllerBoundaries() {
    BombFlash flash(4);expect(flash.active() && flash.type()==0 && !flash.visible(),"Flash did not begin as an invisible-bolt bomb phase");
    for(unsigned tick=1;tick<=175;++tick) {
        const auto result=flash.update();const bool ordinary=(tick/15)%2!=0;
        expect(result.active && !result.expired && result.toggled==(tick%15==0) && flash.active() && flash.type()==(ordinary?4u:0u) &&
            flash.visible()==ordinary,"Native 15-tick flash phase or inclusive175 lifetime differs");
    }
    const auto result=flash.update();expect(!result.active && result.expired && flash.type()==0 && !flash.active(),"Flash did not expire to a bomb on update176");
}
FossilFragmentMask mask() { return {1,1,{0}}; }
void field(FossilRuntime& game) {
    game.clearScriptedGrid();game.setScriptedReady(true);game.setGates({});game.editField().grid.originY=-11;game.editField().grid.lastRow=5;
    game.editMotion().setImpulse(0);game.editField().grid.serializedTail[23]=0;game.editKroney().setDuration(100000);
    game.placeScriptedEgg({0,0},3);game.placeScriptedEgg({4,0},2);game.placeScriptedEgg({5,0},2);
}
void matchedEffects(FossilRuntime& game) {
    field(game);game.setScriptedHatch({4,0},100000000);game.shots().reset(QueuedEgg{2,0},QueuedEgg{3,0});int pointer=-1;
    for(int x=70;x<=430;++x) {
        const auto p=EggFlight::launch(250,EggFlight::aimAngle(250,x,30),2).predictLanding(game.field().grid,game.field().config.width);if(!p) { continue; }
        auto grid=game.field().grid;grid.cells[std::size_t(p->column*100+p->row)]=2;grid.lastRow=std::max(grid.lastRow,float(p->row));
        if(resolveEggMatch(grid,*p,2).matched.size()==3) { pointer=x;break; }
    }
    expect(pointer>=0,"No genuine pre-flash marked match trajectory");game.aim(pointer,30);expect(game.click().flightId.has_value(),"Pre-flash shot failed");
    for(unsigned i=0;i<200;++i) { game.update();if(!game.impacts().empty()) { break; } }
    expect(game.impacts().size()==1 && !game.debris().hatchlings.empty() && !game.scorePopups().empty(),"Real pre-flash match did not create effect clocks");
    game.shots().load({2,0});game.aim(400,30);expect(game.click().flightId.has_value(),"Ongoing flash-bound flight did not launch");
    game.shots().load({3,7});const_cast<EggFlight&>(*game.shots().loaded()).placeLoaded(273.125f,440.75f);game.shots().loadedSparkForDraw()=1.25f;
}
void frozen(const FossilRuntime& game,const FossilRuntime& before) {
    expect(game.ticks()==before.ticks() && game.gameTime()==before.gameTime() && game.field().grid.cells==before.field().grid.cells && game.field().grid.originY==before.field().grid.originY &&
        game.field().grid.serializedTail==before.field().grid.serializedTail,"Flash advanced field/game-time clocks");
    expect(sameRandom(game.randomState(),before.randomState()) && game.kroney().frame()==before.kroney().frame() && game.kroney().remaining()==before.kroney().remaining() &&
        game.tank().idleTicks()==before.tank().idleTicks() && game.shots().feeder().bodyOffset()==before.shots().feeder().bodyOffset(),"Flash consumed RNG or advanced Kroney/Tank/feeder");
    expect(game.shots().flights().size()==1 && game.shots().flights().front().egg.x()==before.shots().flights().front().egg.x() &&
        game.shots().flights().front().egg.y()==before.shots().flights().front().egg.y(),"Flash advanced an already running projectile");
    expect(game.debris().hatchlings.size()==before.debris().hatchlings.size() && game.debris().hatchlings.front().hold==before.debris().hatchlings.front().hold &&
        game.scorePopups().size()==before.scorePopups().size() && game.scorePopups().back().remaining==before.scorePopups().back().remaining,"Flash advanced native effect clocks");
}
void runtimeController() {
    FossilRuntime game(initialFossilRound(FossilMode::Strategic),mask(),819);Audio audio;game.setAudio(&audio);matchedEffects(game);
    const auto random=game.randomState();const auto x=game.shots().loaded()->x(),y=game.shots().loaded()->y();
    const auto vx=game.shots().loaded()->velocityX(),vy=game.shots().loaded()->velocityY();
    expect(game.beginThunderbolt() && audio.count("thunderbolt")==1 && sameRandom(random,game.randomState()),"Thunderbolt creation consumed RNG or did not emit exactly one sound");
    expect(game.bombFlash()->state().originalType==3 && game.bombFlash()->state().remaining==175 && game.shots().loaded()->type()==0 &&
        game.shots().loaded()->bonus()==0 && game.shots().loaded()->x()==x && game.shots().loaded()->y()==y && game.shots().loadedSpark()==1.25f &&
        game.shots().loaded()->velocityX()==vx && game.shots().loaded()->velocityY()==vy,"Flash creation replaced the existing projectile or lost its native retained geometry");
    expect(game.gates().dialog340 && !game.scriptGates().dialog340 && !game.activeChargeSwap() && !game.click().accepted,"Flash failed native click340 gating or became ChargeSwap");
    const auto before=game;float retainedX=x,retainedY=y;
    for(unsigned tick=1;tick<=175;++tick) {
        game.update();frozen(game,before);const bool ordinary=(tick/15)%2!=0;
        expect(game.activeBombFlash() && game.bombFlash()->state().remaining==175-int(tick) && game.shots().loaded()->type()==(ordinary?3u:0u) &&
            game.shots().loaded()->bonus()==0 && game.shots().loaded()->x()==retainedX && game.shots().loaded()->y()==retainedY && game.shots().loadedSpark()==1.25f,"Runtime flash counter/alternation mutated retained charge state");
        if(tick==20) {
            game.aim(390,110);expect(game.aimAngle()==EggFlight::aimAngle(250,390,110),"Native flash incorrectly blocked aiming");
            retainedX=game.shots().loaded()->x();retainedY=game.shots().loaded()->y();const auto angle=game.aimAngle(),remaining=game.bombFlash()->state().remaining;
            game.setPaused(true);for(unsigned i=0;i<5;++i) { game.update(); }game.aim(100,20);expect(game.aimAngle()==angle,"Pause allowed aim");game.setPaused(false);
            EndlessShotGates g;g.countdown336=1;game.setGates(g);for(unsigned i=0;i<5;++i) { game.update(); }game.aim(100,20);expect(game.aimAngle()==angle,"Countdown336 allowed aim");
            g={};g.inputBlocked580=1;game.setGates(g);game.aim(100,20);expect(game.aimAngle()==angle,"Input580 allowed aim");game.setGates({});
            expect(game.bombFlash()->state().remaining==remaining && audio.count("thunderbolt")==1,"Pause/countdown replayed or advanced the flash");frozen(game,before);
        }
    }
    game.update();expect(!game.activeBombFlash() && !game.gates().dialog340 && !game.scriptGates().dialog340 && game.shots().loaded()->type()==0,"Update176 did not clean up to a usable bomb");frozen(game,before);
    game.update();expect(game.ticks()==before.ticks()+1 && game.gameTime()==before.gameTime()+1 && game.shots().flights().front().egg.y()!=before.shots().flights().front().egg.y(),"Full native simulation did not resume on update177");
    game.aim(250,30);expect(game.click().flightId.has_value(),"Completed Thunderbolt bomb did not launch");bool detonated=false;
    for(unsigned i=0;i<200 && !detonated;++i) { game.update();for(const auto& hit:game.impacts()) { if(hit.type==0 && hit.state==EggFlight::State::Detonated) { detonated=true; } } }
    expect(detonated && audio.count("thunderbolt")==1,"Real ending bomb did not detonate or replayed Thunderbolt");game.setAudio(nullptr);
    FossilRuntime empty(initialFossilRound(FossilMode::Strategic),mask(),99);Audio noCharge;empty.setAudio(&noCharge);empty.shots().reset({},{});const auto emptyRandom=empty.randomState();
    expect(!empty.beginThunderbolt() && noCharge.count("thunderbolt")==0 && sameRandom(emptyRandom,empty.randomState()),"Missing charge consumed the reward attempt or RNG");empty.setAudio(nullptr);
}
void deferredSidebarCompletion() {
    ComboAnnouncements actor;unsigned attempts=0,announcements=0,randomCalls=0;bool loaded=false;
    const auto update=[&] { actor.update([&](unsigned rank) { expect(rank==7,"Unexpected test announcement");++announcements; },
        [&] { ++randomCalls;return 0u; },[&] { ++attempts;return loaded; }); };
    actor.show(1);for(unsigned i=0;i<10;++i) { update(); }expect(actor.body()==2,"Sidebar fixture never became visible");
    expect(actor.request(7),"Highest announcement was rejected");for(unsigned i=0;i<50;++i) { update(); }
    expect(announcements==1 && actor.speaking() && !actor.mouthFinished(),"Highest announcement birth differs");
    for(unsigned i=0;i<130;++i) { update(); }expect(attempts==0 && actor.mouthFinished() && !actor.speaking(),"Completion callback ran before the next native Update");
    for(unsigned i=0;i<3;++i) { update();expect(actor.mouthFinished() && actor.caption()==0,"Missing charge discarded the pending reward or retained its caption"); }
    expect(attempts==3,"Missing-charge reward did not retry once per actor Update");loaded=true;update();
    expect(attempts==4 && !actor.mouthFinished(),"Successful retry did not consume the native completion latch");
    for(unsigned i=0;i<20;++i) { update(); }expect(attempts==4 && randomCalls==0,"Consumed completion repeated or unblinking Sidebar consumed RNG");
}
void raisesBeforeFlash() {
    for(const auto mode:{FossilMode::Strategic,FossilMode::Panic}) {
        FossilRuntime game(initialFossilRound(mode),mask(),919);field(game);game.shots().reset(QueuedEgg{2,5},QueuedEgg{3,0});int pointer=-1;
        for(int x=70;x<=430;++x) { const auto p=EggFlight::launch(250,EggFlight::aimAngle(250,x,30),2).predictLanding(game.field().grid,game.field().config.width);if(!p) { continue; }
            auto grid=game.field().grid;grid.cells[std::size_t(p->column*100+p->row)]=2;grid.lastRow=std::max(grid.lastRow,float(p->row));if(resolveEggMatch(grid,*p,2).matched.size()==3) { pointer=x;break; } }
        expect(pointer>=0,"No Raise pickup trajectory");game.aim(pointer,30);expect(game.click().flightId.has_value(),"Real Raise pickup failed");for(unsigned i=0;i<200;++i) { game.update();if(!game.impacts().empty()) { break; } }
        for(unsigned i=0;i<20;++i) { game.update(); }expect(game.bonusMask()==16,"Real Raise did not activate");
        game.editField().grid.originY=-10;game.editField().grid.lastRow=1;game.update();game.shots().load({3,6});expect(game.cachedBottom()>-43,"Raise fixture is outside native bottom gate");
        Audio audio;game.setAudio(&audio);expect(game.beginThunderbolt(),"Raise flash could not begin");const auto before=game;
        for(unsigned i=0;i<20;++i) { const auto old=game.field().grid.originY;game.update();expect(game.field().grid.originY==float(double(old)-0.05),"Fossil Raise did not run before flash-only return"); }
        expect(game.ticks()==before.ticks()&&game.gameTime()==before.gameTime()&&sameRandom(game.randomState(),before.randomState())&&game.kroney().remaining()==before.kroney().remaining()&&game.bonuses().effects().front().remaining==before.bonuses().effects().front().remaining,
            "Raise flash exception advanced common clocks, bonuses or RNG");expect(game.grindLoopDesired()&&audio.count("thunderbolt")==1,"Early geometry Grind or single flash SFX differs");game.setAudio(nullptr);
    }
}
void archiveControllers(const std::filesystem::path& output) {
    for(const auto mode:{FossilMode::Strategic,FossilMode::Panic}) {
        FossilRuntime game(initialFossilRound(mode),mask(),712);field(game);game.shots().reset(QueuedEgg{3,8},QueuedEgg{4,0});
        auto actor=std::make_shared<ComboAnnouncements>();FossilCampaignState campaign;campaign.firstMusicStarted=true;
        const auto initialRandom=game.randomState();auto expected=initialRandom;FossilEggQueue queue(game.pendingBonus());const auto pending=queue.next(game.field().grid,expected,game.cachedBottom());
        game.beginScriptedCharge(4);expect(game.activeChargeSwap()&&game.chargeOffset()==0&&sameRandom(expected,game.randomState())&&game.pendingBonus()==0,"Scripted swap bypassed native NextEgg or used extra RNG");
        const auto accepted=game.shots().acceptedClicks();const auto blocked=game.click();expect(blocked.accepted&&!blocked.flightId&&game.shots().acceptedClicks()==accepted+1,"Native swap click did not accept without launching");
        for(unsigned i=0;i<17;++i) { game.update(); }expect(game.chargeOffset()==17&&game.shots().loaded()->type()==3,"Swap advanced replacement before tick56");
        expect(game.beginThunderbolt(),"Swap coexistence reward failed");const auto frozenOffset=game.chargeOffset();Audio audio;game.setAudio(&audio);
        const auto snapshot=captureFossil(game,actor,612,campaign);expect(snapshot.stateVersion==2,"New Fossil snapshots did not default to version2");auto restored=restoreFossil(snapshot);restored.game->setAudio(&audio);expect(audio.events.empty(),"Port restore or sink binding replayed Thunderbolt");
        const auto compare=[&] { expect(captureFossil(game,actor,612,campaign).state==captureFossil(*restored.game,restored.sidebarActor,restored.scoreTag,restored.campaign).state,"Flash/swap/RNG/campaign continuation diverged after snapshot restore"); };
        bool rejected=false;try { (void)captureFossil(game,actor,612,campaign,1); }catch(const std::exception&) { rejected=true; }expect(rejected,"Legacy writer silently discarded an active controller");
        for(unsigned i=1;i<=176;++i) { game.update();restored.game->update();compare();expect(game.chargeOffset()==frozenOffset,"Flash advanced the concurrent native swap");
            if(i==14||i==15||i==175) { restored.game->setAudio(nullptr);restored=restoreFossil(captureFossil(game,actor,612,campaign));restored.game->setAudio(&audio);compare(); }
        }
        expect(!game.activeBombFlash()&&game.shots().loaded()->type()==0&&audio.events.empty(),"Flash expiry or port restores replayed sounds");
        for(unsigned offset=18;offset<=112;++offset) { game.update();restored.game->update();compare();expect(game.chargeOffset()==int(offset<=56?offset:112-offset),"Native swap ascent/descent differs");
            if(offset==56) { expect(game.shots().loaded()->type()==4&&game.shots().loaded()->bonus()==pending.bonus,"Pending replacement did not overwrite the reward bomb at tick56"); }
        }
        expect(!game.activeChargeSwap()&&game.chargeOffset()==0&&audio.events.empty(),"Silent swap remained active or emitted a sound");game.setAudio(nullptr);restored.game->setAudio(nullptr);
        const auto legacy=captureFossil(game,actor,612,campaign,1);expect(legacy.stateVersion==1,"Explicit version1 write failed");const auto old=restoreFossil(legacy);expect(captureFossil(*old.game,old.sidebarActor,old.scoreTag,old.campaign,1).state==legacy.state,"Historical version1 round-trip differs");
        if(!output.empty()) { const auto file=output/(mode==FossilMode::Panic?"panic-flash.dsv":"strategic-flash.dsv");saveFossil(file,snapshot);const auto loaded=readFossil(file);expect(loaded.stateVersion==2&&loaded.state==snapshot.state,"Version2 controller file lost payload"); }
    }
}
}
int main(int argc,char** argv) {
    try { expect(argc<=2,"Expected optional build output directory");const auto output=argc==2?std::filesystem::u8path(argv[1])/"fossil-thunderbolt-check":std::filesystem::path{};if(!output.empty()) { std::filesystem::create_directories(output); }
        controllerBoundaries();runtimeController();deferredSidebarCompletion();raisesBeforeFlash();archiveControllers(output);std::cout<<"Fossil Thunderbolt counters, in-place charge, Raise exception, freeze/input, native swap and version1/2 continuation passed\n";return 0; }
    catch(const std::exception& e) { std::cerr<<e.what()<<'\n';return 1; }
}

