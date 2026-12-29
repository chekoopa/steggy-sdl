#include "endless_descent.h"
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
void expect(bool v, const char* message) { if (!v) { throw std::runtime_error(message); } }
using Change = EndlessDescent::Change;
void cooldown(EndlessDescent& descent)
{
    expect(descent.cooldown() == 100,"Rate adjustment did not start native cooldown");
    const auto rate = descent.rate();
    for (int tick = 0; tick < 100; ++tick) {
        expect(descent.update(1000,0) == Change::None && descent.rate() == rate,"Cooldown performed rate adjustment early");
    }
    expect(descent.cooldown() == 0,"Cooldown did not reach zero on the 100th update");
}
void thresholds()
{
    EndlessDescent descent;
    expect(descent.rate() == 0.04f && descent.cooldown() == 0,"Native initial state changed");
    expect(descent.update(-200,300) == Change::None && descent.cooldown() == 0,"Lower equality adjusted rate");
    expect(descent.update(-100,300) == Change::None,"Upper equality adjusted rate");
    expect(descent.update(-99.25f,300) == Change::None,"Bottom was rounded instead of truncated at upper edge");
    expect(descent.update(-201,300) == Change::Faster,"Cached bottom and grid Y were not combined");
    expect(descent.rate() == float(double(0.04f)*1.25),"First adaptive increase used wrong float arithmetic");
    cooldown(descent);
    expect(descent.update(201,0) == Change::Slower && descent.rate() == 0.04f,"Rate minimum or strict upper threshold changed");
    cooldown(descent);
    const auto pausedRate = descent.rate();
    // The host implements pause by omitting Update; getters are passive.
    expect(descent.rate() == pausedRate && descent.cooldown() == 0,"Observing paused descent changed state");
}
void overrides()
{
    EndlessDescent descent;
    descent.setRate(0);
    expect(descent.update(99,0) == Change::Faster && descent.rate() == 0,"Tutorial zero rate gained an unsolicited minimum");
    cooldown(descent);
    expect(descent.update(201,0) == Change::Slower && descent.rate() == 0.04f,"Zero rate did not use native minimum on slowdown");
    cooldown(descent);
    descent.setRate(0.49f);
    expect(descent.update(99,0) == Change::Faster && descent.rate() == 0.5f,"Adaptive rate maximum changed");
    cooldown(descent);
    expect(descent.update(201,0) == Change::Slower && descent.rate() == 0.25f,"Slowdown did not halve rate");
    const auto count = descent.cooldown();
    descent.setRate(0);
    expect(descent.cooldown() == count && descent.rate() == 0,"Literal override reset cooldown");
    expect(descent.update(201,0) == Change::None && descent.rate() == 0,"Cooldown failed after Tutorial override");
    EndlessDescent fraction;
    fraction.setRate(std::nextafter(0.3f,1.f));
    const auto input = fraction.rate();
    fraction.update(99,0);
    expect(fraction.rate() == float(double(input)*1.25),"Fractional native float update changed precision");
}
void invalid()
{
    EndlessDescent descent;
    for (float value : {-1.f,std::numeric_limits<float>::infinity(),std::numeric_limits<float>::quiet_NaN()}) {
        bool rejected = false; try { descent.setRate(value); } catch (const std::invalid_argument&) { rejected = true; }
        expect(rejected && descent.rate() == 0.04f,"Invalid rate accepted or partially changed state");
        rejected = false; try { descent.update(value == -1 ? std::numeric_limits<float>::max() : value,0); }
        catch (const std::invalid_argument&) { rejected = true; }
        expect(rejected && descent.cooldown() == 0,"Invalid bottom accepted or consumed a tick");
    }
}
}
int main()
{
    try { thresholds(); overrides(); invalid(); std::cout << "Endless descent thresholds, cooldown, literal overrides and float arithmetic passed\n"; return 0; }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
