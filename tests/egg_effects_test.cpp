#include "egg_effects.h"

#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
void expect(bool value, const char* message)
{
    if (!value) { throw std::runtime_error(message); }
}
void testExplosion()
{
    EggExplosion boom(250,100,true);
    expect(boom.x == 250 && boom.y == 95 && boom.frame() == 0 && boom.large,"Explosion initialization differs");
    expect(boom.update() && boom.frame() == 0 && boom.y == 94.75f,"Explosion first scene update differs");
    for (unsigned i = 1; i < 75; ++i) { expect(boom.update(),"Explosion expired before its final frame"); }
    expect(boom.frame() == 14 && boom.y == 76.25f,"Explosion final frame or upward drift differs");
    expect(!boom.update(),"Explosion retained an out-of-atlas frame");
    EggExplosion small(250,100);
    expect(!small.large,"Cell explosion incorrectly used the enlarged drawing branch");
    EggExplosion fast(250,100,false,0.5f), slow(250,100,false,0.25f);
    for (unsigned tick = 1; tick < 30; ++tick) {
        expect(fast.update() && slow.update(),"Dynamite boom expired too early");
    }
    expect(!fast.update() && slow.update() && slow.phase == 7.5f,
        "Dynamite boom animation speeds did not retain their independent lifetimes");
    for (unsigned tick = 31; tick < 60; ++tick) { expect(slow.update(),"Slow dynamite boom expired early"); }
    expect(!slow.update(),"Slow dynamite boom retained an out-of-atlas frame");
}
void testShellPhysics()
{
    for (unsigned piece = 0; piece < 4; ++piece) {
        EggShellFragment shell(250,100,18,piece);
        const bool left = piece == 0 || piece == 2, up = piece < 2;
        expect((shell.vx < 0) == left && (shell.vy < 0) == up && shell.type == 18 && shell.quadrant == piece,
            "Shell angle, quadrant or special-egg frame differs");
        expect(std::abs(std::abs(shell.vx)-2.12132f) < 0.00001f && std::abs(std::abs(shell.vy)-7.071068f) < 0.00001f,
            "Shell's initial speed differs");
        expect(std::abs(shell.gravity-(up ? 1.0363636f : 1.1515151f)) < 0.00001f,"Shell height-dependent gravity differs");
        const float vx = shell.vx, vy = shell.vy, gravity = shell.gravity;
        expect(shell.update() && std::abs(shell.x-(250+vx)) < 0.00001f &&
            std::abs(shell.y-(100+vy/6.f)) < 0.00001f && shell.vy == vy+gravity &&
            std::abs(shell.vx-vx*0.99f) < 0.00001f,"Shell integration order or horizontal drag differs");
        unsigned ticks = 1;
        while (shell.update() && ticks < 1000) { ++ticks; }
        expect(ticks < 1000 && shell.y > 650,"Shell failed to leave the scene");
    }
}
void testMasks()
{
    Image eggs{700,39,std::vector<std::uint32_t>(700*39,0xff123456u)};
    Image mask{35,39,std::vector<std::uint32_t>(35*39,0xff000000u)};
    mask.pixels[0] = 0;
    mask.pixels[1] = 0x80000000u;
    eggs.pixels[1] = 0x81123456u;
    const auto atlas = makeEggShellAtlas(eggs,mask);
    expect(atlas.pixels[0] == 0x00123456 && atlas.pixels[1] == 0x40123456 && atlas.pixels[2] == 0xfe123456 &&
        atlas.pixels[35] == 0x00123456 && atlas.pixels[36] == 0x7f123456,
        "Crack mask did not preserve RGB, repeat every 35 pixels or use alpha product divided by 256");
    expect(eggs.pixels[0] == 0xff123456 && mask.pixels[0] == 0,"Shell atlas preparation changed its source data");
    bool rejected = false;
    try { makeEggShellAtlas(eggs,Image{}); } catch (const std::invalid_argument&) { rejected = true; }
    expect(rejected,"Invalid shell mask geometry was accepted");
}
void testYolkAndWhite()
{
    EggYolk yolk(250,100,1);
    expect(yolk.frame == 1 && yolk.vy == 0 && yolk.update() && yolk.y == 100 &&
        std::abs(yolk.vy-1.1515151f) < 0.00001f,"Yolk variant, gravity or first stationary tick differs");
    expect(yolk.update() && std::abs(yolk.y-100.19192f) < 0.00001f,"Yolk did not use the one-sixth vertical step");
    EggWhiteDrop white(250,100,0);
    expect(white.x == 250 && white.y == 106 && white.vx == 0 && white.vy == 3,
        "White splash did not start two velocity steps from its center");
    expect(white.update() && white.y == 109 && white.vy == 3.2f,"White splash integration or gravity differs");
    EggWhiteDrop edge(250,641,0);
    expect(edge.update() && edge.y == 650 && !edge.update(),"White splash boundary must include Y=650");
    EggYolk edgeYolk(250,650,0);
    expect(edgeYolk.update() && !edgeYolk.update(),"Yolk boundary must include Y=650");
}
void testDebrisRandomOrder()
{
    EggDebris debris;
    std::vector<std::uint32_t> values{3,0,0,90};
    std::size_t calls = 0;
    const auto next = [&] { return values.at(calls++); };
    debris.destroy(250,100,1,0,next);
    expect(calls == 4 && debris.yolks.size() == 1 && debris.yolks[0].frame == 1 && debris.whites.size() == 2 &&
        debris.whites[0].y == 109 && std::abs(debris.whites[1].x-259.f) < 0.00001f,
        "Yolk/count/angle draws or first-tick splash positions differ");
    debris.update();
    expect(calls == 4,"Debris update unexpectedly consumed random numbers");
    debris = {}; calls = 0; values = {2,1,0,180,270};
    debris.destroy(250,100,0x101,0,next);
    expect(calls == 5 && debris.yolks.empty() && debris.whites.size() == 2,
        "Hatched egg spawned a yolk or lost its sprite/sound selection draws");
    expect(debris.hatchlings.size() == 1 && debris.hatchlings[0].frame == 2 && debris.hatchlings[0].y == 90 &&
        debris.hatchlings[0].hold == 49,"Hatchling variant, position or first hold tick differs");
    debris = {}; calls = 0; values.assign(120,0);
    values.insert(values.end(),{3,9,0,30,60,90,120,150,180,210,240,270,300});
    debris.destroy(250,100,1,2,next);
    expect(calls == 133 && debris.stars.size() == 40 && debris.yolks.size() == 1 && debris.whites.size() == 11,
        "Multiplier stars did not precede the yolk/count/angle draws or upper splash count differs");
    for (unsigned i = 0; i < 1000; ++i) { debris.update(); }
    expect(debris.stars.empty() && debris.yolks.empty() && debris.whites.empty(),"Debris did not expire");
    calls = 0; values = {0,0,0,90};
    debris.destroy(250,700,1,0,next);
    expect(calls == 4 && debris.yolks.empty() && debris.whites.empty(),"Off-screen newborn debris was drawn for an extra tick");
}
void testSceneOrder()
{
    EggDebris debris;
    std::uint64_t order = 10;
    unsigned draws = 0;
    std::uint64_t collectionOrder = 0;
    debris.destroy(250,100,0x201,2,[&] { ++draws; return 0u; },[&] { return order++; },[&] { collectionOrder = order++; });
    expect(draws == 124 && order == 54 && debris.stars.front().drawOrder == 10 &&
        debris.stars.back().drawOrder == 49 && collectionOrder == 50 && debris.yolks.front().drawOrder == 51 &&
        debris.whites.front().drawOrder == 52 && debris.whites.back().drawOrder == 53,
        "Native stars/yolk/splashes insertion order changed RNG use or lost scene ordering");
    debris.destroy(250,100,0x101,0,[&] { ++draws; return 0u; },[&] { return order++; });
    expect(debris.hatchlings.back().drawOrder == 54 && debris.whites.back().drawOrder == 56 && draws == 129,
        "Hatchling did not keep its place before splashes from the same egg");
}
void testWowStars()
{
    EggDebris debris;
    unsigned calls = 0;
    constexpr unsigned values[] = {7,450,15};
    debris.pointBonus(250,100,[&] { return values[calls++%3]; });
    expect(calls == 120 && debris.stars.size() == 40 && debris.stars[0].frame == 2 &&
        std::abs(debris.stars[0].x-260.5f) < 0.00001f && std::abs(debris.stars[0].y-100.f) < 0.00001f &&
        std::abs(debris.stars[0].vx-3.5f) < 0.00001f && std::abs(debris.stars[0].vy-0.1f) < 0.00001f,
        "Wow star draw order, modular ranges, radius offset or half-radius velocity differs");
    EggWowStar edge(250,610,0,0,0);
    expect(edge.update() && edge.y == 610 && !edge.update(),"Wow star boundary must include Y=610");
    debris = {}; calls = 0;
    debris.pointBonus(250,700,[&] { ++calls; return 0u; });
    expect(calls == 120 && debris.stars.empty(),"Off-screen newborn stars survived or skipped their random draws");
}
void testHatchling()
{
    EggDebris debris;
    for (int y : {650,649}) {
        debris.hatchlings.emplace_back(250,y,1);
        debris.hatchlings.back().hold = 0; debris.hatchlings.back().vy = 6;
    }
    expect(debris.update() == 1 && debris.hatchlings.size() == 1 && debris.hatchlings[0].y == 650,
        "Hatchling removal events lost the strict Y>650 boundary");
    expect(debris.update() == 1 && debris.update() == 0,"Hatchling removal event was skipped or repeated");
    EggHatchling baby(250,100,1);
    for (unsigned i = 0; i < 50; ++i) { expect(baby.update(),"Hatchling expired during its hold"); }
    expect(baby.hold == 0 && baby.y == 100 && baby.vy == 0,"Hatchling moved before the fifty-tick hold ended");
    expect(baby.update() && baby.y == 100 && baby.vy > 1,"Hatchling did not enter the first stationary falling tick");
    expect(baby.update() && baby.y > 100 && baby.x == 250,"Hatchling did not fall vertically");
    for (unsigned i = 0; i < 1000 && baby.update(); ++i) {}
    expect(baby.y > 650,"Hatchling survived below its removal boundary");
}
void testScorePopup()
{
    ScorePopup popup(250,100,"+10x2",90,31);
    expect(popup.x == 205 && popup.y == 85 && popup.remaining == 150 && !popup.yellow,"Popup centering or initial style differs");
    for (unsigned i = 0; i < 24; ++i) { expect(popup.update(),"Popup expired before its first color change"); }
    expect(!popup.yellow && popup.blink == 1,"Popup changed color before tick 25");
    expect(popup.update() && popup.yellow && popup.blink == 25 && std::abs(popup.y-77.5f) < 0.0001f,
        "Popup color cycle or upward speed differs");
    for (unsigned i = 25; i < 149; ++i) { expect(popup.update(),"Popup expired before lifetime reached one"); }
    expect(popup.remaining == 1 && !popup.update(),"Popup did not expire on its 150th update");
    ScorePopup high(100,-35,"+10",20,31);
    expect(!high.update(),"Popup above -50 stayed alive");
    for (bool first : {true,false}) {
        ScorePopup clear(250,270,"+500",80,31,true,first);
        const unsigned duration = first ? 275 : 200;
        const float y = clear.y;
        for (unsigned i = 1; i < duration; ++i) { expect(clear.update() && clear.y == y,"Completion popup moved or expired too soon"); }
        expect(!clear.update(),"Completion popup lifetime differs");
    }
}
}
int main()
{
    try { testExplosion(); testShellPhysics(); testMasks(); testYolkAndWhite(); testDebrisRandomOrder(); testSceneOrder(); testWowStars(); testHatchling(); testScorePopup(); }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
    std::cout << "Explosion frames, shell physics and original mask arithmetic passed\n";
}
