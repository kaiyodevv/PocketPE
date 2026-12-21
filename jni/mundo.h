// Mundo simplificado: so o que o gerador original precisa (etapa 5)
#ifndef MUNDO_H
#define MUNDO_H
#include <new>
#include <stdlib.h>
#include <string.h>
#include <math.h>

enum { BLOCK_AIR = 0,
       BLOCK_STONE = 1, BLOCK_GRASS = 2, BLOCK_DIRT = 3, BLOCK_COBBLESTONE = 4,
       BLOCK_PLANKS = 5, BLOCK_SAPLING = 6, BLOCK_BEDROCK = 7,

       BLOCK_WATER = 8, BLOCK_CALM_WATER = 9, BLOCK_LAVA = 10, BLOCK_CALM_LAVA = 11,
       BLOCK_SAND = 12, BLOCK_GRAVEL = 13,
       BLOCK_ORE_GOLD = 14, BLOCK_ORE_IRON = 15, BLOCK_ORE_COAL = 16,

       BLOCK_LOG = 17, BLOCK_LEAVES = 18,

       BLOCK_SPONGE = 19,
       BLOCK_GLASS = 20, BLOCK_ORE_LAPIS = 21, BLOCK_LAPIS_BLOCK = 22,
       BLOCK_SANDSTONE = 24,
       BLOCK_BED = 26,

       BLOCK_GOLDEN_RAIL = 27,

       BLOCK_COBWEB = 30,

       BLOCK_TALLGRASS = 31,

       BLOCK_WOOL = 35,

       BLOCK_FLOWER = 37, BLOCK_ROSE = 38, BLOCK_MUSHROOM_BROWN = 39, BLOCK_MUSHROOM_RED = 40,
       BLOCK_GOLD_BLOCK = 41, BLOCK_IRON_BLOCK = 42,

       BLOCK_DOUBLE_SLAB = 43, BLOCK_SLAB = 44,
       BLOCK_BRICKS = 45, BLOCK_TNT = 46, BLOCK_BOOKSHELF = 47,
       BLOCK_MOSSY_COBBLE = 48, BLOCK_OBSIDIAN = 49, BLOCK_TORCH = 50,
       BLOCK_FIRE = 51,
       BLOCK_STAIRS_PLANKS = 53, BLOCK_CHEST = 54,
       BLOCK_ORE_DIAMOND = 56,
       BLOCK_DIAMOND_BLOCK = 57, BLOCK_CRAFTING_TABLE = 58,
       BLOCK_WHEAT = 59, BLOCK_FARMLAND = 60,

       BLOCK_FURNACE = 61, BLOCK_FURNACE_LIT = 62,

       BLOCK_SIGN = 63,
       BLOCK_DOOR_WOOD = 64, BLOCK_LADDER = 65,

       BLOCK_RAIL = 66,
       BLOCK_STAIRS_COBBLESTONE = 67, BLOCK_WALL_SIGN = 68, BLOCK_DOOR_IRON = 71,
       BLOCK_ORE_REDSTONE = 73, BLOCK_ORE_REDSTONE_LIT = 74,
       BLOCK_TOPSNOW = 78,
       BLOCK_ICE = 79, BLOCK_SNOW_BLOCK = 80,
       BLOCK_CACTUS = 81,
       BLOCK_CLAY = 82,
       BLOCK_REEDS = 83,
       BLOCK_FENCE = 85, BLOCK_NETHERRACK = 87, BLOCK_GLOWSTONE = 89,
       BLOCK_CAKE = 92,

       BLOCK_INVISIBLE_BEDROCK = 95,
       BLOCK_TRAPDOOR = 96,
       BLOCK_STONE_BRICKS = 98,

       BLOCK_IRON_BARS = 101,
       BLOCK_GLASS_PANE = 102, BLOCK_MELON = 103, BLOCK_MELON_STEM = 105,

       BLOCK_PUMPKIN = 86, BLOCK_PUMPKIN_LIT = 91,

       BLOCK_PUMPKIN_STEM = 104,
       BLOCK_FENCE_GATE = 107, BLOCK_STAIRS_BRICK = 108, BLOCK_STAIRS_STONE_BRICK = 109,
       BLOCK_NETHER_BRICK = 112, BLOCK_STAIRS_NETHER_BRICK = 114,
       BLOCK_STAIRS_SANDSTONE = 128,

