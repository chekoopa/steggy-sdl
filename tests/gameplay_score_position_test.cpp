#include "common_gameplay_effects.h"
#include "stomped_score.h"
#include <iostream>
#include <stdexcept>

int main()
{
    try {
        StompedGrid grid{};
        grid.originY=-0.75f;
        const auto check=[&](ScoreAward::Kind kind,const EggResolution* resolution,
            std::optional<std::pair<int,int>> expected) {
            const ScoreAward award{kind,{0,1},10,0};
            if(gameplayScorePosition(award,resolution,grid,660,{580,190})!=expected) {
                throw std::runtime_error("Score popup projection differs");
            }
        };
        using Kind=ScoreAward::Kind;
        EggResolution resolution;
        resolution.matched={{{0,0},1},{{0,1},1}};
        // Bomb positions include surviving targets absent from matched.
        resolution.bombTargets={{0,0},{2,2}};
        check(Kind::Match,&resolution,std::pair<int,int>{-72,16});
        check(Kind::Bomb,&resolution,std::pair<int,int>{-47,32});
        check(Kind::Baby,nullptr,std::pair<int,int>{-48,38});
        for(const auto kind:{Kind::Point,Kind::Clear,Kind::Whirley}) {
            check(kind,nullptr,std::pair<int,int>{580,190});
        }
        for(const auto kind:{Kind::Match,Kind::Bomb}) {
            const EggResolution empty;
            check(kind,nullptr,std::nullopt);
            check(kind,&empty,std::nullopt);
        }
        std::cout << "Gameplay score positions passed\n";
        return 0;
    } catch(const std::exception& error) {
        std::cerr << error.what() << '\n';return 1;
    }
}
