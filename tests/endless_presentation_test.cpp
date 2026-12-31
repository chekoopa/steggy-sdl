#include "endless_runtime.h"
#include <iostream>
#include <stdexcept>

namespace {
void expect(bool v,const char* text) { if(!v) { throw std::runtime_error(text); } }
bool sameRandom(EggRandom a,EggRandom b)
{
    for(unsigned i=0;i<64;++i) { if(a.range(20)!=b.range(20) || a.fallback()!=b.fallback()) { return false; } }
    return true;
}
void setup(EndlessRuntime& game,unsigned type,unsigned bonus=0)
{
    game.clearScriptedGrid();game.editField().grid.lastRow=0;game.editField().grid.originY=-50;
    game.editField().hatchMarks={};game.editField().grid.serializedTail[23]=0;
    game.editField().descent.setRate(0);game.editMotion().setReady(true);game.setGates({});
    game.editKroney().setDuration(100000);
    game.placeScriptedEgg({4,0},2);game.placeScriptedEgg({5,0},2);
    game.shots().reset(QueuedEgg{type,bonus},QueuedEgg{3,0});game.aim(250,30);
}
void fire(EndlessRuntime& game)
{
    expect(bool(game.click().flightId),"Presentation fixture did not launch a real projectile");
    for(unsigned i=0;i<200;++i) { game.update();if(!game.impacts().empty()) { break; } }
    expect(game.impacts().size()==1,"Presentation projectile did not produce an impact");
}
std::pair<int,int> expectedShake(EggRandom& random)
{
    const int x=int(random.fallback()%9)-4;
    const int y=int(random.fallback()%9)-4;
    return {x,y};
}
void modifierDraws()
{
    for(unsigned type:{5u,6u,7u}) {
        EndlessRuntime game(2,7000+type);setup(game,2,type);fire(game);
        expect(game.impacts().front().resolution.matched.size()==3 && game.bonuses().collections().size()==1,
            "Geometry bonus was not collected by a real match");
        const unsigned mask=1u<<(type-1);
        for(unsigned i=0;i<30 && !(game.bonusMask()&mask);++i) { game.update(); }
        expect((game.bonusMask()&mask)!=0,"Collected geometry bonus did not activate");
        const auto cells=game.field().grid.cells;const float y=game.field().grid.originY;
        const int width=game.field().width;const auto ticks=game.ticks(),time=game.gameTime();
        const auto remaining=game.bonuses().effects().front().remaining;
        auto expected=game.randomState();unsigned seen=0;bool positions[81]{};
        for(unsigned draw=0;draw<64;++draw) {
            const auto offset=expectedShake(expected);
            expect(game.takeDrawOffset()==offset,"Bonus Draw changed native X-then-Y MT modulo-nine order");
            positions[unsigned(offset.first+4)*9+unsigned(offset.second+4)]=true;
            expect(sameRandom(game.randomState(),expected),"Bonus Draw consumed other than exactly two app-MT values");
        }
        for(bool position:positions) { seen+=position; }
        expect(seen>20,"Draw fixture did not exercise a useful spread of native offsets");
        expect(game.field().grid.cells==cells && game.field().grid.originY==y && game.field().width==width &&
            game.ticks()==ticks && game.gameTime()==time && game.bonuses().effects().front().remaining==remaining,
            "Native Draw advanced field, bonus or simulation clocks");
        game.setPaused(true);const auto offset=expectedShake(expected);
        expect(game.takeDrawOffset()==offset && sameRandom(game.randomState(),expected) && game.ticks()==ticks,
            "A requested paused Draw used a different native RNG rule");
    }
}
void playingRecoil()
{
    EndlessRuntime game(2,9517);setup(game,0);fire(game);
    expect(game.impacts().front().state==EggFlight::State::Detonated &&
        game.motion().phase()==EndlessMotion::Phase::Playing && game.recoilY()==-50 && !game.bonusMask(),
        "Bomb did not establish live-play recoil");
    const auto random=game.randomState();const auto ticks=game.ticks(),time=game.gameTime();
    expect(game.takeDrawRecoil()==0 && game.recoilY()==-50,"Legacy GameOver-only getter changed its contract");
    for(int y:{-50,-25,-12,-6,-3,-1,0,0}) {
        expect(game.takeDrawOffset()==std::make_pair(0,y),"Live-play recoil did not halve toward zero");
        expect(sameRandom(game.randomState(),random) && game.ticks()==ticks && game.gameTime()==time,
            "Recoil Draw consumed RNG or simulation time");
    }
}
EndlessRuntime naturalLoss(bool tutorial=false,unsigned bonus=0)
{
    EndlessRuntime game(2,49213,tutorial);game.clearScriptedGrid();
    auto& field=game.editField();field.grid.lastRow=0;field.grid.originY=412;
    field.hatchMarks={};field.grid.serializedTail[23]=0;field.descent.setRate(0);
    game.editMotion().setReady(true);game.setGates({});game.editKroney().setDuration(100000);
    game.placeScriptedEgg({4,0},1);game.placeScriptedEgg({5,0},1);
    game.shots().reset(QueuedEgg{1,bonus},QueuedEgg{2,0});
    for(unsigned i=0;i<324;++i) { game.update(); }
    expect(game.dangerTicks()==324 && game.motion().phase()==EndlessMotion::Phase::Playing,
        "Danger fixture lost before the native strict boundary");
    game.aim(250,40);expect(bool(game.click().flightId),"Danger rescue did not launch");
    game.update();expect(game.impacts().empty() && game.dangerTicks()==325,"Boundary shot landed too soon");
    game.update();expect(game.impacts().size()==1 && game.impacts().front().resolution.matched.size()==3 &&
        game.motion().phase()==EndlessMotion::Phase::Crushing,"Native loss-before-impact order changed");
    for(unsigned i=0;i<20 && game.motion().phase()!=EndlessMotion::Phase::GameOver;++i) { game.update(); }
    expect(game.motion().phase()==EndlessMotion::Phase::GameOver && game.field().grid.originY==496 &&
        game.gameOverTicks()==0 && game.motion().gameOverAlpha()==0 && game.recoilY()==60,
        "GameOver birth was counted as an existing-actor tick or missed native clamp/recoil");
    return game;
}
void gameOverShakePriority()
{
    // The genuine rescue match collected Widen while loss had already begun.
    // Common collection/effect updates continue after the crushing transition.
    auto game=naturalLoss(false,6);
    for(unsigned i=0;i<30 && !(game.bonusMask()&32);++i) { game.update(); }
    expect((game.bonusMask()&32) && game.recoilY()==60,"Late Widen did not reach active GameOver Draw");
    auto random=game.randomState();const auto ticks=game.ticks();
    expect(game.takeDrawOffset()==expectedShake(random) && game.recoilY()==60 &&
        sameRandom(game.randomState(),random) && game.ticks()==ticks,
        "Native bonus shake did not take priority over GameOver recoil damping");
    for(unsigned i=0;i<40 && (game.bonusMask()&32);++i) { game.update(); }
    expect(!(game.bonusMask()&32),"Widen outlived its native active duration");
    random=game.randomState();
    expect(game.takeDrawOffset()==std::make_pair(0,60) && game.takeDrawOffset()==std::make_pair(0,30) &&
        sameRandom(game.randomState(),random),"Saved recoil did not resume after bonus shake expired");
}
void freeze(EndlessRuntime& game)
{
    const auto ticks=game.ticks(),time=game.gameTime();const auto post=game.gameOverTicks();
    const auto random=game.randomState();const auto alpha=game.motion().gameOverAlpha();
    game.setPaused(true);for(unsigned i=0;i<12;++i) { game.update(); }
    game.setPaused(false);EndlessShotGates gates;gates.countdown336=2;game.setGates(gates);
    for(unsigned i=0;i<12;++i) { game.update(); }
    game.setGates({});
    expect(game.ticks()==ticks && game.gameTime()==time && game.gameOverTicks()==post &&
        game.motion().gameOverAlpha()==alpha && sameRandom(game.randomState(),random),
        "Pause/countdown advanced GameOver clocks or simulation RNG");
}
void qualificationBoundary()
{
    auto game=naturalLoss();const auto time=game.gameTime();
    expect(game.score()==30 && game.resultScore()==30,"Loss fixture did not retain its genuine late match score");
    freeze(game);
    for(unsigned post=1;post<=349;++post) {
        game.update();expect(game.gameOverTicks()==post && game.gameTime()==time,"Postloss clock or stopped game timer differs");
        if(post==1) { expect(game.motion().gameOverAlpha()==2,"First postloss alpha tick differs"); }
        if(post==125) { expect(game.motion().gameOverAlpha()==250,"Inchy-pop boundary alpha differs"); }
        if(post>=128) { expect(game.motion().gameOverAlpha()==255,"GameOver alpha did not saturate"); }
    }
    freeze(game);expect(game.gameOverTicks()==349,"Pause changed the last pre-results tick");

    // Stage a valid live collision at the common/mode dispatcher boundary.
    // Whirley's public native probe sets its real pending-hit state; no score,
    // stats or achievement fields are modified. Runtime must execute the real
    // late Whirley destruction/award after taking the qualification snapshot.
    auto bird=Whirley::spawn(250,game.field().width/2,0,4,[] { return 0u; });
    for(unsigned i=0;i<200 && bird.carryCenter().y>340;++i) { bird.update(250,game.field().width/2); }
    expect(bird.phase()==Whirley::Phase::Flying && bird.alive(),"Qualification Whirley did not arrive");
    bird.stop();bird.update(250,game.field().width/2);
    const auto bounds=bird.collisionBounds();
    expect(bird.probe((bounds.left+bounds.right)/2,(bounds.top+bounds.bottom)/2)==8 && bird.shotPending(),
        "Qualification fixture did not create an actual native pending collision");
    const_cast<std::vector<Whirley>&>(game.whirleys()).push_back(bird);
    game.update();
    expect(game.gameOverTicks()==350 && game.resultScore()==30 && game.score()==280 &&
        game.whirleysShot()==1 && game.whirleyAwards().size()==1 && game.comboIndex()==0,
        "Results qualification did not precede the final tick's late Whirley award");
    expect(!game.scorePopups().empty() && game.scorePopups().back().text=="+250" &&
        game.scorePopups().back().remaining==150 && game.scorePopups().back().blink==25,
        "Final-tick Whirley popup received a premature common-list update");
    const auto random=game.randomState();const auto ticks=game.ticks();
    for(unsigned i=0;i<32;++i) { expect(game.resultScore()==30,"Qualification snapshot changed on read"); }
    expect(game.ticks()==ticks && sameRandom(game.randomState(),random),"Qualification reads changed clocks or RNG");
    // Host stops calling gameplay Update once results exist. A diagnostic
    // extra call must still retain the first qualification score, not recache.
    game.update();expect(game.resultScore()==30 && game.score()==280 && game.whirleysShot()==1,
        "Qualification snapshot was overwritten or the Whirley award repeated");
}
void tutorialCounterIsolation()
{
    // Ordinary shell counters must not alter the existing Tutorial-owned flow.
    auto game=naturalLoss(true);const auto time=game.gameTime();
    for(unsigned i=0;i<175;++i) { game.update(); }
    expect(game.gameOverTicks()==0 && game.motion().gameOverAlpha()==255 && game.gameTime()==time &&
        game.score()==0 && game.resultScore()==0,"Ordinary loss presentation leaked into Tutorial clocks or scoring");
}
}
int main()
{
    try { modifierDraws();playingRecoil();gameOverShakePriority();qualificationBoundary();tutorialCounterIsolation(); }
    catch(const std::exception& e) { std::cerr<<e.what()<<'\n';return 1; }
    std::cout<<"Endless native Draw MT/recoil, genuine geometry bonuses, postloss clocks and qualification-before-Whirley boundary passed\n";
}
