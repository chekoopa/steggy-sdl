#include "tutorial_scenes.h"

std::optional<TutorialStaticScene> tutorialStaticScene(unsigned state)
{
    TutorialStaticScene scene;
    const auto put = [&](int column, int row, unsigned type) { scene.cells.push_back({{column,row},type}); };
    switch (state) {
    case 14:
        put(4,0,2); put(4,1,2); put(4,2,1); put(4,3,1);
        scene.loadedType = 1;
        break;
    case 20:
    case 39:
        put(4,0,2); put(4,1,2); put(5,2,2); put(5,3,2);
        put(6,4,state == 20 ? 1 : 2); put(6,5,state == 20 ? 1 : 2);
        if (state == 20) { scene.loadedType = 2; }
        break;
    case 23:
        put(4,0,2); put(4,1,3); put(4,2,4); put(4,3,5); put(4,4,18); put(4,5,19);
        break;
    case 25:
        for (int row = 0; row <= 4; ++row) { for (int column = 3; column <= 5; ++column) { put(column,row,3); } }
        scene.loadedType = 3;
        scene.hatch = TutorialHatch{{4,3},100000000};
        break;
    default:
        return {};
    }
    return scene;
}
