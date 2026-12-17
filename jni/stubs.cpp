// Funcao do projeto de PSP usada pelo gerador (simplificada)
#include "mundo.h"
#include "world/level/tile/tile_behavior.h"

bool bushMayPlaceOn(World* w, unsigned char id, int data, int x, int y, int z) {
    unsigned char below = worldBlock(w, x, y - 1, z);
    if (id == BLOCK_TALLGRASS) {
        if (data == TG_DEAD_SHRUB) return below == BLOCK_SAND;
        return below == BLOCK_GRASS || below == BLOCK_DIRT;
    }
    return below == BLOCK_GRASS || below == BLOCK_DIRT;
}
