#include "fossil_egg_queue.h"
#include <iostream>
#include <stdexcept>
#include <vector>

namespace {
void expect(bool v, const char* message) { if (!v) { throw std::runtime_error(message); } }
struct Script : EggRandomSource {
    std::vector<std::pair<unsigned,unsigned>> values;
    std::size_t position = 0;
    explicit Script(std::vector<std::pair<unsigned,unsigned>> v) : values(std::move(v)) {}
    unsigned range(unsigned bound) override {
        expect(position < values.size() && values[position].first == bound,"Fossil queue changed RNG draw order/bound");
        return values[position++].second;
    }
    std::uint32_t fallback() override { throw std::runtime_error("Unexpected Fossil MT fallback"); }
    void done() const { expect(position == values.size(),"Fossil queue skipped an expected RNG draw"); }
};
StompedGrid grid()
{
    StompedGrid g; g.setEggTypeLimit(4); g.lastRow = 0;
    g.cells[0] = 1; g.cells[100] = 2; g.cells[200] = 15; return g;
}
void initialAndSpecial()
{
    auto g = grid(); FossilEggQueue q(1); Script r({{20,1},{20,2}});
    const auto loaded = q.initialCharge(g,r,0);
    expect(loaded.type == 1 && loaded.bonus == 0 && q.pendingBonus() == 1,"Initial type-only charge discarded the pending native bonus");
    const auto following = q.next(g,r,0); r.done();
    expect(following.type == 2 && following.bonus == 1 && q.pendingBonus() == 0,"Initial bonus did not survive for a later charge");
    FossilEggQueue special(20); Script s({{20,15},{20,1},{6,2}});
    const auto deferred = special.next(g,s,341);
    expect(deferred.type == 15 && deferred.bonus == 0 && special.pendingBonus() == 20,"Special type consumed a pending reward");
    const auto ordinary = special.next(g,s,0); s.done();
    expect(ordinary.bonus == 1 && special.pendingBonus() == 0,"Deferred reward did not reach an eligible charge");
    FossilEggQueue literal(17); Script l({{20,1}});
    expect(literal.next(g,l,0).bonus == 17 && literal.pendingBonus() == 0,"Queue invented a native restriction on direct pending15..19"); l.done();
}
void rewards()
{
    const auto g = grid();
    struct Case { int bottom; std::vector<std::pair<unsigned,unsigned>> draws; unsigned bonus; };
    for (const auto& test : std::vector<Case>{
        {280,{{20,1},{6,2}},1},
        {281,{{20,1},{3,0}},5},
        {341,{{20,1},{3,1}},5},
        {340,{{20,1},{3,1},{6,1},{3,2}},10},
        {280,{{20,1},{6,0},{3,0}},8}}) {
        FossilEggQueue queue(0); queue.reward(); queue.reward(); Script random(test.draws);
        const auto egg = queue.next(g,random,test.bottom); random.done();
        expect(egg.bonus == test.bonus && queue.pendingBonus() == 0,"Fossil reward threshold/family/coalescing changed");
    }
    FossilEggQueue pending(20); Script random({{20,1},{3,1},{6,0},{3,1}});
    const auto first = pending.initialCharge(g,random,300); random.done();
    expect(first.bonus == 0 && pending.pendingBonus() == 20,"Temporary initial reward did not consume its normal draws and restore request20");
}
void sharedSelection()
{
    const auto g = grid(); FossilEggQueue queue(0); queue.fired(1);
    Script r({{20,1},{20,2}}); const auto egg = queue.next(g,r,0); r.done();
    expect(egg.type == 2,"Fossil selector did not exclude the actual fired color");
    auto empty = g; empty.cells.fill(0); EggRandom random(123,456), reference = random;
    int excluded = -1;
    const auto expected = selectGridEggColor(empty,reference,excluded,-1);
    FossilEggQueue plain(0); const auto fallback = plain.next(empty,random,0);
    expect(fallback.type == expected && random.range(20) == reference.range(20) && random.fallback() == reference.fallback(),
        "Fossil next charge diverged from common grid selector or changed its streams");
}
}
int main()
{
    try { initialAndSpecial(); rewards(); sharedSelection(); std::cout << "Fossil common selection, type-only initial charge, pending rewards and RNG ordering passed\n"; return 0; }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
