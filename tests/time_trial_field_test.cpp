#include "time_trial_field.h"
#include "time_trial_motion.h"
#include <iostream>
#include <stdexcept>

namespace {
void expect(bool value,const char* message) { if(!value) { throw std::runtime_error(message); } }
void fields()
{
    constexpr int rows[]={60,30,15};constexpr unsigned colors[]={5,7,9};
    for(int difficulty=1;difficulty<=3;++difficulty) {
        unsigned draws=0;
        const auto field=makeTimeTrialField(difficulty,[&] { ++draws;return 0u; },difficulty==2);
        const unsigned count=unsigned(rows[difficulty-1]*12);
        expect(field.width==416 && field.center==250 && field.rows==rows[difficulty-1] &&
            field.grid.eggTypeLimit()==colors[difficulty-1],"Time Trial difficulty configuration differs");
        expect(field.grid.lastRow==float(field.rows-1) && field.grid.originY==float(-field.rows*33-16) &&
            field.initialTargetY==-field.rows*33,"Time Trial entry geometry differs");
        expect(field.grid.serializedTail[23]==0 && field.grid.serializedTail[28]==1 &&
            field.hatchPeriodTicks==(difficulty==2 ? 5000000u : 200u),"Time Trial ceiling/baby flags differ");
        for(int col=0;col<15;++col) { for(int row=0;row<100;++row) {
            expect(field.grid.cell(col,row)==unsigned(col<12 && row<field.rows),"Finite Time Trial field generated an extra cell or missed an egg");
        } }
        // A matching neighbor is eligible only while it has no dynamite.
        // Constant colors give six attachments on even rows, eleven on odd.
        const auto attachments=unsigned((field.rows+1)/2*6+field.rows/2*11);
        expect(draws==count+attachments && field.dynamites.count()==attachments,"Time Trial generation reordered SetCell attachment draws");
    }
    bool rejected=false;try { makeTimeTrialField(0,[] { return 0u; }); }catch(const std::invalid_argument&) { rejected=true; }
    expect(rejected,"Invalid Time Trial difficulty was accepted");
}
void movement()
{
    StompedGrid grid;grid.originY=-1006;TimeTrialMotion motion(-990);
    motion.updateEntrance(grid);expect(grid.originY>-1006 && grid.originY<-1005 && !motion.ready(),"Time Trial common entrance changed");
    for(unsigned tick=0;tick<200 && !motion.ready();++tick) { motion.updateEntrance(grid);motion.updatePlaying(grid,-100); }
    expect(motion.ready(),"Time Trial entrance never reached the integer target");
    grid.originY=30;motion.updatePlaying(grid,250);expect(grid.originY==31,"Time Trial <=30 boundary changed");
    motion.updatePlaying(grid,250);expect(grid.originY==31,"Time Trial natural downward drift exceeded31");
    grid.originY=0.25f;motion.updatePlaying(grid,252);expect(grid.originY==1.25f && motion.entryTarget()==1,"Native zero-rounded bottom correction did not update entry target");
    grid.originY=0.25f;motion.updatePlaying(grid,259);expect(grid.originY==-1.75f && motion.entryTarget()==-1,"Native bottom correction lost integer division or truncation");
    grid.originY=10;motion.updatePlaying(grid,400);expect(grid.originY==-39,"Time Trial corrected using a re-sampled bottom");
    grid.lastRow=5;grid.originY=99;motion.updatePlaying(grid,500);expect(grid.lastRow==5 && grid.originY==16,"Time Trial inserted rows or entered a loss transition");
}
class Probe : public EggRandomSource {
public:
    unsigned candidate=0,fallbackCandidate=2,draws=0;
    unsigned range(unsigned bound) override { ++draws;return bound==20 ? candidate : fallbackCandidate; }
    std::uint32_t fallback() override { throw std::runtime_error("Time Trial selector consumed the app MT"); }
};
void selector()
{
    StompedGrid grid;grid.lastRow=14;grid.setEggTypeLimit(9);grid.cells[1414]=19;Probe random;random.candidate=19;
    expect(selectBottomGridEggColor(grid,random,true)==19 && random.draws==1,"Time Trial selector excluded native special colors/all-column scan");
    random.draws=0;expect(selectBottomGridEggColor(grid,random)==3 && random.draws==52,"Prepared Stomped selector changed while sharing its helper");
    grid.cells[1414]=0;grid.cells[7]=19;random.draws=0;
    expect(selectBottomGridEggColor(grid,random,true)==3 && random.draws==52,"Time Trial selector searched above its bottom seven rows");
    grid.cells[8]=19;random.draws=0;expect(selectBottomGridEggColor(grid,random,true)==19 && random.draws==1,"Time Trial selector omitted its seventh row");
}
}
int main()
{
    try { fields();movement();selector();std::cout<<"Time Trial finite field, interleaved MT, ceiling, bottom correction and seven-row selector passed\n";return 0; }
    catch(const std::exception& e) { std::cerr<<e.what()<<'\n';return 1; }
}
