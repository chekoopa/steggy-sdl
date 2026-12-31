#include "fossil_runtime.h"
#include <algorithm>
#include <iostream>
#include <stdexcept>

namespace {
void expect(bool value,const char* message) { if(!value) { throw std::runtime_error(message); } }
FossilFragmentMask mask() { return {1,1,{0}}; }
void same(const FossilRuntime& a,const FossilRuntime& b)
{
    expect(a.ticks()==b.ticks()&&a.gameTime()==b.gameTime()&&a.randomPreview()==b.randomPreview(),"Fossil clocks/RNG diverged");
    expect(a.field().grid.cells==b.field().grid.cells&&a.field().grid.originY==b.field().grid.originY&&
        a.field().grid.lastRow==b.field().grid.lastRow&&a.field().grid.serializedTail==b.field().grid.serializedTail,"Fossil grid diverged");
    expect(a.cachedBottom()==b.cachedBottom()&&a.dangerTicks()==b.dangerTicks()&&a.flash()==b.flash()&&
        a.phase()==b.phase()&&a.fragmentCollected()==b.fragmentCollected()&&a.collectionAlpha()==b.collectionAlpha()&&
        a.collectionTicks()==b.collectionTicks()&&a.fragmentPulseAlpha()==b.fragmentPulseAlpha(),"Fossil stage diverged");
    expect(a.kroney().remaining()==b.kroney().remaining()&&a.kroney().bodyY()==b.kroney().bodyY()&&
        a.shots().flights().size()==b.shots().flights().size()&&a.fallingEggs().size()==b.fallingEggs().size(),"Fossil actor diverged");
}
void initAndGates()
{
    const auto config=initialFossilRound(FossilMode::Strategic);
    constexpr std::uint32_t seed=1999;
    EggRandom expected(seed>>1,seed);
    auto field=makeFossilRound(config,mask(),[&] { return expected.fallback(); });
    const int bottom=int(int(double(field.grid.lastRow)*33.0-16.0)+double(field.grid.originY));
    FossilEggQueue queue(config.pendingBonus);
    const auto loaded=queue.initialCharge(field.grid,expected,bottom);
    const auto selected=expected.range(20),fallback=expected.fallback();
    FossilRuntime game(config,mask(),seed,true),other(config,mask(),seed,true);
    expect(game.randomPreview()==std::make_pair(selected,fallback)&&game.shots().loaded()->type()==loaded.type&&
        game.shots().loaded()->bonus()==0&&game.pendingBonus()==1&&!game.shots().feeder().held(),"Fossil initial charge consumed held/pending bonus too early");
    expect(game.field().grid.originY==-181&&game.field().grid.lastRow==4&&game.field().hatchPeriodTicks==5000000&&
        game.kroney().alternateAlarm43(),"Fossil native initial configuration missing");
    expect(!game.click().accepted,"Tutorial Fossil input block missing");
    EndlessShotGates g; g.countdown336=1; game.setGates(g);
    game.update(); same(game,other);
    game.setGates({}); other.setGates({});
    game.update(); other.update(); same(game,other);
    expect(game.shots().feeder().held()&&game.shots().feeder().held()->egg.bonus==1&&game.pendingBonus()==0,
        "Native feeder did not select pending bonus on its first Update");
    const auto frozen=game; game.setPaused(true); game.aim(400,20);
    expect(!game.click().accepted,"Paused Fossil accepted input"); game.update(); same(game,frozen);
    game.setPaused(false); game.setMuseumActive(true); game.update(); same(game,frozen);
    expect(!game.click().accepted,"Museum host failed to freeze Fossil input");
}

int setupMatch(FossilRuntime& game)
{
    game.clearScriptedGrid(); auto& grid=game.editField().grid;
    grid.originY=100; grid.lastRow=2;
    grid.cells[400]=1; grid.cells[500]=1; grid.cells[301]=50; grid.cells[302]=51;
    game.setScriptedReady(true); game.setGates({}); game.shots().reset(QueuedEgg{1,0},QueuedEgg{2,0});
    // Choose a genuine free trajectory which clears the two supporting eggs.
    // Preview mutates only a local grid and consumes neither clock nor RNG.
    const auto random=game.randomPreview();
    for(int x=100;x<=400;++x) {
        const auto flight=EggFlight::launch(250,EggFlight::aimAngle(250,x,30),1);
        const auto landing=flight.predictLanding(grid,game.field().config.width);
        if(!landing) { continue; }
        auto copy=grid; copy.cells[std::size_t(landing->column*100+landing->row)]=1;
        copy.lastRow=std::max(copy.lastRow,float(landing->row));
        const auto result=resolveEggMatch(copy,*landing,1);
        if(result.matched.size()==3&&result.detached.size()==2) {
            expect(game.randomPreview()==random&&game.ticks()==0,"Aim preview advanced Fossil state"); return x;
        }
    }
    throw std::runtime_error("No real fragment-support match trajectory");
}
void fragmentLifecycle()
{
    FossilRuntime game(initialFossilRound(FossilMode::Strategic),mask(),772,true);
    const int x=setupMatch(game);
    expect(game.fragmentDrawAnchor()==std::make_optional(std::make_pair(237,133)),"Attached fragment anchor included falling +16");
    game.aim(x,30); expect(game.click().flightId.has_value(),"Fossil match did not launch a genuine projectile");
    for(unsigned tick=0;tick<150&&game.fallingEggs().empty();++tick) { game.update(); }
    expect(game.impacts().size()==1&&game.impacts()[0].resolution.matched.size()==3&&game.fallingEggs().size()==2,
        "Fossil real match did not detach both special cells");
    expect(!game.fragmentCollected()&&game.collectionAlpha()==0,"Fossil collection happened at detach instead of Y>650");
    const auto& falling=game.fallingEggs()[0];
    expect(falling.type()==50&&game.fragmentDrawAnchor()==std::make_optional(std::make_pair(int(falling.x()),int(falling.y())))&&
        falling.y()==149,"Falling fragment callback failed to use the native centre +16");
    for(unsigned tick=0;tick<200&&!game.fragmentCollected();++tick) { game.update(); }
    expect(game.fragmentCollected()&&game.collectionAlpha()==5&&game.collectionTicks()==0&&
        game.kroney().duration()==1000&&game.gates().aimOnly128==1&&!game.fragmentDrawAnchor(),
        "Off-screen type50 did not start native collection/freeze state");
    expect(!game.click().accepted,"Collected fragment accepted another shot");
    for(unsigned tick=0;tick<50;++tick) { game.update(); }
    expect(game.collectionAlpha()==255&&game.collectionTicks()==0,"Collection hold tested the new alpha instead of old alpha");
    game.update(); expect(game.collectionTicks()==1&&!game.museumRequested(),"Collection hold first tick changed");
    for(unsigned tick=1;tick<200;++tick) { game.update(); }
    expect(game.collectionTicks()==200&&game.collectionBonusAwarded()&&game.rawFossilPoints()==100,
        "First fragment raw100 award missing at hold200");
    for(unsigned tick=200;tick<399;++tick) { game.update(); }
    expect(game.collectionTicks()==399&&!game.museumRequested(),"Museum opened before exact hold400");
    game.update(); expect(game.collectionTicks()==400&&game.museumRequested()&&game.takeMuseumRequest()&&!game.takeMuseumRequest(),
        "Museum request missing or repeated");
    const auto boundary=game; for(int tick=0;tick<30;++tick) { game.update(); } same(game,boundary);
    expect(game.field().config.part==1,"Runtime invented unverified second-fragment setup");
}
void danger()
{
    FossilRuntime game(initialFossilRound(FossilMode::Strategic),mask(),871,true);
    game.clearScriptedGrid(); auto& grid=game.editField().grid;
    grid.originY=412; grid.lastRow=0; grid.cells[400]=1; game.setScriptedReady(true); game.setGates({});
    for(int tick=0;tick<325;++tick) { game.update(); }
    expect(game.dangerTicks()==325&&!game.lost(),"Fossil danger used >=325");
    game.update(); expect(game.dangerTicks()==326&&game.phase()==FossilRuntime::Phase::Crushing&&game.crushedEggs().empty(),
        "Fossil loss threshold/crush ordering changed");
    for(int tick=0;tick<10;++tick) { game.update(); }
    expect(game.phase()==FossilRuntime::Phase::GameOver&&game.gameOverAlpha()>0&&game.recoilY()==60,
        "Fossil loss depended on first accepted shot or failed to fade");
    const auto random=game.randomPreview();
    expect(game.takeDrawRecoil()==60&&game.takeDrawRecoil()==30&&game.randomPreview()==random,"Fossil draw recoil consumed RNG");
}
void drawClock()
{
    FossilRuntime game(initialFossilRound(FossilMode::Strategic),mask(),919,true);
    const auto calm=game.randomPreview();
    expect(game.takeDrawOffset()==std::make_pair(0,0)&&game.randomPreview()==calm,"Idle Fossil Draw consumed RNG");
    game.editKroney().setDuration(4.f);
    for(unsigned tick=0;tick<48;++tick) { game.update(); }
    expect(game.kroney().soundLoopDesired(),"Four-second Kroney fixture did not enter the native loop");
    const auto clockOnly=game.randomPreview();
    expect(game.takeDrawOffset()==std::make_pair(0,0)&&game.randomPreview()==clockOnly,
        "Kroney TickTock was incorrectly used as the native Grind draw gate");
    FossilRuntime moving(initialFossilRound(FossilMode::Strategic),mask(),919,true);
    moving.advanceFragment(fossilRound(FossilMode::Strategic,1,3),mask());moving.update();
    expect(moving.grindLoopDesired()&&moving.transitioning(),"Moving width did not retain the native Grind instance state");
    auto expected=moving.randomState();
    const int x=int(expected.fallback()%3)-1,y=int(expected.fallback()%3)-1;
    const auto ticks=moving.ticks();
    expect(moving.takeDrawOffset()==std::make_pair(x,y)&&moving.ticks()==ticks,"Fossil draw shake changed its two MT draws or simulation clock");
    auto actual=moving.randomState();
    for(unsigned i=0;i<32;++i) {
        expect(actual.range(20)==expected.range(20)&&actual.fallback()==expected.fallback(),"Fossil draw shake used the selection RNG or extra MT draws");
    }
    expect(game.promptAlpha()==144,"Native prompt alpha did not rise by three per playing tick");
    for(unsigned tick=48;tick<90;++tick) { game.update(); }
    expect(game.promptAlpha()==255,"Native prompt alpha did not saturate");
    game.setGates({});game.aim(250,0);expect(game.click().accepted,"Prompt fixture did not accept a real shot");game.update();
    expect(game.promptAlpha()==252,"Native prompt alpha did not fade after first shot");
}
void deterministic()
{
    for(auto mode:{FossilMode::Strategic,FossilMode::Panic}) {
        FossilRuntime a(initialFossilRound(mode),mask(),12345),b(initialFossilRound(mode),mask(),12345);
        for(unsigned tick=0;tick<900;++tick) {
            if(tick%67==0) { const int x=160+int(tick%170); a.aim(x,20); b.aim(x,20); a.click(); b.click(); }
            a.update(); b.update(); same(a,b);
        }
        expect(a.shots().acceptedClicks()>1&&a.gameTime()>0,"Fossil real shot loop did not advance");
    }
}
}
int main()
{
    try { initAndGates(); fragmentLifecycle(); danger(); deterministic(); drawClock();
        std::cout<<"Fossil first-fragment RNG, real match/detach/collection, Museum boundary, gates and loss passed\n"; return 0;
    } catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
}