       BLOCK_HAY_BLOCK = 170,

       BLOCK_CARPET = 171,

       BLOCK_COAL_BLOCK = 173,

       BLOCK_BEETROOT = 244,

       BLOCK_STAIRS_SPRUCE = 134, BLOCK_STAIRS_BIRCH = 135, BLOCK_STAIRS_JUNGLE = 136,

       BLOCK_COBBLE_WALL = 139,

       BLOCK_CARROTS = 141, BLOCK_POTATOES = 142,
       BLOCK_QUARTZ_BLOCK = 155,
       BLOCK_STAIRS_QUARTZ = 156,

       BLOCK_WOOD_SLAB_DOUBLE = 157, BLOCK_WOOD_SLAB = 158,

       BLOCK_STONECUTTER = 245, BLOCK_GLOWING_OBSIDIAN = 246, BLOCK_NETHER_REACTOR = 247,

       BLOCK_UPDATE1 = 248, BLOCK_UPDATE2 = 249 };

enum { TG_DEAD_SHRUB = 0, TG_TALL_GRASS = 1, TG_FERN = 2 };
enum { LOG_OAK = 0, LOG_SPRUCE = 1, LOG_BIRCH = 2, LOG_JUNGLE = 3 };
enum { LEAF_OAK = 0, LEAF_SPRUCE = 1, LEAF_BIRCH = 2, LEAF_JUNGLE = 3 };

static inline bool isWaterId(unsigned char id) { return id == BLOCK_WATER || id == BLOCK_CALM_WATER; }
static inline bool isLavaId(unsigned char id)  { return id == BLOCK_LAVA || id == BLOCK_CALM_LAVA; }
static inline bool isLiquidId(unsigned char id){ return isWaterId(id) || isLavaId(id); }
static inline bool isLeaf(unsigned char id)    { return id == BLOCK_LEAVES; }

#define CHUNKS 16
#define WORLD_W (CHUNKS * 16)
#define WORLD_D (CHUNKS * 16)
#define WORLD_H 128

struct World {
    unsigned char blocos[WORLD_W][WORLD_D][WORLD_H];
};

static inline bool worldReady(const World*, int x, int z) {
    return x >= 0 && z >= 0 && x < WORLD_W && z < WORLD_D;
}
static inline unsigned char worldBlock(const World* w, int x, int y, int z) {
    if (y < 0 || y >= WORLD_H || !worldReady(w, x, z)) return BLOCK_AIR;
    return w->blocos[x][z][y];
}
static inline void blockPut(World* w, int x, int y, int z, unsigned char id) {
    if (y >= 0 && y < WORLD_H && worldReady(w, x, z)) w->blocos[x][z][y] = id;
}
static inline void blockColumnGet(const World* w, int x, int z, unsigned char* out) {
    if (worldReady(w, x, z)) memcpy(out, w->blocos[x][z], WORLD_H);
    else memset(out, 0, WORLD_H);
}
static inline void blockColumnPut(World* w, int x, int z, const unsigned char* in) {
    if (worldReady(w, x, z)) memcpy(w->blocos[x][z], in, WORLD_H);
}
static inline void worldSetBlockAndData(World* w, int x, int y, int z, unsigned char id, unsigned char) {
    blockPut(w, x, y, z, id);
}
static inline void worldScheduleTick(World*, int, int, int, unsigned char, int) {}
static inline bool worldCanSeeSky(const World* w, int x, int y, int z) {
    for (; y < WORLD_H; y++) if (worldBlock(w, x, y, z) != BLOCK_AIR) return false;
    return true;
}
static inline int lightRawAt(const World* w, int x, int y, int z) {
    return worldCanSeeSky(w, x, y, z) ? 15 : 0;
}
static inline bool worldFitsInWindow(const World*) { return true; }
#define WORLD_SIZE_CHUNKS CHUNKS
#define WORLD_CHUNKS_X CHUNKS

struct LevelSource {
    bool floatingIslands() const { return false; }
    bool genFeatureAllowed(int) const { return true; }
};
static inline LevelSource& activeLevelSource() { static LevelSource s; return s; }
static inline void worldGetChunk(World*, int, int) {}
static int g_terrainProgress = 0;
static inline void sceKernelDelayThread(int) {}

#endif
