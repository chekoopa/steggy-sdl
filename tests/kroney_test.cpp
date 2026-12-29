#include "kroney.h"
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
void expect(bool v, const char* message) { if (!v) { throw std::runtime_error(message); } }
void initialFlip(Kroney& k)
{
    for (unsigned tick = 0; tick < 46; ++tick) {
        expect(!k.update(false).elapsed && k.phase() == Kroney::Phase::Flip,"Initial flip ended early or emitted Whirley event");
    }
    expect(!k.update(false).elapsed && k.phase() == Kroney::Phase::Normal && k.frame() == 0,"Initial flip completion differs");
}
void animationAndGates()
{
    Kroney k;
    expect(k.bodyY() == -100 && k.remaining() == 60 && k.sandFraction() == 0,"Kroney initial state differs");
    initialFlip(k);
    k.update(false);
    expect(k.bodyY() == -99 && k.frame() == 0.1f && k.remaining() == 60,"Pre-shot pose update or clock gate differs");
    for (unsigned tick = 0; tick < 300; ++tick) { k.update(false); expect(k.frame() >= 0 && k.frame() < 8,"Normal frame escaped sheet"); }
    expect(k.bodyY() == 120 && k.remaining() == 60 && k.sandFraction() == 0,"Idle pose or paused countdown differs");
    k.update(false,2); expect(k.bodyY() == 120,"Loss checked arbitrary nonzero byte instead of exact1");
    k.update(false,1); expect(k.bodyY() == 101,"Loss body subtraction/rise order differs");
    for (unsigned tick = 0; tick < 100; ++tick) { k.update(false,1); }
    expect(k.bodyY() == -499,"Loss clamp did not precede the normal +1 rise");
}
void countdownAndEvents()
{
    Kroney k(6); initialFlip(k);
    unsigned alarm = 0, warning = 0, elapsed = 0;
    bool loop = false, sawAlert = false, sawFlip = false;
    for (unsigned tick = 0; tick < 800; ++tick) {
        const auto e = k.update(true);
        if (e.alarm != Kroney::Alarm::None) { ++alarm; expect(e.alarm == Kroney::Alarm::First,"Wrong initial alarm"); }
        warning += e.threeSecondWarning; elapsed += e.elapsed;
        loop = loop || k.soundLoopDesired(); sawAlert = sawAlert || k.alertVisible();
        sawFlip = sawFlip || k.phase() == Kroney::Phase::Flip;
        if (e.elapsed) { break; }
    }
    expect(alarm == 1 && warning == 1 && elapsed == 1 && loop && sawAlert && sawFlip,"Countdown events or subsequent flip return differ");
    expect(k.remaining() == 6 && k.sandFraction() == 0 && k.phase() == Kroney::Phase::Normal,"Cycle did not restore duration and sand");
    for (unsigned tick = 0; tick < 410; ++tick) {
        const auto e = k.update(true);
        if (e.alarm != Kroney::Alarm::None) { expect(e.alarm == Kroney::Alarm::Second,"Native alternate alarm phase was reset on ordinary flip"); return; }
    }
    throw std::runtime_error("Second cycle alarm missing");
}
void overrides()
{
    for (float duration : {3.f,4.f,5.f,6.f}) {
        Kroney boundary(duration); initialFlip(boundary); boundary.update(false);
        expect(boundary.soundLoopDesired() == (duration > 3 && duration < 5),"Loop strict duration boundary differs");
        expect(boundary.faceAt5580() == (duration > 5),"Draw face threshold differs");
    }
    Kroney k(100000); initialFlip(k);
    const auto old = k.remaining(); k.update(true);
    expect(k.remaining() == float(double(old)-double(0.01f)),"Tutorial duration did not retain native float subtraction");
    k.setDuration(1); initialFlip(k); k.setAlternateAlarm43(true);
    expect(k.update(true).alarm == Kroney::Alarm::Alternate && k.alertVisible(),"Alternate raw alarm flag differs");
    for (float invalid : {0.f,-1.f,std::numeric_limits<float>::infinity(),std::numeric_limits<float>::quiet_NaN()}) {
        const auto duration = k.duration(); bool rejected = false;
        try { k.setDuration(invalid); } catch (const std::invalid_argument&) { rejected = true; }
        expect(rejected && k.duration() == duration,"Invalid duration changed clock");
    }
}
}
int main()
{
    try { animationAndGates(); countdownAndEvents(); overrides(); std::cout << "Kroney flip, pre-shot pose, countdown, loss, alarms and Tutorial duration passed\n"; return 0; }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
