#include "time_trial_runtime.h"
#include <iostream>
#include <stdexcept>
namespace {
void expect(bool value,const char* message) { if(!value) { throw std::runtime_error(message); } }
void same(const TimeTrialRuntime& a,const TimeTrialRuntime& b)
{
    expect(a.ticks()==b.ticks()&&a.gameTime()==b.gameTime()&&a.randomPreview()==b.randomPreview(),"Time Trial clocks/RNG diverged");
    expect(a.field().grid.cells==b.field().grid.cells&&a.field().grid.originY==b.field().grid.originY&&
        a.field().grid.lastRow==b.field().grid.lastRow&&a.field().grid.serializedTail==b.field().grid.serializedTail,"Time Trial grid diverged");
    expect(a.cachedBottom()==b.cachedBottom()&&a.won()==b.won()&&a.winAlpha()==b.winAlpha()&&a.winTicks()==b.winTicks()&&a.promptAlpha()==b.promptAlpha(),
        "Time Trial phase diverged");
}
void initialization()
{
    constexpr std::uint32_t seed=12345;
    EggRandom expected(seed>>1,seed);
    auto field=makeTimeTrialField(2,[&] { return expected.fallback(); },true);
    const auto selection=expected.range(20),fallback=expected.fallback();
    TimeTrialRuntime game(2,seed,true);
    expect(game.randomPreview()==std::make_pair(selection,fallback)&&game.shots().loaded()->type()==1&&
        game.shots().loaded()->bonus()==0&&!game.shots().feeder().held(),"Time Trial init consumed a selector or invented held egg");
    expect(game.field().grid.cells==field.grid.cells&&game.field().grid.originY==-1006&&game.field().grid.lastRow==29,
        "Time Trial Normal initial finite field changed");
    expect(!game.click().accepted,"Tutorial Time Trial input guard missing");
    auto random=game.randomState();
    const auto held=selectBottomGridEggColor(game.field().grid,random,true);
    random.fallback(); random.fallback(); // First Tank idle Update.
    const auto expectedSelection=random.range(20),expectedFallback=random.fallback();
    game.update();
    expect(game.shots().feeder().held()&&game.shots().feeder().held()->egg.type==held&&game.shots().feeder().held()->egg.bonus==0&&
        game.randomPreview()==std::make_pair(expectedSelection,expectedFallback),"Time Trial first feeder/actor RNG order changed");
    const auto cells=game.field().grid.cells;
    for(int tick=0;tick<450;++tick) { game.update(); }
    expect(game.ready()&&game.field().grid.cells==cells&&game.gameTime()==0&&!game.won(),
        "Time Trial entrance inserted rows or required first click");
}
void realClear()
{
    TimeTrialRuntime game(2,321,true); game.clearScriptedGrid();
    auto& grid=game.editField().grid; grid.originY=31; grid.lastRow=0;
    grid.cells[600]=1; grid.cells[700]=1;
    game.editMotion().setReady(true); game.setGates({}); game.shots().reset(QueuedEgg{1,0},QueuedEgg{2,0});
    int pointer=-1;
    for(int x=100;x<=400;++x) {
        const auto candidate=EggFlight::launch(250,EggFlight::aimAngle(250,x,30),1);
        const auto landing=candidate.predictLanding(grid,game.field().width);
        if(!landing) { continue; }
        auto copy=grid; copy.cells[std::size_t(landing->column*100+landing->row)]=1;
        copy.lastRow=std::max(copy.lastRow,float(landing->row));
        if(resolveEggMatch(copy,*landing,1).matched.size()==3) { pointer=x; break; }
    }
    expect(pointer>=0,"No genuine Time Trial clear trajectory");
    game.recordRowsDraw(); expect(game.maximumRows()==1,"Rows draw did not record native high-water field");
    game.aim(pointer,30); expect(game.click().flightId.has_value(),"Time Trial did not launch a genuine clear shot");
    for(int tick=0;tick<150&&game.impacts().empty();++tick) { game.update(); }
    expect(game.impacts().size()==1&&game.impacts()[0].resolution.matched.size()==3&&!game.won()&&game.eggsBroken()==3,
        "Time Trial counted a match incorrectly or won before next Grid Update");
    const auto atImpact=game.gameTime(); game.update();
    expect(game.won()&&game.winAlpha()==0&&game.winTicks()==0&&game.gameTime()==atImpact+1&&game.elapsedTicks()==-std::int64_t(atImpact+1),
        "Time Trial first victory tick/negative score changed");
    expect(!game.click().accepted&&!game.lost(),"Time Trial win allowed firing or became a loss");
    for(int tick=0;tick<30;++tick) { game.update(); }
    expect(game.winAlpha()==60&&game.winTicks()==30&&game.gameTime()==atImpact+1&&game.rowsToGo()==0,"Time Trial win fade/controller/timer changed");
    const auto frozenTick=game.ticks();game.setPaused(true);game.update();
    expect(game.winTicks()==30&&game.ticks()==frozenTick,"Paused Time Trial advanced its end Inchy");
    game.setPaused(false);EndlessShotGates frozen;frozen.countdown336=1;game.setGates(frozen);game.update();
    expect(game.winTicks()==30&&game.ticks()==frozenTick,"Time Trial336 barrier advanced its end Inchy");game.setGates({});
    const auto random=game.randomPreview(); const auto ticks=game.ticks();
    game.recordRowsDraw(); expect(game.maximumRows()==1&&game.randomPreview()==random&&game.ticks()==ticks,
        "Rows Draw changed simulation/RNG or cleared its high-water value");
}
void gatesAndNoLoss()
{
    TimeTrialRuntime game(2,819,true),sameGame(2,819,true);
    EndlessShotGates g; g.countdown336=1; game.setGates(g); game.update(); same(game,sameGame);
    game.setGates({}); game.setPaused(true); game.aim(400,20); game.update();
    expect(!game.click().accepted,"Paused Time Trial accepted a click"); same(game,sameGame);
    game.setPaused(false); g={}; g.dialog340=true; game.setGates(g);
    expect(!game.click().accepted,"Time Trial dialog allowed a shot"); game.update();
    expect(game.ticks()==1,"Time Trial invented a dialog Update freeze");
    game.clearScriptedGrid(); auto& grid=game.editField().grid;
    grid.lastRow=0; grid.cells[600]=1; game.editMotion().setReady(true); game.setGates({});
    for(int tick=0;tick<400;++tick) { grid.originY=412; game.update(); }
    expect(game.dangerTicks()==400&&!game.lost()&&!game.won()&&!game.flash()&&grid.serializedTail[16]==0,
        "Time Trial inherited Endless danger loss/flashing");
    bool rejected=false; try { game.placeScriptedEgg({1,1},1,1); } catch(const std::invalid_argument&) { rejected=true; }
    expect(rejected,"Time Trial silently accepted an unsupported bonus path");
}
void deterministic()
{
    for(int skill=1;skill<=3;++skill) {
        TimeTrialRuntime a(skill,91234),b(skill,91234);
        for(unsigned tick=0;tick<900;++tick) {
            if(tick%71==0) { const int x=150+int(tick%200); a.aim(x,20); b.aim(x,20); a.click(); b.click(); }
            a.update(); b.update(); same(a,b);
        }
        expect(a.started()&&a.gameTime()>0,"Time Trial real finite-field loop did not advance");
    }
}
void calmTankBelowLine()
{
    TimeTrialRuntime game(2,819,true);game.clearScriptedGrid();
    auto& grid=game.editField().grid;grid.originY=300;grid.lastRow=0;
    for(int col=4;col<=7;++col) { grid.cells[std::size_t(col*100)]=1; }
    game.editMotion().setReady(true);game.setGates({});game.shots().reset(QueuedEgg{1,0},QueuedEgg{2,0});
    game.update();expect(game.dangerTicks()>0,"Tank panic fixture did not cross the Time Trial line");
    game.aim(250,0);expect(bool(game.click().flightId),"Tank panic fixture did not launch a genuine shot");
    for(int tick=0;tick<150 && game.impacts().empty();++tick) { game.update(); }
    expect(game.impacts().size()==1 && game.impacts()[0].resolution.matched.size()==5 && game.dangerTicks()>0,
        "Tank panic fixture did not make a five-egg match below the line");
    expect(game.tank().pose()==Tank::Pose::Speaking,"Time Trial danger incorrectly suppressed Tank's normal reaction");
}
}
int main()
{
    try { initialization(); realClear(); gatesAndNoLoss(); deterministic(); calmTankBelowLine();
        std::cout<<"Time Trial finite field, selector RNG, real clear/win timer, gates and no-loss behavior passed\n"; return 0;
    } catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
}
