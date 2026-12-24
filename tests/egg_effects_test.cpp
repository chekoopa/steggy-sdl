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
}
int main()
{
    try { testExplosion(); testShellPhysics(); testMasks(); }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
    std::cout << "Explosion frames, shell physics and original mask arithmetic passed\n";
}
