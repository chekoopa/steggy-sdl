#include "aim_guide.h"

#include <algorithm>
#include <iostream>
#include <stdexcept>

namespace {
void expect(bool value, const char* message) { if (!value) { throw std::runtime_error(message); } }
void testClock()
{
    AimGuide guide;
    expect(!guide.extended(0) && guide.red() == 255 && !guide.cyan(),"Default guide is not red and unextended");
    for (unsigned i = 1; i <= 700; ++i) {
        guide.update(true);
        expect(guide.extension() == -int(std::min(i,600u)) && guide.red() == 255-std::min(i,255u) &&
            guide.cyan() == std::min(i,255u),"Extension or red/cyan saturation differs from 0x402C10");
    }
    expect(guide.extended(420) && !guide.extended(421),"Extended guide's pointer gate differs");
    guide.recordEnd(100,300); // On release, clamp the old length to the last drawn endpoint.
    guide.update(false);
    expect(guide.extension() == -199 && guide.red() == 1 && guide.cyan() == 254,"Retraction ignored the last preview endpoint");
    for (unsigned i = 0; i < 254; ++i) { guide.update(false); }
    expect(!guide.extension() && guide.red() == 255 && !guide.cyan(),"Guide did not return to its red default");
    guide.update(true); guide.recordEnd(100,0); guide.update(false);
    expect(guide.extension() == 99,"Positive terminal offset did not clamp the retracting guide before approaching zero");
    guide.update(false);
    expect(guide.extension() == 99,"The source's draw-dependent positive clamp was replaced with unconditional retraction");
}
void testPolygons()
{
    const auto arrow = AimGuide::shortArrow(250,0,250,100);
    expect(arrow.size() == 7 && arrow[0].x == 262 && arrow[0].y == 452 &&
        arrow[3].x == 250 && arrow[3].y == 90,"Short arrow anchors or seven-point head differ");
    expect(AimGuide::shortArrow(250,0,250,423).empty() &&
        AimGuide::shortArrow(250,0,250,422).size() == 7,"Short arrow did not use the separate 422 boundary");
    EggAimTrace trace; trace.points = {{250,432},{250,100}}; trace.endY = 75;
    const auto polygon = AimGuide::reflectedStrip(trace);
    expect(polygon.size() == 7 && polygon[0].x == 265 && polygon[0].y == 442 &&
        polygon[3].x == 250 && polygon[3].y == 95,"Strip width, start extension, end trim or cap differs");
    trace.endY = 382;
    expect(AimGuide::reflectedStrip(trace).empty(),"Strip rendered inside the sling's 50-pixel exclusion");
    trace.endY = 75; trace.points = {{250,120},{250,100}};
    expect(AimGuide::reflectedStrip(trace).empty(),"Native short-segment filter was omitted");
}
void testTrace()
{
    StompedGrid grid; grid.originY = 25; grid.lastRow = 0; grid.cells[400] = 18;
    grid.setEggTypeLimit(5);
    const auto source = grid;
    for (const int angle : {0,60,300,88,272}) {
        const auto egg = EggFlight::launch(250,angle,1);
        const auto trace = egg.traceAim(grid,306,250,-800);
        const auto prediction = egg.predictLanding(grid,306);
        expect(trace.landing && prediction && trace.landing->column == prediction->column &&
            trace.landing->row == prediction->row,"Reflected guide's collision differs from the original prediction path");
        expect(trace.points.size()%2 == 0 && trace.points[0].x == 250 && trace.points[0].y == 432,
            "Reflection trace did not retain paired points and the sling anchor");
        if (angle != 0) { expect(trace.points.size() > 2,"Angled trace omitted its wall turns"); }
        const auto polygon = AimGuide::reflectedStrip(trace);
        expect(polygon.size() >= 7,"Reflected outline lost the light strip");
        for (const auto p : polygon) { expect(std::abs(p.x) < 25000 && std::abs(p.y) < 25000,"Miter produced invalid geometry"); }
    }
    const auto partial = EggFlight::launch(250,0,1).traceAim(grid,306,250,300);
    expect(!partial.landing && partial.endY < 300 && partial.endY > 298,"Growing guide ignored its Y cutoff or showed an early AimX");
    expect(grid.cells == source.cells && grid.originY == source.originY && grid.lastRow == source.lastRow &&
        grid.eggTypeLimit() == source.eggTypeLimit(),"Tracing altered the live grid or its random-color bounds");
}
}
int main()
{
    try { testClock(); testPolygons(); testTrace(); }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
    std::cout << "Aim arrow, reflected strip, extension/color clocks and non-mutating trace passed\n";
}
