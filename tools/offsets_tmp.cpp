#include <cstdio>
#include <cstddef>
#include "game.h"
int main() {
    printf("sizeofGO=%zu Spr=%zu Ev=%zu Bou=%zu Wat=%zu Can=%zu Tramp=%zu Egg=%zu En=%zu Geo=%zu\n",
           sizeof(GameObject), sizeof(SpriteObject), sizeof(EventObject), sizeof(BounceObject),
           sizeof(WaterObject), sizeof(CannonObject), sizeof(TrampolineObject), sizeof(EggObject),
           sizeof(EnemyObject), sizeof(GeometryObject));
    printf("Spr imageIDs=%zu x=%zu y=%zu act=%zu cnt=%zu\n",
           offsetof(SpriteObject, imageIDs), offsetof(SpriteObject, xCoords),
           offsetof(SpriteObject, yCoords), offsetof(SpriteObject, actionImageIDs),
           offsetof(SpriteObject, componentCount));
    return 0;
}
