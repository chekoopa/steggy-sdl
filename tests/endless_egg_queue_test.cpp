#include "endless_egg_queue.h"
#include <iostream>
#include <stdexcept>
#include <utility>

namespace {
void expect(bool v, const char* message) { if (!v) { throw std::runtime_error(message); } }
struct Random : EggRandomSource {
    std::vector<std::pair<unsigned,unsigned>> selections;
    std::vector<std::uint32_t> mt;
    std::size_t selected = 0, sampled = 0;
    unsigned range(unsigned bound) override {
        expect(selected < selections.size(),"Unexpected selection draw");
        const auto choice = selections[selected++];
        expect(choice.first == bound && choice.second < bound,"Selection bound/order mismatch");
        return choice.second;
    }
    std::uint32_t fallback() override { expect(sampled < mt.size(),"Unexpected MT draw"); return mt[sampled++]; }
    void done() const { expect(selected == selections.size() && sampled == mt.size(),"Native draw was skipped"); }
};
StompedGrid grid()
{
    StompedGrid g; g.setEggTypeLimit(3); g.lastRow = 9;
    g.cells[7] = 3; g.cells[108] = 0x80000101u; g.cells[209] = 2;
    return g;
}
void colors()
{
    auto g = grid(); EndlessEggQueue q; q.fired(3);
    Random low; low.selections = {{3,2}};
    expect(q.next(g,low,367).type == 3 && q.excludedType() == 3,"Low field did not use unrestricted initial color"); low.done();
    Random edge; edge.selections = {{3,1},{20,3},{20,2}}; edge.mt = {0};
    expect(q.next(g,edge,368).type == 2,"Last-two-row color filtering changed"); edge.done();
    Random bypass; bypass.selections = {{3,2}}; bypass.mt = {1};
    expect(q.next(g,bypass,368).type == 3,"MT modulo-three bypass applied the exclusion"); bypass.done();
    g.setEggTypeLimit(6); Random difficult; difficult.selections = {{6,5},{20,1}}; difficult.mt = {2};
    expect(q.next(g,difficult,320).type == 1,"Palette-dependent selection threshold changed"); difficult.done();
    Random ordinary; ordinary.selections = {{6,5}};
    expect(q.next(g,ordinary,319).type == 6,"Strict difficulty threshold changed"); ordinary.done();
}
void exhausted()
{
    auto g = grid(); g.cells.fill(0); g.cells[9] = 18;
    Random absent; absent.selections = {{3,0}}; absent.mt = {0};
    for (unsigned i = 0; i < 51; ++i) { absent.selections.push_back({20,0}); }
    absent.selections.push_back({3,1});
    EndlessEggQueue q;
    expect(q.next(g,absent,400).type == 2,"Empty palette did not use a fresh unrestricted selection"); absent.done();
    g.cells[9] = 2; q.fired(2);
    Random excluded; excluded.selections = {{3,0}}; excluded.mt = {0};
    for (unsigned i = 0; i < 52; ++i) { excluded.selections.push_back({20,2}); }
    excluded.selections.push_back({3,0});
    expect(q.next(g,excluded,400).type == 1 && q.excludedType() == -1,"Excluded-color exhaustion changed retry count"); excluded.done();
    q.fired(1); Random last; last.selections = {{3,0}}; last.mt = {0};
    for (unsigned i = 0; i < 50; ++i) { last.selections.push_back({20,0}); }
    last.selections.push_back({20,2}); last.selections.push_back({3,2});
    expect(q.next(g,last,400).type == 3 && q.excludedType() == -1,"Nonzero 51st candidate was accepted or caused a 52nd probe"); last.done();
}
void bonuses()
{
    auto g = grid();
    for (unsigned which = 0; which < 3; ++which) {
        EndlessEggQueue q; q.reward(); q.reward(); Random r;
        r.selections = {{3,0},{5,2},{3,which}};
        constexpr unsigned expected[] = {1,6,7};
        expect(q.next(g,r,280).bonus == expected[which] && q.pendingBonus() == 0,"Special Endless reward or coalescing changed"); r.done();
    }
    for (unsigned offset : {0u,1u}) { for (unsigned value = 0; value < 3; ++value) {
        EndlessEggQueue q(20); Random r; r.selections = {{3,0},{5,0},{3,value},{2,offset}};
        expect(q.next(g,r,280).bonus == value+2+(offset == 0 ? 6 : 0),"Ordinary Endless reward family changed"); r.done();
    } }
    EndlessEggQueue q(20); Random danger; danger.selections = {{3,0},{3,0}};
    expect(q.next(g,danger,281).bonus == 5,"Early Raise chance changed"); danger.done();
    q.reward(); Random forced; forced.selections = {{3,0},{3,1}};
    expect(q.next(g,forced,341).bonus == 5,"High-field forced Raise consumed extra RNG"); forced.done();
    q.reward(); Random boundary; boundary.selections = {{3,0},{3,1},{5,0},{3,1},{2,0}};
    expect(q.next(g,boundary,340).bonus == 9,"Raise boundary stopped being strict"); boundary.done();
    g.setEggTypeLimit(20); EndlessEggQueue direct(1); Random special; special.selections = {{20,16}};
    const auto egg = direct.next(g,special,0);
    expect(egg.type == 17 && egg.bonus == 1 && direct.pendingBonus() == 0,"Endless retained a reward using Stomped's type gate"); special.done();
    q.reward(); q.clearReward(); expect(q.pendingBonus() == 0,"Clear reward failed");
}
void invalid()
{
    auto g = grid(); g.setEggTypeLimit(0); Random r; EndlessEggQueue q(1);
    bool rejected = false; try { q.next(g,r,0); } catch (const std::invalid_argument&) { rejected = true; }
    expect(rejected && q.pendingBonus() == 1,"Invalid grid consumed a pending reward"); r.done();
}
}
int main()
{
    try { colors(); exhausted(); bonuses(); invalid(); std::cout << "Endless charge selection, two RNG streams, retries and reward families passed\n"; return 0; }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
