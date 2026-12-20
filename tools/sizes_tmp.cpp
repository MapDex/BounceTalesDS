#include <cstdio>
#include "game.h"
int main() {
    printf("GO=%d Spr=%d Ev=%d Bou=%d Wat=%d Can=%d Tramp=%d Egg=%d En=%d Geo=%d\n",
           (int)sizeof(GameObject), (int)sizeof(SpriteObject), (int)sizeof(EventObject),
           (int)sizeof(BounceObject), (int)sizeof(WaterObject), (int)sizeof(CannonObject),
           (int)sizeof(TrampolineObject), (int)sizeof(EggObject), (int)sizeof(EnemyObject),
           (int)sizeof(GeometryObject));
    return 0;
}
