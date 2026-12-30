#include "whirley.h"
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace {
void expect(bool v, const char* message) { if (!v) { throw std::runtime_error(message); } }
struct Random {
    std::vector<std::uint32_t> values; unsigned used = 0;
    std::uint32_t next() { expect(used < values.size(),"Unexpected Whirley MT draw"); return values[used++]; }
};
void spawn()
{
    Random r{{0,105}};
    auto still = Whirley::spawn(250,153,0,4,[&] { return r.next(); });
    expect(r.used == 2 && still.x() == 302 && still.y() == 570 && still.vx() == 0 && still.vy() == -20 &&
        still.maximumX() == 0 && still.maximumY() == 1 && still.eggType() == 4,"Rank-zero spawn changed");
    expect(still.probe(0,0) == 0,"Uninitialized native bounds became a live hit region");
    Random l{{1,105,0}};
    auto left = Whirley::spawn(250,153,2,5,[&] { return l.next(); });
    expect(l.used == 3 && left.x() == 198 && left.vx() == -float(double(1.2f)*double(1.2f)) && left.vx() == left.maximumX(),"Spawn direction/random order changed");
    const auto egg = left.carryCenter();
    expect(egg.x == 209 && egg.y == 618,"Left-facing carry location changed");
    Random h{{0,0,1}};
    auto capped = Whirley::spawn(250,153,100,6,[&] { return h.next(); });
    expect(capped.maximumY() == 12 && capped.vx() == 0,"Rank cap or odd direction changed");
    capped.update(250,153);
    expect(capped.frame() == 0.25f && capped.y() == 550 && capped.vy() == float(double(-20)*double(0.9f)),"Arrival first tick changed");
}
void motion()
{
    Random r{{0,0}};
    auto w = Whirley::spawn(250,153,0,4,[&] { return r.next(); });
    unsigned ticks = 0;
    while (w.phase() == Whirley::Phase::Arriving && ticks++ < 100) { w.update(250,153); }
    expect(ticks < 100 && w.phase() == Whirley::Phase::Flying && w.vy() == -1,"Arrival did not become normal flight");
    const auto x = w.x(), y = w.y(), frame = w.frame();
    w.stop();
    for (unsigned i = 0; i < 100; ++i) { const auto e = w.update(250,153); expect(!e.escaped && !e.shot,"Stopped Whirley emitted an outcome"); }
    expect(w.x() == x && w.y() == y && w.frame() == std::fmod(frame+25.f,12.f),"Tutorial stop froze animation or moved the carrier");
    Random r2{{1,0,0}};
    auto bounce = Whirley::spawn(250,153,2,4,[&] { return r2.next(); });
    bool reflected = false;
    for (unsigned i = 0; i < 500 && bounce.alive(); ++i) {
        const auto vx = bounce.vx(); bounce.update(250,153);
        if (vx < 0 && bounce.vx() > 0) { reflected = true; break; }
    }
    expect(reflected,"Whirley did not reflect at the left field margin");
}
void collisionAndOutcomes()
{
    Random r{{0,0}}; auto w = Whirley::spawn(250,153,0,4,[&] { return r.next(); });
    w.update(250,153);
    const auto b = w.collisionBounds();
    expect(b.left == 217 && b.right == 261 && b.top == 596 && b.bottom == 640,"Carry collision is not based on pre-movement position");
    expect(w.probe(b.left-1,b.top) == 0 && w.probe(b.left,b.top,false) == 8 && !w.shotPending(),"Preview or left bound changed");
    expect(w.probe(b.right,b.bottom) == 8 && w.shotPending(),"Inclusive live collision bounds changed");
    const auto carry = w.carryCenter(); const float oldY = w.y(), oldFrame = w.frame();
    const auto hit = w.update(250,153);
    expect(hit.shot && !hit.escaped && hit.shotEggCenter.x == carry.x && hit.shotEggCenter.y == carry.y &&
        w.phase() == Whirley::Phase::Shot && w.y() == oldY-7 && w.frame() == oldFrame+1.25f,"Shot consumption/update ordering changed");
    expect(w.probe(carry.x,carry.y) == 0,"Shot Whirley kept an active carry hitbox");
    unsigned shotEvents = 1, removed = 0;
    while (w.alive()) { const auto e = w.update(250,153); shotEvents += e.shot; removed += e.removedShot; expect(!e.escaped,"Shot carrier added a color"); }
    expect(shotEvents == 1 && removed == 1 && !w.update(250,153).removedShot,"Shot outcome repeated");
    Random free{{0,0}}; auto escaped = Whirley::spawn(250,153,0,4,[&] { return free.next(); });
    unsigned added = 0;
    for (unsigned i = 0; i < 2000 && escaped.alive(); ++i) { const auto e = escaped.update(250,153); added += e.escaped; expect(!e.shot && !e.removedShot,"Unshot carrier emitted shot events"); }
    expect(!escaped.alive() && added == 1 && escaped.y() < -50,"Unshot carrier did not deliver the new color once");
}
}
int main()
{
    try { spawn(); motion(); collisionAndOutcomes(); std::cout << "Whirley spawn MT, flight, carry collision, Tutorial stop and terminal events passed\n"; return 0; }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
