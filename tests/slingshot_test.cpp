#include "slingshot.h"

#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
void expect(bool value, const char* message)
{
    if (!value) { throw std::runtime_error(message); }
}
void testHandAndBands()
{
    SlingshotMotion sling;
    const auto hand = sling.hand(SlingshotMotion::EggPosition{250,457});
    expect(hand.x == 250 && hand.y == 507 && hand.frame == 4,"Vertical hand pose or frame differs");
    const auto bands = sling.loadedBands(250,SlingshotMotion::EggPosition{250,457});
    expect(bands.size() == 4 && bands[0].from.x == 196 && bands[0].from.y == 396 &&
        bands[0].to.x == 234 && bands[0].to.y == 457 && bands[1].from.x == 304 &&
        bands[2].to.x == 250 && bands[2].to.y == 467,"Loaded bands do not use the original anchors and contact offsets");
    const auto dropped = sling.hand(std::nullopt);
    expect(dropped.x == 250 && dropped.y == 537,"Released hand did not retain its last pose and drop thirty pixels");
    sling.setVerticalOffset(20);
    const auto changing = sling.hand(SlingshotMotion::EggPosition{250,477});
    const auto changingBands = sling.loadedBands(250,SlingshotMotion::EggPosition{250,477});
    expect(changing.y == 547 && changingBands[2].to.y == 507,
        "Swap displacement did not reach both the loaded egg and its hand contact offset");
    sling.aim(45);
    expect(sling.handFrame() == 1,"Right diagonal hand frame differs");
    sling.aim(315);
    expect(sling.handFrame() == 7,"Left diagonal hand frame differs");
    sling.aim(90); expect(sling.handFrame() == 0,"Rightmost hand frame differs");
    sling.aim(270); expect(sling.handFrame() == 8,"Leftmost hand frame differs");
}
void testReleaseAndRecoil()
{
    SlingshotMotion sling;
    sling.fire(0,-1);
    expect(sling.following() && sling.recoil().second == 20 && sling.loadedBands(250,std::nullopt).empty(),
        "Shot did not link the bands or initialize recoil");
    sling.update();
    expect(sling.recoil().second == 17,"Recoil did not decay by float(0.85)");
    expect(sling.releasedBands(250,SlingshotMotion::EggPosition{250,388}).size() == 3 && sling.following(),
        "Release tracking stopped at equality with 388");
    expect(sling.releasedBands(250,SlingshotMotion::EggPosition{250,387}).size() == 3 && !sling.following(),
        "Release must draw the crossing frame before disconnecting");
    expect(sling.releasedBands(250,SlingshotMotion::EggPosition{250,380}).empty() &&
        sling.loadedBands(250,std::nullopt).size() == 1,"Relaxed horizontal band did not replace release tracking");
    sling.fire(1,0); sling.endFlight();
    expect(!sling.following(),"Deleted projectile retained the sling link");
}
void testBrushRaster()
{
    const auto points = rasterBand({{0,0},{4,2}});
    expect(points.size() == 5 && points[1].x == 1 && points[1].y == 1 && points[2].x == 2 &&
        points[2].y == 1 && points[3].x == 3 && points[3].y == 2,"Native Bresenham tie handling differs");
    for (const SlingSegment line : {SlingSegment{{4,2},{0,0}},{{0,0},{2,4}},{{0,4},{0,0}},{{5,5},{5,5}}}) {
        const auto result = rasterBand(line);
        expect(result.front().x == line.from.x && result.front().y == line.from.y &&
            result.back().x == line.to.x && result.back().y == line.to.y,"Rubber brush omitted an endpoint");
    }
}
}
int main()
{
    try { testHandAndBands(); testReleaseAndRecoil(); testBrushRaster(); }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
    std::cout << "Sling hand frames, contact geometry, release tracking, recoil and brush raster passed\n";
}
