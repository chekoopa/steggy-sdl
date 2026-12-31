#include "fossil_round.h"
#include <iostream>
#include <stdexcept>
#include <array>
#include <cstring>

namespace {
void expect(bool v, const char* message) { if (!v) { throw std::runtime_error(message); } }
FossilField generated(FossilMode mode)
{
    unsigned draws = 0;
    auto f = generateFossilPipe(initialFossilRound(mode),[&] { return draws++; });
    expect(f.grid.lastRow == 4 && f.grid.originY == -181 && f.config.width == 288,"PIPE geometry changed");
    expect(f.grid.serializedTail[23] == 1 && f.grid.serializedTail[28] == 0,"Fossil grid flags changed");
    unsigned count = 0;
    for (int col = 0; col < 15; ++col) { for (int row = 0; row < 100; ++row) {
        const auto type = f.grid.cell(col,row)&255;
        if (type) { ++count; expect(col >= 2 && col <= 5 && row < 5,"PIPE cell escaped its centered rectangle"); }
    } }
    expect(count == 20 && draws >= 20,"PIPE lost a placement or skipped color RNG");
    return f;
}
void configsAndStreams()
{
    const auto s = generated(FossilMode::Strategic), p = generated(FossilMode::Panic);
    expect(s.grid.eggTypeLimit() == 4 && s.hatchPeriodTicks == 800 && s.config.kroneySeconds == 50 &&
        s.config.fallSpeed == 0.02f && s.config.fallSpeedUp == 0.01f,"Strategic first table changed");
    expect(p.grid.eggTypeLimit() == 3 && p.hatchPeriodTicks == 1000 && p.config.kroneySeconds == 20 &&
        p.config.fallSpeedUp == 0.04f,"Panic first table changed");
    unsigned draws = 0;
    const auto f = generateFossilPipe(initialFossilRound(FossilMode::Strategic),[&] { ++draws; return 0u; });
    // Every color draw is immediately followed by native SetCell. Identical
    // colors produce attached dynamites, whose variants share this stream.
    expect(draws > 20 && draws == 20+f.dynamites.count(),"Dynamite variants did not share the color stream");
    bool threw = false; auto unsupported = initialFossilRound(FossilMode::Strategic); unsupported.fossil = 16;
    try { generateFossilPipe(unsupported,[] { return 0u; }); } catch (const std::invalid_argument&) { threw = true; }
    expect(threw,"Out-of-range Fossil campaign index was accepted");
}
void campaignTables()
{
    std::array<unsigned,4> setups{};
    for(auto mode : {FossilMode::Strategic,FossilMode::Panic}) {
        std::uint64_t fingerprint=14695981039346656037ull;
        const auto byte=[&](unsigned b) { fingerprint=(fingerprint^b)*1099511628211ull; };
        const auto word=[&](std::uint32_t value) { for(unsigned i=0;i<4;++i) { byte((value>>(i*8))&255); } };
        for(int fossil=1;fossil<=fossilCampaignFossils;++fossil) { for(int part=1;part<=fossilPartsPerFossil;++part) {
            const auto c=fossilRound(mode,fossil,part);++setups[unsigned(c.setup)];
            for(int v:{c.fossil,c.part,c.width,int(c.colors),c.eggWidth,c.rows,int(c.pendingBonus),int(c.kroneySeconds),
                c.fragmentCell.column,c.fragmentCell.row,c.fragmentImageX,c.fragmentImageY,int(c.fragmentMask),int(c.setup),int(c.outlineRgb)}) { word(unsigned(v)); }
            for(float v:{c.fallSpeed,c.fallSpeedUp}) { std::uint32_t bits;std::memcpy(&bits,&v,4);word(bits); }
            const char* resource=c.fragmentResource;do { byte(unsigned(*resource)); }while(*resource++);
            expect(c.fossil==fossil && c.part==part && c.fragmentMask==(1u<<unsigned(part-1)),"Campaign table index or selected image channel changed");
            expect(c.width>=256 && c.width<=448 && c.width%16==0 && c.colors>=3 && c.colors<=10 && c.rows>=5 && c.rows<=10,
                "A decoded native campaign rule left its table bounds");
            expect(std::strstr(c.fragmentResource,"images/fossils/")==c.fragmentResource,"Campaign resource is not a fossil image");
            const unsigned outline=fossil==1?0xffc0c0u:fossil==3?0xc0ffc0u:fossil==4?0xffc0ffu:0xc0c0ffu;
            expect(c.outlineRgb==outline,"Native per-fossil outline color changed");
            unsigned draws=0;const auto field=generateFossilField(c,[&] { ++draws;return 0u; });
            unsigned cells=0;for(int col=0;col<15;++col) { for(int row=0;row<100;++row) {
                if(field.grid.cell(col,row)&255) { ++cells;expect(row<c.rows&&col<c.width/33,"Campaign generator escaped its clipped field"); }
            } }
            expect(cells>0 && draws==cells+field.dynamites.count(),"Campaign generator skipped shared dynamite draws");
            expect(field.grid.lastRow==c.rows-1 && field.grid.originY==-float(c.rows*33+16),"Campaign generation scanned or lost the native row extent");
            expect(field.hatchPeriodTicks==200u*unsigned(std::max(1,8-int(c.colors))),"High-color campaign hatch period wrapped unsigned subtraction");
            if(mode==FossilMode::Strategic) { expect(c.fallSpeed==.02f&&c.fallSpeedUp==.01f,"Strategic rules lost native default fall rates"); }
        } }
        // Independent PE table/4094B0 extraction, including every numeric field.
        expect(fingerprint==(mode==FossilMode::Strategic?0xa392f17df9664697ull:0x58353c9d559f9f39ull),
            "Complete native campaign config fingerprint changed");
    }
    expect(setups[0]==48&&setups[1]==8&&setups[2]==15&&setups[3]==19,"Native SETUP table totals changed");
    const auto finalS=fossilRound(FossilMode::Strategic,15,3),finalP=fossilRound(FossilMode::Panic,15,3);
    expect(finalS.colors==9&&finalS.setup==FossilSetup::InvertedTriangle&&finalS.eggWidth==4&&finalS.kroneySeconds==200&&
        finalS.fragmentCell.column==5&&finalS.fragmentCell.row==7&&finalS.fragmentImageX==410&&finalS.fragmentImageY==201,
        "Final Strategic rule is not the native table's last entry");
    expect(finalP.colors==9&&finalP.setup==FossilSetup::Pipe&&finalP.eggWidth==6&&finalP.rows==9&&finalP.kroneySeconds==150&&
        finalP.fallSpeed==.005f&&finalP.fallSpeedUp==.0025f,"Final Panic numeric rules changed");
    bool threw=false;try { fossilRound(FossilMode::Panic,16,1); }catch(const std::invalid_argument&) { threw=true; }
    expect(threw,"Final campaign boundary wrapped to another fossil");
    for(auto p : {EggCellPosition{0,1},{1,0},{1,4}}) {
        threw=false;try { fossilRound(FossilMode::Strategic,p.column,p.row); }catch(const std::invalid_argument&) { threw=true; }
        expect(threw,"Invalid campaign cursor accepted");
    }
}
void setupOrder()
{
    auto c=initialFossilRound(FossilMode::Strategic);c.rows=4;c.eggWidth=3;c.colors=20;
    const auto check=[&](FossilSetup setup,const std::vector<std::pair<int,std::pair<int,int>>>& spans) {
        c.setup=setup;unsigned draws=0;const auto f=generateFossilField(c,[&] { return draws++; });
        std::array<unsigned,1500> expected{};unsigned cursor=0;
        for(const auto& span:spans) { const auto row=span.first;for(int col=span.second.first;col<=span.second.second;++col) {
            expected[std::size_t(col*100+row)]=cursor++%20+1;
        } }
        expect(f.grid.cells==expected&&draws==cursor,"Native generator placement order or row parity changed");
    };
    check(FossilSetup::Triangle,{{0,{3,5}},{1,{2,5}},{2,{2,6}},{3,{1,6}}});
    check(FossilSetup::InvertedTriangle,{{3,{2,4}},{2,{2,5}},{1,{1,5}},{0,{1,6}}});
    check(FossilSetup::Pipe,{{0,{3,5}},{1,{3,5}},{2,{3,5}},{3,{3,5}}});
    c.width=272;c.setup=FossilSetup::Fill;unsigned draws=0;const auto fill=generateFossilField(c,[&] { return draws++; });
    expect(draws==30 && (fill.grid.cell(7,0)&255)!=0 && fill.grid.cell(7,1)==0 && (fill.grid.cell(7,2)&255)!=0,
        "FILL lost its native odd-row 16-pixel margin");
    bool threw=false;try { generateFossilPipe(c,[] { return 0u; }); }catch(const std::invalid_argument&) { threw=true; }
    expect(threw,"PIPE compatibility function silently ran a different SETUP");
    unsigned retainedDraws=0;const auto retained=generateFossilField(c,[&] { return retainedDraws++; },9.5f);
    expect(retainedDraws==draws&&retained.grid.cells==fill.grid.cells&&retained.grid.lastRow==9.5f&&retained.grid.originY==-362.5f,
        "Generator lost inherited lastRow, scanned it down or consumed extra RNG");
    const FossilFragmentMask blank{1,1,{0}};const auto full=makeFossilRound(c,blank,[] { return 1u; },12);
    expect(full.grid.lastRow==12&&full.grid.originY==-445,"Fragment stamp discarded retained geometry");
}

void footprint()
{
    auto f = generated(FossilMode::Strategic);
    FossilFragmentMask mask{188,152,std::vector<std::uint8_t>(188*152)};
    const auto set = [&](int x, int y, unsigned alpha) { mask.alpha[std::size_t(y*mask.width+x)] = std::uint8_t(alpha); };
    set(71,112,11); set(81,112,11); set(61,112,11); set(71,127,10); // Three strict >10 samples.
    const auto original = f.grid.cell(2,4);
    placeFossilFragment(f,mask);
    expect(f.grid.cell(2,4) == original && (f.grid.cell(3,4)&255) == 50,"Three samples stamped shape, or anchor missing");
    f.grid.cells[204] = 0x1f02u; // Preserve bit8 and bonus bits during a native byte write.
    set(71,127,11);
    const auto beforeY = f.grid.originY, beforeRow = f.grid.lastRow;
    placeFossilFragment(f,mask);
    expect(f.grid.cell(2,4) == 0x1f33u,"Four samples did not stamp51 while retaining upper bits");
    expect(f.grid.originY == beforeY && f.grid.lastRow == beforeRow,"Stamp changed grid geometry");
    auto invalid = mask; invalid.alpha.pop_back(); bool threw = false;
    const auto cells = f.grid.cells;
    try { placeFossilFragment(f,invalid); } catch (const std::invalid_argument&) { threw = true; }
    expect(threw && f.grid.cells == cells,"Malformed mask mutated the grid");
}
}
int main()
{
    try { configsAndStreams(); campaignTables(); setupOrder(); footprint(); std::cout << "All Fossil campaign tables, four native SETUP streams, alpha footprint and anchor passed\n"; return 0; }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
