// Etapa 9: menus no estilo do Minecraft PE (versao PSP): titulo, mundos, criar mundo, opcoes e pausa.
// Controles no estilo do Minecraft PE (setas, barra de blocos, menu de blocos).
// Setas: andar. Botao do meio: pular. Arraste na tela: olhar.
// Toque rapido: colocar bloco. Segurar: quebrar bloco.
#include <EGL/egl.h>
#include <GLES/gl.h>
#include <android_native_app_glue.h>
#include <android/asset_manager.h>
#include <android/input.h>
#include <android/keycodes.h>
#include <unistd.h>
#include <stdlib.h>
#include <stdio.h>
#include <time.h>
#include <math.h>
#include <vector>
#include "mundo.h"
#include "world/level/levelgen/mcpegen.h"
#include "audio.h"
#include "menus.h"

#define TILES 16
#define T_NEVE 66     // indices em terrain.png (linha*16 + coluna)
#define PI 3.14159265f

struct Vertice {
    float x, y, z, u, v;
    unsigned char cor[4];
};

static World mundo;
static bool pronto = false;
static std::vector<Vertice> malha[CHUNKS][CHUNKS];
static std::vector<Vertice> malhaAgua[CHUNKS][CHUNKS];
static std::vector<Vertice> malhaLuz[CHUNKS][CHUNKS];    // faces iluminadas por tochas (somam luz) - lugares escuros
static std::vector<Vertice> malhaLuzS[CHUNKS][CHUNKS];   // idem, lugares ao ar livre (so de noite)

//=== LOGICA (sem OpenGL)
static void (*g_progresso)(float) = 0;   // chamado durante a geracao para atualizar a barra de loading
static void gerarMundo(long semente) {
    const float total = (float)(CHUNKS * CHUNKS);
    worldGenInit(semente, 0);
    int feito = 0;
    for (int x = 0; x < CHUNKS; x++)
        for (int z = 0; z < CHUNKS; z++) {
            chunkGenerateTerrain(&mundo, x, z);
            if (g_progresso) g_progresso(0.05f + 0.30f * (++feito) / total);
        }
    feito = 0;
    for (int x = 0; x < CHUNKS; x++)
        for (int z = 0; z < CHUNKS; z++) {
            for (int fase = 0; !chunkPostProcessPhase(&mundo, x, z, fase); fase++) {}
            if (g_progresso) g_progresso(0.35f + 0.45f * (++feito) / total);
        }
    worldGenFree();
}


// tocha: 50 = no chao; 201..204 = na parede (apoio em +x, -x, +z, -z)
static bool ehTocha(unsigned char id) { return id == BLOCK_TORCH || (id >= 201 && id <= 204); }

// Blocos que nao sao cubos: nao desenha, nao colide, nao da para mirar
static bool vazio(unsigned char id) {
    return ehTocha(id) || id == BLOCK_AIR || id == BLOCK_FLOWER || id == BLOCK_ROSE || id == BLOCK_TALLGRASS ||
           id == BLOCK_MUSHROOM_BROWN || id == BLOCK_MUSHROOM_RED || id == BLOCK_REEDS ||
           id == BLOCK_TOPSNOW;
}

static bool dentroXZ(int x, int z) { return x >= 0 && z >= 0 && x < WORLD_W && z < WORLD_D; }
static unsigned char bloco(int x, int y, int z) { return worldBlock(&mundo, x, y, z); }

// Fora do mundo (lados e fundo) conta como parede
static bool solido(int x, int y, int z) {
    if (!dentroXZ(x, z) || y < 0) return true;
    if (y >= WORLD_H) return false;
    unsigned char id = mundo.blocos[x][z][y];
    return !vazio(id) && !isLiquidId(id);
}


// ---- luz das tochas (espalha ate 14 blocos, paredes bloqueiam). Guardada por pedaco, so onde existe luz.
static unsigned char* g_luzC[CHUNKS][CHUNKS];
struct TochaP { unsigned char x, z, y; };
static std::vector<TochaP> g_tochas;
static std::vector<int> g_fila;
static int luzAt(int x, int y, int z) {
    if (!dentroXZ(x, z) || y < 0 || y >= WORLD_H) return 0;
    const unsigned char* c = g_luzC[x >> 4][z >> 4];
    return c ? c[((x & 15) * 16 + (z & 15)) * WORLD_H + y] : 0;
}
static void luzSet(int x, int y, int z, int v) {
    if (!dentroXZ(x, z) || y < 0 || y >= WORLD_H) return;
    unsigned char*& c = g_luzC[x >> 4][z >> 4];
    if (!c) { if (v <= 0) return; c = (unsigned char*)calloc(16 * 16 * WORLD_H, 1); if (!c) return; }
    c[((x & 15) * 16 + (z & 15)) * WORLD_H + y] = (unsigned char)v;
}
static void luzLiberar() {
    for (int a = 0; a < CHUNKS; a++) for (int b = 0; b < CHUNKS; b++) if (g_luzC[a][b]) { free(g_luzC[a][b]); g_luzC[a][b] = 0; }
    g_tochas.clear();
}
static void luzEspalhar() {   // propaga a partir das celulas da fila
    static const int D[6][3] = { {1,0,0}, {-1,0,0}, {0,1,0}, {0,-1,0}, {0,0,1}, {0,0,-1} };
    size_t h = 0;
    while (h < g_fila.size()) {
        int p = g_fila[h++];
        int x = p & 255, z = (p >> 8) & 255, y = (p >> 16) & 255;
        int l = luzAt(x, y, z);
        if (l <= 1) continue;
        for (int d = 0; d < 6; d++) {
            int nx = x + D[d][0], ny = y + D[d][1], nz = z + D[d][2];
            if (!dentroXZ(nx, nz) || ny < 0 || ny >= WORLD_H) continue;
            unsigned char nb = mundo.blocos[nx][nz][ny];
            if (!vazio(nb) && !isLiquidId(nb)) continue;   // bloco solido nao deixa a luz passar
            if (luzAt(nx, ny, nz) >= l - 1) continue;
            luzSet(nx, ny, nz, l - 1);
            g_fila.push_back(nx | (nz << 8) | (ny << 16));
        }
    }
    g_fila.clear();
}
static void luzSemente(int x, int y, int z) { luzSet(x, y, z, 14); g_fila.push_back(x | (z << 8) | (y << 16)); }
// refaz a luz num cubo de 14 blocos ao redor de (x,y,z): limpa, e espalha de novo a partir das tochas dentro dele e da borda
static void luzRegiao(int x, int y, int z) {
    const int R = 14;
    g_fila.clear();
    for (int xx = x - R - 1; xx <= x + R + 1; xx++)
        for (int zz = z - R - 1; zz <= z + R + 1; zz++) {
            if (!dentroXZ(xx, zz)) continue;
            for (int yy = y - R - 1; yy <= y + R + 1; yy++) {
                if (yy < 0 || yy >= WORLD_H) continue;
                bool dentro = abs(xx - x) <= R && abs(zz - z) <= R && abs(yy - y) <= R;
                if (dentro) luzSet(xx, yy, zz, 0);
                else if (luzAt(xx, yy, zz) > 1) g_fila.push_back(xx | (zz << 8) | (yy << 16));
            }
        }
    for (size_t i = 0; i < g_tochas.size(); i++) {
        const TochaP& t = g_tochas[i];
        if (abs(t.x - x) <= R && abs(t.z - z) <= R && abs(t.y - y) <= R) luzSemente(t.x, t.y, t.z);
    }
    luzEspalhar();
}
static void luzTudo() {   // depois de carregar um mundo: acha todas as tochas e espalha a luz
    luzLiberar();
    for (int x = 0; x < WORLD_W; x++)
        for (int z = 0; z < WORLD_D; z++) {
            const unsigned char* col = mundo.blocos[x][z];
            for (int y = 0; y < WORLD_H; y++) {
                unsigned char id = col[y];
                if (id == BLOCK_TORCH || (id >= 201 && id <= 204)) {
                    TochaP t = { (unsigned char)x, (unsigned char)z, (unsigned char)y };
                    g_tochas.push_back(t); luzSemente(x, y, z);
                }
            }
        }
    luzEspalhar();
}
static bool g_luzSujo = false;   // uma tocha foi posta ou tirada: a luz precisa ser refeita
static void tochaMais(int x, int y, int z) { g_luzSujo = true; TochaP t = { (unsigned char)x, (unsigned char)z, (unsigned char)y }; g_tochas.push_back(t); }
static void tochaMenos(int x, int y, int z) {
    g_luzSujo = true;
    for (size_t i = 0; i < g_tochas.size(); i++) if (g_tochas[i].x == x && g_tochas[i].z == z && g_tochas[i].y == y) { g_tochas.erase(g_tochas.begin() + i); return; }
}
static bool tochaPerto(int x, int y, int z) {   // ha alguma tocha a ate 14 blocos?
    for (size_t i = 0; i < g_tochas.size(); i++) {
        const TochaP& t = g_tochas[i];
        if (abs(t.x - x) <= 14 && abs(t.z - z) <= 14 && abs(t.y - y) <= 14) return true;
    }
    return false;
}

// ---- luz do ceu: debaixo da terra fica escuro. Celulas acima do primeiro bloco opaco da coluna veem o ceu (15).
// As de baixo recebem luz que entra por aberturas laterais e perde 1 por bloco. Guardado so onde precisa.
static signed char g_alt[WORLD_W][WORLD_D];   // y do primeiro bloco opaco (de cima para baixo); -1 = nenhum
static unsigned char* g_ceuC[CHUNKS][CHUNKS];
static std::vector<int> g_filaC;
static bool opaco(unsigned char id) { return !vazio(id) && !isLiquidId(id) && id != BLOCK_LEAVES && id != BLOCK_GLASS && id != BLOCK_ICE; }
static int ceuAt(int x, int y, int z) {
    if (!dentroXZ(x, z) || y >= WORLD_H) return 15;
    if (y < 0) return 0;
    if (y > g_alt[x][z]) return 15;
    const unsigned char* c = g_ceuC[x >> 4][z >> 4];
    return c ? c[((x & 15) * 16 + (z & 15)) * WORLD_H + y] : 0;
}
static void ceuSet(int x, int y, int z, int v) {
    if (!dentroXZ(x, z) || y < 0 || y >= WORLD_H) return;
    unsigned char*& c = g_ceuC[x >> 4][z >> 4];
    if (!c) { if (v <= 0) return; c = (unsigned char*)calloc(16 * 16 * WORLD_H, 1); if (!c) return; }
    c[((x & 15) * 16 + (z & 15)) * WORLD_H + y] = (unsigned char)v;
}
static void ceuAltura(int x, int z) {
    int y = WORLD_H - 1;
    while (y >= 0 && !opaco(mundo.blocos[x][z][y])) y--;
    g_alt[x][z] = (signed char)y;
}
static void ceuLiberar() {
    for (int a = 0; a < CHUNKS; a++) for (int b = 0; b < CHUNKS; b++) if (g_ceuC[a][b]) { free(g_ceuC[a][b]); g_ceuC[a][b] = 0; }
}
static void ceuEspalhar() {
    static const int D[6][3] = { {1,0,0}, {-1,0,0}, {0,1,0}, {0,-1,0}, {0,0,1}, {0,0,-1} };
    size_t h = 0;
    while (h < g_filaC.size()) {
        int p = g_filaC[h++];
        int x = p & 255, z = (p >> 8) & 255, y = (p >> 16) & 255;
        int l = ceuAt(x, y, z);
        if (l <= 1) continue;
        for (int d = 0; d < 6; d++) {
            int nx = x + D[d][0], ny = y + D[d][1], nz = z + D[d][2];
            if (!dentroXZ(nx, nz) || ny < 0 || ny >= WORLD_H) continue;
            if (ny > g_alt[nx][nz]) continue;                   // ja ve o ceu
            if (opaco(mundo.blocos[nx][nz][ny])) continue;
            if (ceuAt(nx, ny, nz) >= l - 1) continue;
            ceuSet(nx, ny, nz, l - 1);
            g_filaC.push_back(nx | (nz << 8) | (ny << 16));
        }
    }
    g_filaC.clear();
}
// celulas debaixo de um teto, coladas (de lado) numa celula que ve o ceu, recebem 14
static void ceuSementes(int x0, int x1, int z0, int z1, int ylo, int yhi) {
    static const int D[4][2] = { {1,0}, {-1,0}, {0,1}, {0,-1} };
    for (int x = x0; x <= x1; x++)
        for (int z = z0; z <= z1; z++) {
            int a = g_alt[x][z];
            for (int d = 0; d < 4; d++) {
                int nx = x + D[d][0], nz = z + D[d][1];
                if (!dentroXZ(nx, nz)) continue;
                int an = g_alt[nx][nz];
                if (a <= an) continue;
                int yt = a < yhi ? a : yhi, yb = an + 1 > ylo ? an + 1 : ylo;
                for (int y = yt; y >= yb; y--)
                    if (!opaco(mundo.blocos[x][z][y]) && ceuAt(x, y, z) < 14) { ceuSet(x, y, z, 14); g_filaC.push_back(x | (z << 8) | (y << 16)); }
            }
        }
}
static void ceuTudo() {
    ceuLiberar();
    for (int x = 0; x < WORLD_W; x++) for (int z = 0; z < WORLD_D; z++) ceuAltura(x, z);
    g_filaC.clear();
    ceuSementes(0, WORLD_W - 1, 0, WORLD_D - 1, 0, WORLD_H - 1);
    ceuEspalhar();
}
static int g_cMinX, g_cMaxX, g_cMinZ, g_cMaxZ;   // area onde a luz do ceu mudou na ultima edicao
// um bloco mudou em (x,y,z): refaz a luz do ceu ao redor. devolve true se algo mudou
static bool ceuRegiao(int x, int y, int z) {
    const int R = 15;
    int x0 = x - R < 0 ? 0 : x - R, x1 = x + R >= WORLD_W ? WORLD_W - 1 : x + R;
    int z0 = z - R < 0 ? 0 : z - R, z1 = z + R >= WORLD_D ? WORLD_D - 1 : z + R;
    int ylo = y - 2 * R < 0 ? 0 : y - 2 * R, yhi = y + R >= WORLD_H ? WORLD_H - 1 : y + R;
    int ny = yhi - ylo + 1;
    static std::vector<unsigned char> antes;
    antes.resize((size_t)(x1 - x0 + 1) * (z1 - z0 + 1) * ny);
    size_t k = 0;
    for (int xx = x0; xx <= x1; xx++) for (int zz = z0; zz <= z1; zz++) for (int yy = ylo; yy <= yhi; yy++) antes[k++] = (unsigned char)ceuAt(xx, yy, zz);
    ceuAltura(x, z);
    g_filaC.clear();
    for (int xx = x0 - 1; xx <= x1 + 1; xx++)
        for (int zz = z0 - 1; zz <= z1 + 1; zz++) {
            if (!dentroXZ(xx, zz)) continue;
            bool borda = xx < x0 || xx > x1 || zz < z0 || zz > z1;
            for (int yy = ylo - 1; yy <= yhi + 1; yy++) {
                if (yy < 0 || yy >= WORLD_H) continue;
                bool dentro = !borda && yy >= ylo && yy <= yhi;
                if (dentro) ceuSet(xx, yy, zz, 0);
                else if (yy <= g_alt[xx][zz] && ceuAt(xx, yy, zz) > 1) g_filaC.push_back(xx | (zz << 8) | (yy << 16));
            }
        }
    ceuSementes(x0, x1, z0, z1, ylo, yhi);
    ceuEspalhar();
    bool mudou = false;
    g_cMinX = WORLD_W; g_cMaxX = -1; g_cMinZ = WORLD_D; g_cMaxZ = -1;
    k = 0;
    for (int xx = x0; xx <= x1; xx++) for (int zz = z0; zz <= z1; zz++) for (int yy = ylo; yy <= yhi; yy++)
        if (antes[k++] != (unsigned char)ceuAt(xx, yy, zz)) {
            mudou = true;
            if (xx < g_cMinX) g_cMinX = xx; if (xx > g_cMaxX) g_cMaxX = xx;
            if (zz < g_cMinZ) g_cMinZ = zz; if (zz > g_cMaxZ) g_cMaxZ = zz;
        }
    return mudou;
}

// folhas: 0/1 = opacas (rapido), 2 = com buracos (bonito)
static int folhasBonitas = 0;

// Indices do terrain.png do projeto de PSP. face: 0 frente, 1 direita, 2 tras, 3 esquerda, 4 topo, 5 base
// cor: tinta multiplicada (0xAABBGGRR), como o PSP faz com grama, folhas
__attribute__((noinline)) static int textura(unsigned char id, int face, bool nevado, unsigned* cor) {
    *cor = 0xFFFFFFFFu;
    if (nevado && face == 4) return T_NEVE;
    switch (id) {
        case BLOCK_GRASS:
            if (face == 4) { *cor = 0xFF6BBD7Cu; return 0; }
            return face == 5 ? 2 : 3;
        case BLOCK_DIRT: return 2;
        case BLOCK_SAND: return 18;
        case BLOCK_SANDSTONE: return face == 4 ? 176 : face == 5 ? 208 : 192;
        case BLOCK_WATER: case BLOCK_CALM_WATER: return face >= 4 ? 205 : 206;
        case BLOCK_LAVA: case BLOCK_CALM_LAVA: return face >= 4 ? 237 : 238;
        case BLOCK_LOG: return face >= 4 ? 21 : 20;
        case BLOCK_LEAVES: *cor = 0xFF18B548u; return folhasBonitas ? 52 : 53;
        case BLOCK_GRAVEL: return 19;
        case BLOCK_CLAY: return 72;
        case BLOCK_ICE: return 67;
        case BLOCK_SNOW_BLOCK: return T_NEVE;
        case BLOCK_BEDROCK: return 17;
        case BLOCK_COBBLESTONE: return 16;
        case BLOCK_CACTUS: return face == 4 ? 69 : face == 5 ? 71 : 70;
        case BLOCK_PUMPKIN: return face >= 4 ? 102 : 118;
        case BLOCK_WOOL: return 64;
        case BLOCK_PLANKS: return 4;
        case BLOCK_CRAFTING_TABLE: return face == 4 ? 43 : face == 5 ? 4 : (face & 1) ? 59 : 60;
        case BLOCK_ORE_COAL: return 34;
        case BLOCK_ORE_IRON: return 33;
        case BLOCK_ORE_GOLD: return 32;
        case BLOCK_ORE_DIAMOND: return 50;
        case BLOCK_ORE_REDSTONE: return 51;
        case BLOCK_ORE_LAPIS: return 160;
        default: return 1;
    }
}
// plantas desenhadas como duas telas cruzadas. devolve -1 se nao for planta
__attribute__((noinline)) static int planta(unsigned char id, unsigned* cor) {
    *cor = 0xFFFFFFFFu;
    switch (id) {
        case BLOCK_TALLGRASS: *cor = 0xFF6BBD7Cu; return 39;
        case BLOCK_FLOWER: return 13;
        case BLOCK_ROSE: return 12;
        case BLOCK_MUSHROOM_BROWN: return 29;
        case BLOCK_MUSHROOM_RED: return 28;
        case BLOCK_REEDS: return 73;
        default: return -1;
    }
}

// face: 0 frente(+z), 1 direita(+x), 2 tras(-z), 3 esquerda(-x), 4 topo, 5 base
static const float CF[6][4][3] = {
    { {0,0,1}, {1,0,1}, {0,1,1}, {1,1,1} }, { {1,0,1}, {1,0,0}, {1,1,1}, {1,1,0} },
    { {1,0,0}, {0,0,0}, {1,1,0}, {0,1,0} }, { {0,0,0}, {0,0,1}, {0,1,0}, {0,1,1} },
    { {0,1,1}, {1,1,1}, {0,1,0}, {1,1,0} }, { {0,0,0}, {1,0,0}, {0,0,1}, {1,0,1} } };
// luz suave: escurece cantos encostados em outros blocos (percentual 50..100)
// tabela: {nx,ny,nz, o1x,o1y,o1z, o2x,o2y,o2z} por face/canto
static const signed char AOT[6][4][9] = {
{{0,0,1,-1,0,0,0,-1,0},{0,0,1,1,0,0,0,-1,0},{0,0,1,-1,0,0,0,1,0},{0,0,1,1,0,0,0,1,0}},
{{1,0,0,0,-1,0,0,0,1},{1,0,0,0,-1,0,0,0,-1},{1,0,0,0,1,0,0,0,1},{1,0,0,0,1,0,0,0,-1}},
{{0,0,-1,1,0,0,0,-1,0},{0,0,-1,-1,0,0,0,-1,0},{0,0,-1,1,0,0,0,1,0},{0,0,-1,-1,0,0,0,1,0}},
{{-1,0,0,0,-1,0,0,0,-1},{-1,0,0,0,-1,0,0,0,1},{-1,0,0,0,1,0,0,0,-1},{-1,0,0,0,1,0,0,0,1}},
{{0,1,0,-1,0,0,0,0,1},{0,1,0,1,0,0,0,0,1},{0,1,0,-1,0,0,0,0,-1},{0,1,0,1,0,0,0,0,-1}},
{{0,-1,0,-1,0,0,0,0,-1},{0,-1,0,1,0,0,0,0,-1},{0,-1,0,-1,0,0,0,0,1},{0,-1,0,1,0,0,0,0,1}}};
static int g_aoPct[4] = {100,100,100,100};
static int g_aoOn = 0;
static int g_cvOn = 0, g_cvV[4] = {100,100,100,100};   // brilho pela luz do ceu por canto (%)
static int g_luzOn = 0, g_luzV[4] = {0,0,0,0};   // luz de tocha por canto (0..255) para a malha de luz
__attribute__((noinline)) static int aoSolido(int x, int y, int z) {
    if (x < 0 || z < 0 || y < 0 || x >= WORLD_W || z >= WORLD_D || y >= WORLD_H) return 0;
    unsigned char id = mundo.blocos[x][z][y];
    return (!vazio(id) && !isLiquidId(id)) ? 1 : 0;
}
__attribute__((noinline)) static void aoCalcular(int x, int y, int z, int f) {
    for (int k = 0; k < 4; k++) {
        const signed char* t = AOT[f][k];
        int bx = x + t[0], by = y + t[1], bz = z + t[2];
        int s1 = aoSolido(bx + t[3], by + t[4], bz + t[5]);
        int s2 = aoSolido(bx + t[6], by + t[7], bz + t[8]);
        int cr = aoSolido(bx + t[3] + t[6], by + t[4] + t[7], bz + t[5] + t[8]);
        int n = (s1 && s2) ? 3 : (s1 + s2 + cr);
        g_aoPct[k] = 100 - n * 17;
    }
}

__attribute__((noinline)) static bool luzFace(int x, int y, int z, int f) {   // luz de tocha nos 4 cantos da face
    bool any = false;
    for (int k = 0; k < 4; k++) {
        const signed char* t = AOT[f][k];
        int bx = x + t[0], by = y + t[1], bz = z + t[2];
        int c[4][3] = { { bx, by, bz }, { bx + t[3], by + t[4], bz + t[5] }, { bx + t[6], by + t[7], bz + t[8] },
                        { bx + t[3] + t[6], by + t[4] + t[7], bz + t[5] + t[8] } };
        int soma = 0, n = 0;
        for (int i = 0; i < 4; i++) if (!aoSolido(c[i][0], c[i][1], c[i][2])) { soma += luzAt(c[i][0], c[i][1], c[i][2]); n++; }
        int v = n ? soma * 255 / (14 * n) : 0;
        v = v * v / 255;   // cai mais rapido com a distancia: so perto da tocha fica bem claro
        g_luzV[k] = v;
        if (v > 0) any = true;
    }
    return any;
}

// brilho (%) pela luz do ceu nos 4 cantos da face: 12% no escuro total ate 100% ao ar livre
__attribute__((noinline)) static void ceuFace(int x, int y, int z, int f, bool suave) {
    for (int k = 0; k < 4; k++) {
        const signed char* t = AOT[f][k];
        int bx = x + t[0], by = y + t[1], bz = z + t[2];
        int v;
        if (!suave) v = ceuAt(bx, by, bz) * 100 / 15;
        else {
            int c[4][3] = { { bx, by, bz }, { bx + t[3], by + t[4], bz + t[5] }, { bx + t[6], by + t[7], bz + t[8] },
                            { bx + t[3] + t[6], by + t[4] + t[7], bz + t[5] + t[8] } };
            int soma = 0, n = 0;
            for (int i = 0; i < 4; i++) if (!aoSolido(c[i][0], c[i][1], c[i][2])) { soma += ceuAt(c[i][0], c[i][1], c[i][2]); n++; }
            v = n ? soma * 100 / (15 * n) : 0;
        }
        g_cvV[k] = 12 + v * 88 / 100;
    }
}

__attribute__((noinline)) static void addFace(std::vector<Vertice>& m, int face, int tile, float x, float y, float z, unsigned tinta = 0xFFFFFFFFu) {
    static const float c[6][4][3] = {
        { {0,0,1}, {1,0,1}, {0,1,1}, {1,1,1} },
        { {1,0,1}, {1,0,0}, {1,1,1}, {1,1,0} },
        { {1,0,0}, {0,0,0}, {1,1,0}, {0,1,0} },
        { {0,0,0}, {0,0,1}, {0,1,0}, {0,1,1} },
        { {0,1,1}, {1,1,1}, {0,1,0}, {1,1,0} },
        { {0,0,0}, {1,0,0}, {0,0,1}, {1,0,1} } };
    static const float uv[4][2] = { {0,1}, {1,1}, {0,0}, {1,0} };
    static const int ordem[6] = { 0, 1, 2, 2, 1, 3 };
    static const int luz[6] = { 205, 155, 205, 155, 255, 120 };
    float col = (float)(tile & 15), lin = (float)(tile >> 4);
    for (int i = 0; i < 6; i++) {
        int k = ordem[i];
        Vertice p;
        p.x = x + c[face][k][0];
        p.y = y + c[face][k][1];
        p.z = z + c[face][k][2];
        p.u = (col + 0.01f + uv[k][0] * 0.98f) / TILES;
        p.v = (lin + 0.01f + uv[k][1] * 0.98f) / TILES;
        if (g_luzOn) {   // so luz quente da tocha
            int b = g_luzV[k] * luz[face] / 255;
            p.cor[0] = (unsigned char)b; p.cor[1] = (unsigned char)(b * 190 / 255); p.cor[2] = (unsigned char)(b * 110 / 255); p.cor[3] = 255;
            m.push_back(p);
            continue;
        }
        int fa = g_aoOn ? g_aoPct[k] : 100;
        if (g_cvOn) fa = fa * g_cvV[k] / 100;
        p.cor[0] = (unsigned char)(luz[face] * fa / 100 * (tinta & 255) / 255);
        p.cor[1] = (unsigned char)(luz[face] * fa / 100 * ((tinta >> 8) & 255) / 255);
        p.cor[2] = (unsigned char)(luz[face] * fa / 100 * ((tinta >> 16) & 255) / 255);
        p.cor[3] = (unsigned char)(tinta >> 24);
        m.push_back(p);
    }
}

// deslocamento da cruz (tocha na parede fica encostada)
static float g_cOffX = 0, g_cOffY = 0, g_cOffZ = 0;
// duas telas em X (cada uma visivel dos dois lados)
__attribute__((noinline)) static void addCruz(std::vector<Vertice>& m, int tile, float x, float y, float z, unsigned tinta) {
    x += g_cOffX; y += g_cOffY; z += g_cOffZ;
    static const float q[2][4][2] = { { {0,0}, {1,1}, {0,0}, {1,1} }, { {1,0}, {0,1}, {1,0}, {0,1} } };
    static const int ordem[2][6] = { { 0, 1, 2, 2, 1, 3 }, { 1, 0, 3, 3, 0, 2 } };
    float col = (float)(tile & 15), lin = (float)(tile >> 4);
    for (int p = 0; p < 2; p++)
        for (int lado = 0; lado < 2; lado++)
            for (int i = 0; i < 6; i++) {
                int k = ordem[lado][i];
                Vertice v;
                v.x = x + q[p][k][0]; v.z = z + q[p][k][1];
                v.y = y + (k >= 2 ? 1.0f : 0.0f);
                v.u = (col + 0.01f + ((k & 1) ? 0.98f : 0.0f)) / TILES;
                v.v = (lin + 0.01f + ((k >= 2) ? 0.0f : 0.98f)) / TILES;
                v.cor[0] = (unsigned char)(235 * (tinta & 255) / 255);
                v.cor[1] = (unsigned char)(235 * ((tinta >> 8) & 255) / 255);
                v.cor[2] = (unsigned char)(235 * ((tinta >> 16) & 255) / 255);
                v.cor[3] = 255;
                m.push_back(v);
            }
}

__attribute__((noinline)) static void construirChunk(int cx, int cz) {
    static const int dx[6] = { 0, 1, 0, -1, 0, 0 };
    static const int dy[6] = { 0, 0, 0, 0, 1, -1 };
    static const int dz[6] = { 1, 0, -1, 0, 0, 0 };
    std::vector<Vertice>& m = malha[cx][cz];
    std::vector<Vertice>& ma = malhaAgua[cx][cz];
    std::vector<Vertice>& ml = malhaLuz[cx][cz];
    std::vector<Vertice>& mls = malhaLuzS[cx][cz];
    m.clear(); ma.clear(); ml.clear(); mls.clear();
    bool suave = optSuave();
    bool temLuz = false;
    for (int a = cx - 1; a <= cx + 1; a++) for (int b = cz - 1; b <= cz + 1; b++) if (a >= 0 && b >= 0 && a < CHUNKS && b < CHUNKS && g_luzC[a][b]) temLuz = true;
    for (int lx = 0; lx < 16; lx++) {
        if (cx == 0 && cz == 0) diagMarca(300 + lx);
        for (int lz = 0; lz < 16; lz++) {
            int x = cx * 16 + lx, z = cz * 16 + lz;
            int topo = WORLD_H - 1;
            while (topo > 0 && mundo.blocos[x][z][topo] == BLOCK_AIR) topo--;
            for (int y = 0; y <= topo; y++) {
                unsigned char id = mundo.blocos[x][z][y];
                if (vazio(id)) {
                    if (ehTocha(id)) {
                        g_cOffX = g_cOffY = g_cOffZ = 0;
                        if (id != BLOCK_TORCH) {   // na parede: encosta no bloco de apoio, um pouco acima
                            g_cOffY = 0.12f;
                            if (id == 201) g_cOffX = 0.36f; else if (id == 202) g_cOffX = -0.36f;
                            else if (id == 203) g_cOffZ = 0.36f; else g_cOffZ = -0.36f;
                        }
                        addCruz(m, 80, (float)x, (float)y, (float)z, 0xFFFFFFFFu);
                        addCruz(ceuAt(x, y, z) >= 12 ? mls : ml, 80, (float)x, (float)y, (float)z, 0xFFFFFFFFu);
                        g_cOffX = g_cOffY = g_cOffZ = 0;
                        continue;
                    }
                    unsigned pc; int pt = planta(id, &pc);
                    if (pt >= 0) addCruz(m, pt, (float)x, (float)y, (float)z, pc);
                    continue;
                }
                bool liq = isLiquidId(id);
                bool nevado = bloco(x, y + 1, z) == BLOCK_TOPSNOW;
                for (int f = 0; f < 6; f++) {
                    int nx = x + dx[f], ny = y + dy[f], nz = z + dz[f];
                    bool vis;
                    if (!dentroXZ(nx, nz) || ny < 0) vis = false;
                    else if (ny >= WORLD_H) vis = true;
                    else {
                        unsigned char nb = mundo.blocos[nx][nz][ny];
                        vis = vazio(nb) || (!liq && isLiquidId(nb));
                    }
                    if (!vis) continue;
                    unsigned cor; int tl = textura(id, f, nevado, &cor);
                    g_aoOn = 0; g_cvOn = 0;
                    if (suave && !liq) { aoCalcular(x, y, z, f); g_aoOn = 1; }
                    if (!liq) { ceuFace(x, y, z, f, suave); g_cvOn = 1; }
                    if (temLuz && !liq && luzFace(x, y, z, f)) {
                        g_luzOn = 1;
                        addFace(ceuAt(nx, ny, nz) >= 12 ? mls : ml, f, tl, (float)x, (float)y, (float)z, 0xFFFFFFFFu);
                        g_luzOn = 0;
                    }
                    if (liq && (id == BLOCK_WATER || id == BLOCK_CALM_WATER))
                        addFace(ma, f, tl, (float)x, (float)y, (float)z, 0xB4FFFFFFu);
                    else {
                        addFace(liq ? ma : m, f, tl, (float)x, (float)y, (float)z, cor);
                        if (id == BLOCK_GRASS && f < 4 && !nevado) addFace(m, f, 38, (float)x, (float)y, (float)z, 0xFF6BBD7Cu);
                    }
                }
            }
        }
    }
    if (cx == 0 && cz == 0) diagMarca(340);
}


static int g_suaveVal = -1;   // valor de Smooth Lighting com que as malhas foram feitas
static void construirTudo() {
    int feito = 0;
    g_suaveVal = optSuave() ? 1 : 0;
    for (int cx = 0; cx < CHUNKS; cx++)
        for (int cz = 0; cz < CHUNKS; cz++) {
            diagMarca(100 + cx * CHUNKS + cz);
            construirChunk(cx, cz);
            malha[cx][cz].shrink_to_fit(); malhaAgua[cx][cz].shrink_to_fit(); malhaLuz[cx][cz].shrink_to_fit(); malhaLuzS[cx][cz].shrink_to_fit();   // devolve memoria que sobra
            diagMarca(200 + cx * CHUNKS + cz);
            if (g_progresso) g_progresso(0.80f + 0.18f * (++feito) / (float)(CHUNKS * CHUNKS));
        }
}

// Depois de mudar um bloco, refaz o pedaco dele (e o vizinho, se estiver na borda)
static bool sujo = false;   // ha alteracoes ainda nao salvas

static void editado(int x, int z, int y = -1) {
    sujo = true;
    int ax0 = x - 1, ax1 = x + 1, az0 = z - 1, az1 = z + 1;   // area (em blocos) cujos pedacos precisam ser refeitos
    if (y >= 0) {
        if (ceuRegiao(x, y, z)) {   // a luz do ceu mudou
            if (g_cMinX - 1 < ax0) ax0 = g_cMinX - 1; if (g_cMaxX + 1 > ax1) ax1 = g_cMaxX + 1;
            if (g_cMinZ - 1 < az0) az0 = g_cMinZ - 1; if (g_cMaxZ + 1 > az1) az1 = g_cMaxZ + 1;
        }
        if (g_luzSujo || tochaPerto(x, y, z)) {   // a luz das tochas mudou
            g_luzSujo = false;
            luzRegiao(x, y, z);
            if (x - 15 < ax0) ax0 = x - 15; if (x + 15 > ax1) ax1 = x + 15;
            if (z - 15 < az0) az0 = z - 15; if (z + 15 > az1) az1 = z + 15;
        }
    }
    int c0 = ax0 >> 4, c1 = ax1 >> 4, d0 = az0 >> 4, d1 = az1 >> 4;
    if (ax0 < 0) c0 = 0; if (az0 < 0) d0 = 0;
    if (c1 >= CHUNKS) c1 = CHUNKS - 1; if (d1 >= CHUNKS) d1 = CHUNKS - 1;
    for (int a = c0; a <= c1; a++) for (int b = d0; b <= d1; b++) construirChunk(a, b);
}

// --- jogador
static const float ALTURA_OLHOS = 1.62f, LARG = 0.3f, ALTURA = 1.8f;
static float pos[3];            // pes do jogador: x, y, z
static float vy = 0, yaw = 0, pitch = 0;
static bool noChao = false;
static int sel = 0;   // espaco selecionado da barra
static unsigned char barra[5] = { BLOCK_GRASS, BLOCK_DIRT, BLOCK_STONE, BLOCK_SAND, BLOCK_LOG };
#define NINV 15
static const unsigned char INV[NINV] = { BLOCK_GRASS, BLOCK_DIRT, BLOCK_STONE, BLOCK_SAND,
    BLOCK_SANDSTONE, BLOCK_GRAVEL, BLOCK_LOG, BLOCK_LEAVES, BLOCK_SNOW_BLOCK, BLOCK_ICE,
    BLOCK_CACTUS, BLOCK_ORE_COAL, BLOCK_PLANKS, BLOCK_CRAFTING_TABLE, BLOCK_TORCH };

static bool colide(float x, float y, float z) {
    int x0 = (int)floorf(x - LARG), x1 = (int)floorf(x + LARG);
    int y0 = (int)floorf(y), y1 = (int)floorf(y + ALTURA);
    int z0 = (int)floorf(z - LARG), z1 = (int)floorf(z + LARG);
    for (int xx = x0; xx <= x1; xx++)
        for (int yy = y0; yy <= y1; yy++)
            for (int zz = z0; zz <= z1; zz++)
                if (solido(xx, yy, zz)) return true;
    return false;
}

// Move em um eixo ate bater. Devolve true se bateu.
static bool moverEixo(int eixo, float d) {
    if (d == 0) return false;
    int n = (int)(fabsf(d) / 0.05f) + 1;
    float s = d / n;
    for (int i = 0; i < n; i++) {
        pos[eixo] += s;
        if (colide(pos[0], pos[1], pos[2])) {
            pos[eixo] -= s;
            float lo = 0, hi = s;
            for (int k = 0; k < 6; k++) {
                float m = (lo + hi) * 0.5f;
                pos[eixo] += m;
                bool c = colide(pos[0], pos[1], pos[2]);
                pos[eixo] -= m;
                if (c) hi = m; else lo = m;
            }
            pos[eixo] += lo;
            return true;
        }
    }
    return false;
}

static bool naAgua(float altura) {
    return isLiquidId(bloco((int)floorf(pos[0]), (int)floorf(pos[1] + altura), (int)floorf(pos[2])));
}

// --- ciclo de dia e noite (g_dia: 0..1; 0.25 = meio-dia, 0.75 = meia-noite; 1200 s por dia)
static float g_dia = 0.22f;
static float alturaSol() { return sinf(g_dia * 2.0f * PI); }
static float luzDia() {   // 1 = dia claro, 0 = noite
    float l = (alturaSol() + 0.15f) / 0.45f;
    return l < 0 ? 0.0f : (l > 1 ? 1.0f : l);
}
static void corCeu(float* c) {
    float l = luzDia(), s = alturaSol();
    static const float dia[3] = { 0.5f, 0.7f, 1.0f }, noite[3] = { 0.02f, 0.03f, 0.09f }, por[3] = { 1.0f, 0.55f, 0.3f };
    float w = 1.0f - fabsf(s) / 0.22f; if (w < 0) w = 0;
    w *= 0.55f;
    for (int i = 0; i < 3; i++) {
        float v = noite[i] + (dia[i] - noite[i]) * l;
        c[i] = v + (por[i] - v) * w;
    }
    c[3] = 1.0f;
}
static float g_bobFase = 0, g_bobAmt = 0;   // balanco da camera ao andar (View Bobbing)
static float g_jwp = 0, g_jws = 0;            // animacao das pernas do personagem (terceira pessoa)
static int g_tp = 0;                          // 0 primeira pessoa, 1 camera atras, 2 camera na frente
// jx: direita(+) / esquerda(-); jy: frente(+) / tras(-); valores de -1 a 1
static void fisica(float dt, float jx, float jy, bool pula) {
    if (colide(pos[0], pos[1], pos[2])) pos[1] += 0.1f;   // preso dentro de um bloco: sobe
    bool agua = naAgua(0.4f);
    float vel = agua ? 2.6f : 4.3f;
    float a = yaw * PI / 180.0f, ca = cosf(a), sa = sinf(a);
    float mx = (jx * ca + jy * sa) * vel;
    float mz = (jx * sa - jy * ca) * vel;
    if (agua) {
        vy -= 8.0f * dt;
        if (vy < -3.0f) vy = -3.0f;
        if (pula) vy = 4.0f;
    } else {
        vy -= 28.0f * dt;
        if (vy < -40.0f) vy = -40.0f;
        if (pula && noChao) vy = 8.6f;
    }
    float ox0 = pos[0], oz0 = pos[2];
    bool bx = moverEixo(0, mx * dt);
    bool bz = moverEixo(2, mz * dt);
    if (optAutoPulo() && !agua && noChao && (bx || bz) && (jx != 0 || jy != 0)) {   // degrau de 1 bloco: pula sozinho
        float ex = bx ? (mx > 0 ? 0.12f : -0.12f) : 0, ez = bz ? (mz > 0 ? 0.12f : -0.12f) : 0;
        if (!colide(pos[0] + ex, pos[1] + 1.02f, pos[2] + ez)) { vy = 8.6f; noChao = false; }
    }
    if (moverEixo(1, vy * dt)) { noChao = vy < 0; vy = 0; }
    else noChao = false;
    float dist = sqrtf((pos[0] - ox0) * (pos[0] - ox0) + (pos[2] - oz0) * (pos[2] - oz0));
    float sp = dt > 0 ? dist / dt : 0;
    float alvo = (noChao && sp > 0.3f) ? 1.0f : 0.0f;
    float kw = dt * 8.0f; if (kw > 1) kw = 1;
    g_bobAmt += (alvo - g_bobAmt) * kw;
    if (noChao) g_bobFase += dist * 0.6f * PI;
    float ws = sp * 0.2f; if (ws > 1) ws = 1;
    g_jws += (ws - g_jws) * kw;
    g_jwp += g_jws * 20.0f * dt;
}

static void nascer() {
    for (int r = 0; r < 28; r++)
        for (int dx = -r; dx <= r; dx++)
            for (int dz = -r; dz <= r; dz++) {
                if ((dx < 0 ? -dx : dx) != r && (dz < 0 ? -dz : dz) != r) continue;
                int x = WORLD_W / 2 + dx, z = WORLD_D / 2 + dz;
                int topo = WORLD_H - 1;
                while (topo > 0 && vazio(mundo.blocos[x][z][topo])) topo--;
                unsigned char id = mundo.blocos[x][z][topo];
                if (id == BLOCK_GRASS || id == BLOCK_SAND) {
                    pos[0] = x + 0.5f; pos[1] = (float)(topo + 1); pos[2] = z + 0.5f;
                    return;
                }
            }
    pos[0] = WORLD_W / 2 + 0.5f; pos[1] = 100; pos[2] = WORLD_D / 2 + 0.5f;
}

static int modoAtual = 0;          // 0 sobrevivencia, 1 criativo
static float g_alfa = 1.0f;        // opacidade da interface
static Tx g_gui, g_gui2, g_blk;   // interface: botoes, barra de blocos e icones 3D (enviados pelo usuario)
// --- mira por toque (opcao "Touch Circle"): o raio sai do ponto da tela onde esta o dedo
static float g_mirX = 0, g_mirY = 0, g_asp = 1.5f;   // -1..1 (0,0 = centro da tela)
static bool  g_mirAtivo = false; static float g_mirPx = 0, g_mirPy = 0; static double g_mirT0 = 0;
static void raioMira(float d[3]) {
    float yr = yaw * PI / 180.0f, pr = pitch * PI / 180.0f;
    float f[3] = { sinf(yr) * cosf(pr), sinf(pr), -cosf(yr) * cosf(pr) };
    float r[3] = { cosf(yr), 0, sinf(yr) };
    float u[3] = { -r[2] * f[1], r[2] * f[0] - r[0] * f[2], r[0] * f[1] };
    float a = g_mirX * 0.5f * g_asp, b = g_mirY * 0.5f;
    for (int i = 0; i < 3; i++) d[i] = f[i] + r[i] * a + u[i] * b;
    float n = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    for (int i = 0; i < 3; i++) d[i] /= n;
}
#include "mobs.h"
#include "survival.h"

// --- mirar, quebrar, colocar
struct Alvo { bool ok; int x, y, z; int ax, ay, az; };

static Alvo mirar() {
    Alvo r = { false, 0, 0, 0, 0, 0, 0 };
    float py = pos[1] + ALTURA_OLHOS;
    float dd[3]; raioMira(dd);
    float dx = dd[0], dy = dd[1], dz = dd[2];
    int px = (int)floorf(pos[0]), pyi = (int)floorf(py), pz = (int)floorf(pos[2]);
    for (float t = 0; t < 5.0f; t += 0.03f) {
        int x = (int)floorf(pos[0] + dx * t), y = (int)floorf(py + dy * t), z = (int)floorf(pos[2] + dz * t);
        if (x == px && y == pyi && z == pz) continue;
        if (!dentroXZ(x, z) || y < 0 || y >= WORLD_H) break;
        unsigned char id = mundo.blocos[x][z][y];
        if ((!vazio(id) && !isLiquidId(id)) || ehTocha(id)) {
            r.ok = true; r.x = x; r.y = y; r.z = z; r.ax = px; r.ay = pyi; r.az = pz;
            return r;
        }
        px = x; pyi = y; pz = z;
    }
    return r;
}

static void particulasQuebra(unsigned char id, int bx, int by, int bz);
static void soltar(int item, int n, float x, float y, float z, float vel);
// depois de tirar o bloco (x,y,z): tochas que se apoiavam nele caem (e soltam a tocha)
static void tochasSemApoio(int x, int y, int z) {
    static const int V[5][4] = { { 0, 1, 0, BLOCK_TORCH }, { -1, 0, 0, 201 }, { 1, 0, 0, 202 }, { 0, 0, -1, 203 }, { 0, 0, 1, 204 } };
    for (int i = 0; i < 5; i++) {
        int tx = x + V[i][0], ty = y + V[i][1], tz = z + V[i][2];
        if (!dentroXZ(tx, tz) || ty < 0 || ty >= WORLD_H) continue;
        if (mundo.blocos[tx][tz][ty] != V[i][3]) continue;
        mundo.blocos[tx][tz][ty] = BLOCK_AIR;
        tochaMenos(tx, ty, tz);
        if (sobrevivencia()) soltar(BLOCK_TORCH, 1, tx + 0.5f, ty + 0.3f, tz + 0.5f, 0.8f);
    }
}
static void nuvensCarregar();
// quebra o bloco apontado (criativo: some na hora; sobrevivencia: solta o item)
static void quebrarEm(const Alvo& a) {
    unsigned char id = mundo.blocos[a.x][a.z][a.y];
    if (id == BLOCK_BEDROCK) return;
    somBloco(id, 0.6f, 0.8f, CAT_BLOCOS);
    bool colhe = colheita(id);
    particulasQuebra(id, a.x, a.y, a.z);
    if (sobrevivencia() && dureza(id) >= 0.5f) { int fm = ferrMao(); if (fm) ferrDesgaste(ferrTipo(fm) == 3 ? 2 : 1); }
    if (ehTocha(id)) tochaMenos(a.x, a.y, a.z);
    mundo.blocos[a.x][a.z][a.y] = BLOCK_AIR;
    if (a.y + 1 < WORLD_H) {   // plantas e neve em cima caem junto
        unsigned char acima = mundo.blocos[a.x][a.z][a.y + 1];
        if (acima != BLOCK_AIR && vazio(acima) && !ehTocha(acima)) mundo.blocos[a.x][a.z][a.y + 1] = BLOCK_AIR;
    }
    tochasSemApoio(a.x, a.y, a.z);
    editado(a.x, a.z, a.y);
    if (sobrevivencia() && colhe) soltar(dropDoBloco(id), 1, a.x + 0.5f, a.y + 0.3f, a.z + 0.5f, 0.8f);
}

static void quebrar() {
    if (atacarMob()) return;
    Alvo a = mirar();
    if (!a.ok || mundo.blocos[a.x][a.z][a.y] == BLOCK_BEDROCK) return;
    quebrarEm(a);
}

static bool g_abrirCraft = false;   // pedido para abrir o inventario na aba de receitas
static void colocar() {
    if (atacarMob()) return;
    if (sobrevivencia()) {   // tocar na mesa de trabalho abre as receitas
        Alvo mz = mirar();
        if (mz.ok && mundo.blocos[mz.x][mz.z][mz.y] == BLOCK_CRAFTING_TABLE) { g_abrirCraft = true; return; }
    }
    int id = idNaMao();
    if (id <= 0 || id >= 256) return;
    Alvo a = mirar();
    if (!a.ok || !dentroXZ(a.ax, a.az) || a.ay < 0 || a.ay >= WORLD_H) return;
    unsigned char atual = mundo.blocos[a.ax][a.az][a.ay];
    if (!vazio(atual) && !isLiquidId(atual)) return;
    if (id == BLOCK_TORCH) {   // tocha: precisa de um bloco solido para se apoiar
        int ex = a.x - a.ax, ey = a.y - a.ay, ez = a.z - a.az;
        if (!solido(a.x, a.y, a.z) || (abs(ex) + abs(ey) + abs(ez)) != 1) return;
        int tid = ey == -1 ? BLOCK_TORCH : ey == 1 ? 0 : ex == 1 ? 201 : ex == -1 ? 202 : ez == 1 ? 203 : 204;
        if (!tid) return;
        mundo.blocos[a.ax][a.az][a.ay] = (unsigned char)tid;
        tochaMais(a.ax, a.ay, a.az);
        somBloco(BLOCK_PLANKS, 0.6f, 0.8f, CAT_BLOCOS);
        editado(a.ax, a.az, a.ay);
        if (sobrevivencia()) invGastar(sel);
        return;
    }
    if (pos[0] - LARG < a.ax + 1 && pos[0] + LARG > a.ax &&
        pos[1] < a.ay + 1 && pos[1] + ALTURA > a.ay &&
        pos[2] - LARG < a.az + 1 && pos[2] + LARG > a.az) return;   // nao coloca dentro de voce
    mundo.blocos[a.ax][a.az][a.ay] = (unsigned char)id;
    somBloco((unsigned char)id, 0.6f, 0.8f, CAT_BLOCOS);
    editado(a.ax, a.az, a.ay);
    if (sobrevivencia()) invGastar(sel);
}

// sobrevivencia: segurar o dedo na tela quebra o bloco aos poucos (ou bate no mob)
static int g_mx = -1, g_my = 0, g_mz = 0;
static float g_mProg = 0, g_mSom = 0, g_mTroca = 0;
static void minerar(float dt, bool ativo) {
    if (!ativo || vidaJog <= 0) { g_mProg = 0; g_mx = -1; return; }
    if (atacarMob()) { g_mProg = 0; g_mx = -1; return; }
    Alvo a = mirar();
    if (!a.ok) { if (g_mx >= 0 && g_mTroca < 0.35f) { g_mTroca += dt; return; } g_mProg = 0; g_mx = -1; return; }
    unsigned char id = mundo.blocos[a.x][a.z][a.y];
    if (id == BLOCK_BEDROCK) { g_mProg = 0; g_mx = -1; return; }
    if (a.x != g_mx || a.y != g_my || a.z != g_mz) {
        // mira saiu do bloco: espera um pouquinho antes de zerar (o dedo/mira treme)
        if (g_mx >= 0 && g_mTroca < 0.35f) { g_mTroca += dt; return; }
        g_mx = a.x; g_my = a.y; g_mz = a.z; g_mProg = 0; g_mSom = 0;
    }
    g_mTroca = 0;
    float tempo = dureza(id) * 1.5f / velFerr(id);
    if (!colheita(id)) tempo *= 3.3f;   // sem a ferramenta certa demora bem mais
    if (tempo < 0.15f) tempo = 0.15f;
    g_mProg += dt / tempo;
    g_mSom -= dt;
    if (g_mSom <= 0) { g_mSom = 0.28f; somBloco(id, 0.3f, 0.55f, CAT_BLOCOS); }
    if (g_mProg >= 1.0f) { quebrarEm(a); g_mProg = 0; g_mx = -1; }
}

// --- salvar e carregar (arquivo pequeno: os blocos sao comprimidos em sequencias repetidas)
static char caminhoSave[600] = "";

static bool salvarMundo(const char* caminho) {
    if (!caminho[0]) return false;
    char tmp[620];
    snprintf(tmp, sizeof(tmp), "%s.tmp", caminho);
    FILE* f = fopen(tmp, "wb");
    if (!f) return false;
    float fl[5] = { pos[0], pos[1], pos[2], yaw, pitch };
    int s32 = sel;
    bool ok = fwrite("PCW1", 1, 4, f) == 4 && fwrite(fl, sizeof(fl), 1, f) == 1 &&
              fwrite(&s32, sizeof(s32), 1, f) == 1 && fwrite(barra, 1, 5, f) == 5;
    const unsigned char* d = &mundo.blocos[0][0][0];
    const size_t n = sizeof(mundo.blocos);
    size_t i = 0;
    while (ok && i < n) {
        size_t j = i + 1;
        while (j < n && d[j] == d[i] && j - i < 65535) j++;
        unsigned char r[3] = { d[i], (unsigned char)((j - i) & 255), (unsigned char)((j - i) >> 8) };
        ok = fwrite(r, 1, 3, f) == 3;
        i = j;
    }
    if (ok) {   // inventario (sobrevivencia)
        int v[NSLOT * 2];
        for (int k = 0; k < NSLOT; k++) { v[k * 2] = g_inv[k].id; v[k * 2 + 1] = g_inv[k].n | (g_inv[k].dano << 8); }
        ok = fwrite("INV1", 1, 4, f) == 4 && fwrite(v, sizeof(v), 1, f) == 1;
    }
    ok = (fclose(f) == 0) && ok;
    if (ok) ok = rename(tmp, caminho) == 0;
    else remove(tmp);
    if (ok) sujo = false;
    return ok;
}

static bool carregarMundo(const char* caminho) {
    if (!caminho[0]) return false;
    FILE* f = fopen(caminho, "rb");
    if (!f) return false;
    char mag[4];
    float fl[5];
    int s32;
    unsigned char b[5];
    bool ok = fread(mag, 1, 4, f) == 4 && memcmp(mag, "PCW1", 4) == 0 &&
              fread(fl, sizeof(fl), 1, f) == 1 && fread(&s32, sizeof(s32), 1, f) == 1 &&
              fread(b, 1, 5, f) == 5;
    unsigned char* d = &mundo.blocos[0][0][0];
    const size_t n = sizeof(mundo.blocos);
    size_t i = 0;
    while (ok && i < n) {
        unsigned char r[3];
        if (fread(r, 1, 3, f) != 3) { ok = false; break; }
        size_t c = r[1] | (r[2] << 8);
        if (c == 0 || i + c > n) { ok = false; break; }
        memset(d + i, r[0], c);
        i += c;
    }
    char mi[4];
    if (ok && fread(mi, 1, 4, f) == 4 && memcmp(mi, "INV1", 4) == 0) {
        int v[NSLOT * 2];
        if (fread(v, sizeof(v), 1, f) == 1)
            for (int k = 0; k < NSLOT; k++) {
                int id = v[k * 2], n = v[k * 2 + 1] & 255, dn = (v[k * 2 + 1] >> 8) & 0xFFFFFF;
                if (id > 0 && id < ITEM_FIM && n > 0 && n <= pilhaMax(id)) {
                    g_inv[k].id = id; g_inv[k].n = n;
                    g_inv[k].dano = (ehFerr(id) && dn < DURAB[ferrMat(id)]) ? dn : 0;
                }
            }
    }
    fclose(f);
    if (!ok || s32 < 0 || s32 > 4) return false;
    pos[0] = fl[0]; pos[1] = fl[1]; pos[2] = fl[2]; yaw = fl[3]; pitch = fl[4];
    sel = s32;
    memcpy(barra, b, 5);
    vy = 0; noChao = false; sujo = false;
    return true;
}
//=== FIM LOGICA


enum { P_NADA, P_CIMA, P_BAIXO, P_ESQ, P_DIR, P_PULO, P_PAUSA, P_SLOT, P_MAIS,
       P_OLHAR, P_INV, P_FECHAR, P_ABA, P_REC, P_SUBIR, P_DESCER };

struct Dedo {
    bool ativo; int papel, extra;
    float x, y, mov, sx, sy;
    bool arrasta;   // o dedo saiu do lugar (passou da folga): agora e arrastar para olhar
    double t0, ultimoAcao;
    bool quebrou;
};

struct Tela {
    EGLDisplay display;
    EGLSurface surface;
    EGLContext context;
    GLuint atlas, hud;
    int largura, altura;
    int quadros, fps;
    double inicio;
    bool pausado, inventario;
    Dedo dedos[10];
};

// quanto o dedo pode se mexer (tremer) e ainda contar como "parado"; cresce com a largura da tela
static float movLim(int largura) { float v = largura * 0.05f; return v < 14.0f ? 14.0f : v; }

static double agora() {
    timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
}

// Texturas originais do projeto de PSP (terrain.png, 16x16 quadradinhos de 16 pixels)
static GLuint criarAtlas() {
    static Tx t;
    if (!txLoad(t, "terrain.png")) return 0;
    glBindTexture(GL_TEXTURE_2D, t.id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    return t.id;
}

// Imagem 32x16 com o coracao (em 0,0) e o icone de armadura (em 9,0), 9x9 pixels cada
static GLuint criarHud() {
    static const char* coracao[9] = {
        "..KK.KK..", ".KRRKRRK.", "KRWRRRRRK", "KRRRRRRRK", "KRRRRRRRK",
        ".KRRRRRK.", "..KRRRK..", "...KRK...", "....K...." };
    static const char* armadura[9] = {
        ".KKK.KKK.", "KGGGKGGGK", "KGLGGGLGK", "KGGGGGGGK", ".KGGGGGK.",
        ".KGGGGGK.", ".KGGGGGK.", ".KGGGGGK.", "..KKKKK.." };
    static unsigned char p[16 * 32 * 4];
    for (int i = 0; i < 16 * 32 * 4; i++) p[i] = 0;
    for (int y = 0; y < 9; y++)
        for (int x = 0; x < 9; x++) {
            for (int k = 0; k < 2; k++) {
                char ch = k == 0 ? coracao[y][x] : armadura[y][x];
                unsigned char r = 0, g = 0, b = 0, a = 255;
                if (ch == '.') a = 0;
                else if (ch == 'R') { r = 220; g = 30; b = 30; }
                else if (ch == 'W') { r = 255; g = 170; b = 170; }
                else if (ch == 'G') { r = 165; g = 165; b = 165; }
                else if (ch == 'L') { r = 225; g = 225; b = 225; }
                else if (k == 1) { r = g = b = 60; }
                unsigned char* c = &p[(y * 32 + x + k * 9) * 4];
                c[0] = r; c[1] = g; c[2] = b; c[3] = a;
            }
        }
    GLuint id;
    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 32, 16, 0, GL_RGBA, GL_UNSIGNED_BYTE, p);
    return id;
}

static void iniciar(android_app* app, Tela* t) {
    const EGLint attrs[] = { EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
        EGL_RED_SIZE, 5, EGL_GREEN_SIZE, 6, EGL_BLUE_SIZE, 5,
        EGL_DEPTH_SIZE, 16, EGL_NONE };
    EGLConfig config;
    EGLint n, format, largura, altura;
    t->display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    eglInitialize(t->display, 0, 0);
    eglChooseConfig(t->display, attrs, &config, 1, &n);
    eglGetConfigAttrib(t->display, config, EGL_NATIVE_VISUAL_ID, &format);
    ANativeWindow_setBuffersGeometry(app->window, 0, 0, format);
    t->surface = eglCreateWindowSurface(t->display, config, app->window, 0);
    t->context = eglCreateContext(t->display, config, 0, 0);
    eglMakeCurrent(t->display, t->surface, t->surface, t->context);
    eglQuerySurface(t->display, t->surface, EGL_WIDTH, &largura);
    eglQuerySurface(t->display, t->surface, EGL_HEIGHT, &altura);
    t->largura = largura;
    t->altura = altura;

    glViewport(0, 0, largura, altura);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    float a = (float)largura / altura;
    glFrustumf(-0.1f * a, 0.1f * a, -0.1f, 0.1f, 0.2f, 150.0f);
    glMatrixMode(GL_MODELVIEW);
    t->atlas = criarAtlas();
    t->hud = criarHud();

    uiTela((float)largura, (float)altura);
    uiRecursos();
    mobsRecursos();
    txLoad(g_gui, "hud/gui.png");
    txLoad(g_gui2, "hud/gui2.png");
    txLoad(g_blk, "hud/gui_blocks.png");
    nuvensCarregar();
    glClearColor(0.3f, 0.3f, 0.3f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    eglSwapBuffers(t->display, t->surface);
    t->quadros = 0;
    t->inicio = agora();
}

static void encerrar(Tela* t) {
    if (t->display == EGL_NO_DISPLAY) return;
    eglMakeCurrent(t->display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    eglDestroyContext(t->display, t->context);
    eglDestroySurface(t->display, t->surface);
    eglTerminate(t->display);
    t->display = EGL_NO_DISPLAY;
}

// --- posicoes dos botoes (tudo proporcional a altura da tela)
struct Ret { float x, y, w, h; };
static bool dentro(const Ret& r, float x, float y) {
    return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h;
}

static Ret rBotao(const Tela* t, int p) {
    float H = (float)t->altura, k = optHudTam();
    float passo = 0.12f * H * k, bs = 0.10f * H * k, m = 0.02f * H * k;
    float cx = m + 1.5f * passo, cy = H - m - 1.5f * passo;
    float x = cx, y = cy;
    if (p == P_CIMA) y -= passo;
    if (p == P_BAIXO) y += passo;
    if (p == P_ESQ) x -= passo;
    if (p == P_DIR) x += passo;
    if (p == P_PULO && optPuloDireita()) { x = t->largura - m - passo; y = cy; }
    if (p == P_PAUSA) { Ret r = { t->largura - bs - 0.02f * H, 0.02f * H, bs, bs }; return r; }
    Ret r = { x - bs / 2, y - bs / 2, bs, bs };
    return r;
}
static Ret rSlot(const Tela* t, int i) {   // 0..4 blocos, 5 = botao "..."
    float H = (float)t->altura, W = (float)t->largura, sz = 0.105f * H * optHudTam();
    float x0 = (W - 6 * sz) / 2;
    float livre = rBotao(t, P_BAIXO).x + rBotao(t, P_BAIXO).w + 0.012f * H;   // nao encosta na seta de baixo
    if (x0 < livre) x0 = livre;
    if (x0 + 6 * sz > W) x0 = W - 6 * sz;
    if (optBarraTopo()) {
        x0 = (W - 6 * sz) / 2;
        Ret r = { x0 + i * sz, 0.012f * H, sz, sz };
        return r;
    }
    Ret r = { x0 + i * sz, H - sz - 0.01f * H, sz, sz };
    return r;
}
static Ret rPainel(const Tela* t) {
    Ret r = { 0.1f * t->largura, 0.08f * t->altura, 0.8f * t->largura, 0.84f * t->altura };
    return r;
}
static int nInvItens() { return sobrevivencia() ? NSLOT : NINV; }
static Ret rInvItem(const Tela* t, int i) {
    Ret p = rPainel(t);
    int cols = sobrevivencia() ? 9 : 6;
    float c = (p.w - 8) / cols;
    Ret r = { p.x + 4 + (i % cols) * c, p.y + 0.16f * t->altura + (i / cols) * c, c, c };
    return r;
}
static Ret rFechar(const Tela* t) {
    Ret p = rPainel(t);
    float s = 0.09f * t->altura;
    Ret r = { p.x + p.w - s - 3, p.y + 3, s, s };
    return r;
}

// aba de receitas (so na sobrevivencia)
static int g_aba = 0, g_scroll = 0;
#define NVIS 5
static Ret rAba(const Tela* t) {
    Ret p = rPainel(t), f = rFechar(t);
    float w = 0.27f * t->altura;
    Ret r = { f.x - w - 5, f.y, w, f.h };
    return r;
}
static Ret rReceita(const Tela* t, int i) {
    Ret p = rPainel(t);
    float rh = 0.125f * t->altura, sw = 0.1f * t->altura;
    Ret r = { p.x + 4, p.y + 0.16f * t->altura + i * rh, p.w - 12 - sw, rh - 2 };
    return r;
}
static Ret rRolar(const Tela* t, bool desce) {
    Ret p = rPainel(t), a = rReceita(t, 0);
    float sw = 0.1f * t->altura, rh = 0.125f * t->altura;
    Ret r = { p.x + p.w - sw - 4, a.y + (desce ? 2.5f * rh : 0), sw, 2.4f * rh };
    return r;
}
static bool craftAberto() { return sobrevivencia() && g_aba == 1; }
// criativo sem "Classic Item Pick": a barra de blocos aparece dentro do inventario para escolher o espaco
static bool barraNoInv() { return !sobrevivencia() && !optItemClassico(); }
static Ret rBarraInv(const Tela* t, int i) {
    Ret p = rPainel(t);
    float sz = 0.1f * t->altura;
    Ret r = { p.x + (p.w - 5 * sz) / 2 + i * sz, p.y + p.h - sz - 4, sz, sz };
    return r;
}

static int papelPara(const Tela* t, float x, float y, int* extra) {
    *extra = 0;
    if (t->inventario) {
        if (dentro(rFechar(t), x, y)) return P_FECHAR;
        if (sobrevivencia() && dentro(rAba(t), x, y)) return P_ABA;
        if (craftAberto()) {
            if (dentro(rRolar(t, false), x, y)) return P_SUBIR;
            if (dentro(rRolar(t, true), x, y)) return P_DESCER;
            for (int i = 0; i < NVIS; i++)
                if (g_scroll + i < g_nRec && dentro(rReceita(t, i), x, y)) { *extra = g_scroll + i; return P_REC; }
            if (!dentro(rPainel(t), x, y)) return P_FECHAR;
            return P_NADA;
        }
        if (barraNoInv())
            for (int i = 0; i < 5; i++)
                if (dentro(rBarraInv(t, i), x, y)) { *extra = i; return P_SLOT; }
        for (int i = 0; i < nInvItens(); i++)
            if (dentro(rInvItem(t, i), x, y)) { *extra = i; return P_INV; }
        if (!dentro(rPainel(t), x, y)) return P_FECHAR;
        return P_NADA;
    }
    for (int p = P_CIMA; p <= P_PAUSA; p++)
        if (dentro(rBotao(t, p), x, y)) return p;
    for (int i = 0; i < 6; i++)
        if (dentro(rSlot(t, i), x, y)) { *extra = i; return i < 5 ? P_SLOT : P_MAIS; }
    return P_OLHAR;
}

static bool segurando(const Tela* t, int papel) {
    for (int i = 0; i < 10; i++) if (t->dedos[i].ativo && t->dedos[i].papel == papel) return true;
    return false;
}

static void comando(android_app* app, int32_t cmd) {
    Tela* t = (Tela*)app->userData;
    if (cmd == APP_CMD_INIT_WINDOW && app->window) iniciar(app, t);
    if (cmd == APP_CMD_RESUME) somPausa(false);
    if (cmd == APP_CMD_PAUSE) somPausa(true);
    if (cmd == APP_CMD_PAUSE && pronto) { salvarMundo(caminhoSave); if (U.scr == SC_GAME) U.scr = SC_PAUSE; }
    if (cmd == APP_CMD_TERM_WINDOW) { if (pronto) salvarMundo(caminhoSave); encerrar(t); }
}

static void soltaDedos(Tela* t) { for (int i = 0; i < 10; i++) t->dedos[i].ativo = false; t->inventario = false; }

static int32_t teclaAndroid(android_app* app, AInputEvent* ev) {
    Tela* t = (Tela*)app->userData;
    int code = AKeyEvent_getKeyCode(ev), act = AKeyEvent_getAction(ev);
    if (code == AKEYCODE_BACK) {
        if (act != AKEY_EVENT_ACTION_UP) return 1;
        if (U.scr == SC_GAME) {
            if (t->inventario) t->inventario = false;
            else { U.scr = SC_PAUSE; salvarMundo(caminhoSave); soltaDedos(t); }
            return 1;
        }
        return uiVoltar() ? 1 : 0;
    }
    if (act != AKEY_EVENT_ACTION_DOWN || U.scr != SC_CREATE) return 0;
    int meta = AKeyEvent_getMetaState(ev);
    char c = 0;
    if (code >= AKEYCODE_A && code <= AKEYCODE_Z) {
        c = 'a' + (code - AKEYCODE_A);
        size_t n = strlen(U.cFoco == 2 ? U.cSemente : U.cNome);
        const char* b = U.cFoco == 2 ? U.cSemente : U.cNome;
        if ((meta & AMETA_SHIFT_ON) || n == 0 || b[n - 1] == ' ') c = c - 'a' + 'A';
    }
    else if (code >= AKEYCODE_0 && code <= AKEYCODE_9) c = '0' + (code - AKEYCODE_0);
    else if (code == AKEYCODE_SPACE) c = ' ';
    else if (code == AKEYCODE_MINUS) c = '-';
    else if (code == AKEYCODE_DEL) c = 8;
    else if (code == AKEYCODE_ENTER) { U.cFoco = 0; if (HK.teclado) HK.teclado(false); return 1; }
    else return 0;
    uiTecla(c);
    return 1;
}

static int32_t entrada(android_app* app, AInputEvent* ev) {
    if (AInputEvent_getType(ev) == AINPUT_EVENT_TYPE_KEY) return teclaAndroid(app, ev);
    if (AInputEvent_getType(ev) != AINPUT_EVENT_TYPE_MOTION) return 0;
    Tela* t = (Tela*)app->userData;
    if (U.scr != SC_GAME) {   // menus
        int ac = AMotionEvent_getAction(ev) & AMOTION_EVENT_ACTION_MASK;
        if (ac == AMOTION_EVENT_ACTION_DOWN) uiToque(0, AMotionEvent_getX(ev, 0), AMotionEvent_getY(ev, 0));
        else if (ac == AMOTION_EVENT_ACTION_MOVE) uiToque(1, AMotionEvent_getX(ev, 0), AMotionEvent_getY(ev, 0));
        else if (ac == AMOTION_EVENT_ACTION_UP) uiToque(2, AMotionEvent_getX(ev, 0), AMotionEvent_getY(ev, 0));
        else if (ac == AMOTION_EVENT_ACTION_CANCEL) U.down = false;
        return 1;
    }
    int32_t acaoCompleta = AMotionEvent_getAction(ev);
    int acao = acaoCompleta & AMOTION_EVENT_ACTION_MASK;
    int idx = (acaoCompleta & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK)
              >> AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT;

    if (acao == AMOTION_EVENT_ACTION_DOWN || acao == AMOTION_EVENT_ACTION_POINTER_DOWN) {
        int id = AMotionEvent_getPointerId(ev, idx);
        if (id < 0 || id >= 10) return 1;
        float x = AMotionEvent_getX(ev, idx), y = AMotionEvent_getY(ev, idx);
        Dedo& d = t->dedos[id];
        d.ativo = true; d.x = x; d.y = y; d.mov = 0; d.sx = x; d.sy = y; d.arrasta = false; d.t0 = agora();
        d.ultimoAcao = 0; d.quebrou = false; d.extra = 0; d.papel = P_NADA;
        d.papel = papelPara(t, x, y, &d.extra);
        if (d.papel == P_OLHAR && optCirculo()) {
            g_mirAtivo = true; g_mirPx = x; g_mirPy = y; g_mirT0 = d.t0;
            g_asp = (float)t->largura / t->altura;
            g_mirX = x / t->largura * 2 - 1; g_mirY = 1 - y / t->altura * 2;
        }
        if (d.papel == P_SLOT) sel = d.extra;
        else if (d.papel == P_MAIS) { t->inventario = true; g_aba = 0; somClique(); }
        else if (d.papel == P_PAUSA) { somClique(); U.scr = SC_PAUSE; salvarMundo(caminhoSave); soltaDedos(t); return 1; }
        else if (d.papel == P_INV) {
            if (sobrevivencia()) {   // troca o item tocado com o da barra selecionada
                if (d.extra != sel) { Pilha tmp = g_inv[d.extra]; g_inv[d.extra] = g_inv[sel]; g_inv[sel] = tmp; }
                somClique();
            } else { barra[sel] = INV[d.extra]; if (optItemClassico()) t->inventario = false; somClique(); }
        }
        else if (d.papel == P_FECHAR) { t->inventario = false; somClique(); }
        else if (d.papel == P_ABA) { g_aba ^= 1; g_scroll = 0; somClique(); }
        else if (d.papel == P_REC) { fabricar(d.extra); }
        else if (d.papel == P_SUBIR) { if (g_scroll > 0) g_scroll--; somClique(); }
        else if (d.papel == P_DESCER) { if (g_scroll < g_nRec - NVIS) g_scroll++; somClique(); }
    } else if (acao == AMOTION_EVENT_ACTION_MOVE) {
        int n = AMotionEvent_getPointerCount(ev);
        for (int i = 0; i < n; i++) {
            int id = AMotionEvent_getPointerId(ev, i);
            if (id < 0 || id >= 10 || !t->dedos[id].ativo) continue;
            Dedo& d = t->dedos[id];
            float x = AMotionEvent_getX(ev, i), y = AMotionEvent_getY(ev, i);
            float ddx = x - d.x, ddy = y - d.y;
            if (d.papel == P_OLHAR && !t->inventario && !t->pausado) {
                // folga: tremidinha do dedo parado nao mexe a camera (segurar para quebrar bloco)
                if (!d.arrasta && (fabsf(x - d.sx) > movLim(t->largura) || fabsf(y - d.sy) > movLim(t->largura))) d.arrasta = true;
                if (d.arrasta) {
                    float k = 0.35f * optSens() / 100.0f;
                    yaw += ddx * k;
                    pitch -= ddy * k;
                    if (pitch > 89) pitch = 89;
                    if (pitch < -89) pitch = -89;
                    d.mov += fabsf(ddx) + fabsf(ddy);
                }
            }
            // deslizar o dedo de um botao de andar/pular para outro troca o botao (solta o anterior)
            if (d.papel >= P_CIMA && d.papel <= P_PULO) {
                int novo = P_NADA;
                for (int p = P_CIMA; p <= P_PULO; p++) if (dentro(rBotao(t, p), x, y)) { novo = p; break; }
                if (novo != P_NADA) d.papel = novo;
                else {   // fora de todos os botoes: solta so se saiu bem longe do botao atual
                    Ret r = rBotao(t, d.papel);
                    float mg = r.w * 0.35f;
                    if (x < r.x - mg || x > r.x + r.w + mg || y < r.y - mg || y > r.y + r.h + mg) d.papel = P_NADA;
                }
            }
            if (d.papel == P_OLHAR && g_mirAtivo && optCirculo()) {
                g_mirPx = x; g_mirPy = y;
                g_mirX = x / t->largura * 2 - 1; g_mirY = 1 - y / t->altura * 2;
            }
            d.x = x; d.y = y;
        }
    } else if (acao == AMOTION_EVENT_ACTION_UP || acao == AMOTION_EVENT_ACTION_POINTER_UP) {
        int id = AMotionEvent_getPointerId(ev, idx);
        if (id >= 0 && id < 10 && t->dedos[id].ativo) {
            Dedo& d = t->dedos[id];
            // toque rapido sem arrastar = colocar bloco
            if (d.papel == P_OLHAR && !d.quebrou && !d.arrasta && agora() - d.t0 < 0.3 &&
                !t->inventario && !t->pausado) {
                colocar();
                if (g_abrirCraft) { g_abrirCraft = false; t->inventario = true; g_aba = 1; g_scroll = 0; somClique(); }
            }
            if (d.papel == P_OLHAR) { g_mirAtivo = false; g_mirX = g_mirY = 0; }
            d.ativo = false;
        }
    } else if (acao == AMOTION_EVENT_ACTION_CANCEL) {
        for (int i = 0; i < 10; i++) t->dedos[i].ativo = false;
        g_mirAtivo = false; g_mirX = g_mirY = 0;
    }
    return 1;
}

// --- desenho 2D
static float g_mr = 1, g_mg = 1, g_mb = 1;
static void desenhaV(GLenum modo, const float* v, int n, float r, float g, float b, float a) {
    glColor4f(r, g, b, a * g_alfa);
    glVertexPointer(2, GL_FLOAT, 0, v);
    glDrawArrays(modo, 0, n);
}
static void quad(float x, float y, float w, float h, float r, float g, float b, float a) {
    float v[8] = { x, y, x + w, y, x, y + h, x + w, y + h };
    desenhaV(GL_TRIANGLE_STRIP, v, 4, r, g, b, a);
}
static void moldura(const Ret& r, float e, float cr, float cg, float cb, float a) {
    quad(r.x, r.y, r.w, e, cr, cg, cb, a);
    quad(r.x, r.y + r.h - e, r.w, e, cr, cg, cb, a);
    quad(r.x, r.y, e, r.h, cr, cg, cb, a);
    quad(r.x + r.w - e, r.y, e, r.h, cr, cg, cb, a);
}
static void triangulo(float a, float b, float c, float d, float e, float f,
                      float r, float g, float bl, float al) {
    float v[6] = { a, b, c, d, e, f };
    desenhaV(GL_TRIANGLES, v, 3, r, g, bl, al);
}
static void linhas(const float* v, int n, float a) {
    glLineWidth(2);
    desenhaV(GL_LINES, v, n, 1, 1, 1, a);
}
static void texQuad(GLuint tex, float x, float y, float w, float h,
                    float u0, float v0, float u1, float v1) {
    float v[8] = { x, y, x + w, y, x, y + h, x + w, y + h };
    float uv[8] = { u0, v0, u1, v0, u0, v1, u1, v1 };
    glEnable(GL_TEXTURE_2D);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glBindTexture(GL_TEXTURE_2D, tex);
    glColor4f(g_mr, g_mg, g_mb, g_alfa);
    glVertexPointer(2, GL_FLOAT, 0, v);
    glTexCoordPointer(2, GL_FLOAT, 0, uv);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    glDisable(GL_TEXTURE_2D);
}
// imagens da interface enviadas pelo usuario (gui2.png = barra de blocos, gui_blocks.png = icones 3D)
static void sprite(const Tx& T, float x, float y, float w, float h, float sx, float sy, float sw, float sh) {
    texQuad(T.id, x, y, w, h, (sx + 0.4f) / T.w, (sy + 0.4f) / T.h, (sx + sw - 0.4f) / T.w, (sy + sh - 0.4f) / T.h);
}

// posicao do icone do bloco em gui_blocks.png (celulas de 48x48, 10 por linha); -1 = sem icone
static int idxIcone(unsigned char id) {
    switch (id) {
        case BLOCK_GRASS: return 9;
        case BLOCK_DIRT: return 8;
        case BLOCK_STONE: return 7;
        case BLOCK_SAND: return 14;
        case BLOCK_SANDSTONE: return 11;
        case BLOCK_GRAVEL: return 15;
        case BLOCK_LOG: return 16;
        case BLOCK_LEAVES: return 79;
        case BLOCK_SNOW_BLOCK: return 48;
        case BLOCK_ICE: return 49;
        case BLOCK_CACTUS: return 77;
        case BLOCK_ORE_COAL: return 37;
        case BLOCK_COBBLESTONE: return 0;
        case BLOCK_PLANKS: return 5;
        case BLOCK_CRAFTING_TABLE: return 72;
        case BLOCK_WOOL: return 52;
        case BLOCK_ORE_IRON: return 38;
        case BLOCK_ORE_GOLD: return 39;
        case BLOCK_ORE_DIAMOND: return 40;
        case BLOCK_ORE_LAPIS: return 41;
        case BLOCK_ORE_REDSTONE: return 42;
        default: return -1;
    }
}

static void iconeBloco(const Tela* t, unsigned char id, const Ret& r, float margem) {
    if (id == BLOCK_TORCH && g_blk.id) {   // tocha: desenho 2D da folha de itens
        float s = r.w - 2 * margem;
        sprite(g_blk, r.x + margem, r.y + margem, s, s, 16, 432, 16, 16);
        return;
    }
    int ix = idxIcone(id);
    if (ix >= 0 && g_blk.id) {
        float c = (float)(ix % 10), l = (float)(ix / 10);
        float s = r.w - 2 * margem, w = s * 44.0f / 48.0f;
        sprite(g_blk, r.x + margem + (s - w) / 2, r.y + margem, w, s, c * 48 + 3, l * 48, 44, 48);
        return;
    }
    unsigned cor; int tile = textura(id, 0, false, &cor);
    if (id == BLOCK_GRASS) cor = 0xFFFFFFFFu;
    if (id == BLOCK_LEAVES) { tile = 53; cor = 0xFF18B548u; }
    float col = (float)(tile & 15), lin = (float)(tile >> 4);
    g_mr = (cor & 255) / 255.0f; g_mg = ((cor >> 8) & 255) / 255.0f; g_mb = ((cor >> 16) & 255) / 255.0f;
    texQuad(t->atlas, r.x + margem, r.y + margem, r.w - 2 * margem, r.h - 2 * margem,
            (col + 0.02f) / TILES, (lin + 0.02f) / TILES, (col + 0.98f) / TILES, (lin + 0.98f) / TILES);
    g_mr = g_mg = g_mb = 1;
}

// desenha o icone de um bloco ou item (id >= 256) e, se houver, o numero de unidades
static void iconeItem(const Tela* t, int id, int n, const Ret& r, float margem, int dano = 0) {
    if (id <= 0) return;
    if (id < 256) iconeBloco(t, (unsigned char)id, r, margem);
    else {
        float sx, sy;
        if (g_blk.id && itemSprite(id, &sx, &sy)) {
            float s = r.w - 2 * margem;
            sprite(g_blk, r.x + margem, r.y + margem, s, s, sx, sy, 16, 16);
        }
    }
    if (dano > 0 && ehFerr(id)) {   // barra de durabilidade
        float fr = 1.0f - (float)dano / DURAB[ferrMat(id)];
        if (fr < 0) fr = 0;
        float bw = r.w - 2 * margem, bh = r.h * 0.06f + 1, bx = r.x + margem, by = r.y + r.h - margem - bh;
        float ga = g_alfa; g_alfa = 1.0f;
        quad(bx, by, bw, bh, 0, 0, 0, 1);
        quad(bx, by, bw * fr, bh, 1 - fr, fr, 0.1f, 1);
        g_alfa = ga;
    }
    if (n > 1) {
        char b[8]; snprintf(b, sizeof(b), "%d", n);
        float esc = t->altura / 190.0f;
        float tx = r.x + r.w - txtLarg(b) * esc - r.w * 0.08f, ty = r.y + r.h - 9 * esc - r.h * 0.04f;
        float ga = g_alfa; g_alfa = 1.0f;
        txtRawSombra(tx, ty, b, 0xFFFFFFFFu, esc);
        g_alfa = ga;
    }
}

static void desenharHud(Tela* t) {
    glDisable(GL_ALPHA_TEST);
    glDisable(GL_FOG);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_TEXTURE_2D);
    glDisableClientState(GL_COLOR_ARRAY);
    glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrthof(0, (float)t->largura, (float)t->altura, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    float W = (float)t->largura, H = (float)t->altura;

    g_alfa = 1.0f;
    if (optBrilho() > 0) quad(0, 0, W, H, 1, 1, 1, optBrilho() * 0.25f);
    if (flashJog > 0 && modoAtual == 0) quad(0, 0, W, H, 0.85f, 0.05f, 0.05f, (flashJog / 0.45f) * 0.45f);
    if (msgMorte > 0 && vidaJog <= 0) {
        quad(0, 0, W, H, 0.5f, 0, 0, 0.55f);
        float es = H / 80.0f; const char* tm = "You died!";
        txtRawSombra(W / 2 - txtLarg(tm) * es / 2, H / 2 - 4 * es, tm, 0xFFFFFFFFu, es);
    }
    if (optSemHud() && !t->inventario) goto fim_hud;
    g_alfa = 0.25f + 0.75f * optOpac();

    if (!t->inventario) {
        // mira
        if (!optCirculo()) {
            if (!g_tp) {
                quad(W / 2 - 6, H / 2 - 1, 12, 2, 1, 1, 1, 0.8f);
                quad(W / 2 - 1, H / 2 - 6, 2, 12, 1, 1, 1, 0.8f);
            }
        } else if (g_mirAtivo && vidaJog > 0) {
            // circulo do MCPE: aparece onde o dedo toca e vai enchendo enquanto quebra
            float prog = 0;
            if (sobrevivencia()) prog = g_mProg;
            else { double dt0 = agora() - g_mirT0; prog = dt0 > 0.25 ? (float)((dt0 - 0.25) / 0.4) : 0; if (prog > 1) prog = 1; }
            float R = 0.1f * H, e = 0.012f * H + 1.0f;
            const int N = 40;
            float vo[(N + 1) * 4];
            for (int i = 0; i <= N; i++) {
                float an = i * 2 * PI / N;
                vo[i * 4 + 0] = g_mirPx + sinf(an) * (R + e);  vo[i * 4 + 1] = g_mirPy - cosf(an) * (R + e);
                vo[i * 4 + 2] = g_mirPx + sinf(an) * (R - e);  vo[i * 4 + 3] = g_mirPy - cosf(an) * (R - e);
            }
            desenhaV(GL_TRIANGLE_STRIP, vo, (N + 1) * 2, 1, 1, 1, 0.45f);
            int n2 = (int)(prog * N);
            if (n2 >= 1) {
                float va[(N + 1) * 4];
                for (int i = 0; i <= n2; i++) {
                    float an = i * 2 * PI / N;
                    va[i * 4 + 0] = g_mirPx + sinf(an) * (R + e * 1.8f);  va[i * 4 + 1] = g_mirPy - cosf(an) * (R + e * 1.8f);
                    va[i * 4 + 2] = g_mirPx + sinf(an) * (R - e * 1.8f);  va[i * 4 + 3] = g_mirPy - cosf(an) * (R - e * 1.8f);
                }
                desenhaV(GL_TRIANGLE_STRIP, va, (n2 + 1) * 2, 1, 1, 1, 1.0f);
            }
        }

        // coracoes e armadura
        float kh = 1.0f + (optHudTam() - 1.0f) * 0.5f;
        float hs = 0.046f * H * kh, ox = 0.015f * H, oy = 0.015f * H;
        if (optBarraTopo()) oy += rSlot(t, 0).h + 0.014f * H;   // coracoes ficam abaixo da barra
        if (modoAtual == 0) {
            float gs0 = g_mr, gs1 = g_mg, gs2 = g_mb;
            g_mr = g_mg = g_mb = 0.22f;                       // coracoes vazios (escuros)
            for (int i = 0; i < 10; i++)
                texQuad(t->hud, ox + i * hs, oy, hs, hs, 0, 0, 9.0f / 32, 9.0f / 16);
            g_mr = gs0; g_mg = gs1; g_mb = gs2;
            int vi = (int)ceilf(vidaJog);
            for (int i = 0; i < 10; i++) {
                if (vi >= 2 * i + 2) texQuad(t->hud, ox + i * hs, oy, hs, hs, 0, 0, 9.0f / 32, 9.0f / 16);
                else if (vi == 2 * i + 1) texQuad(t->hud, ox + i * hs, oy, hs / 2, hs, 0, 0, 4.5f / 32, 9.0f / 16);
            }
        }
        {
            float esc = H / 160.0f * kh, ty = oy + (modoAtual == 0 ? hs + 3 : 0);
            char b[64];
            g_alfa = 1.0f;
            if (optMostraFps()) { snprintf(b, sizeof(b), "%d FPS", t->fps); txtRawSombra(ox, ty, b, 0xFFFFFFFFu, esc); ty += 10 * esc; }
            if (optMostraXYZ()) {
                snprintf(b, sizeof(b), "X:%.1f Y:%.1f Z:%.1f", pos[0], pos[1], pos[2]);
                txtRawSombra(ox, ty, b, 0xFFFFFFFFu, esc);
            }
            g_alfa = 0.25f + 0.75f * optOpac();
        }

        // setas (imagem original do Minecraft PE: touchgui.png)
        for (int p = P_CIMA; p <= P_PULO; p++) {
            Ret r = rBotao(t, p);
            bool press = segurando(t, p);
            if (g_gui.id) {
                static const float SX[5] = { 2, 54, 28, 80, 108 };   // cima, baixo, esq, dir, pulo
                static const float SY[5] = { 109, 109, 109, 109, 111 };
                static const float SW[5] = { 22, 22, 22, 22, 18 };
                g_mr = g_mg = g_mb = press ? 0.6f : 1.0f;
                sprite(g_gui, r.x, r.y, r.w, r.h, SX[p - P_CIMA], SY[p - P_CIMA], SW[p - P_CIMA], SW[p - P_CIMA]);
                g_mr = g_mg = g_mb = 1;
                continue;
            }
            quad(r.x, r.y, r.w, r.h, 0.55f, 0.55f, 0.55f, press ? 0.75f : 0.45f);
            moldura(r, 1, 0.8f, 0.8f, 0.8f, 0.55f);
            float cx = r.x + r.w / 2, cy = r.y + r.h / 2, q = r.w * 0.28f;
            float k = 0.12f;
            if (p == P_CIMA) triangulo(cx, cy - q, cx - q, cy + q, cx + q, cy + q, k, k, k, 0.85f);
            if (p == P_BAIXO) triangulo(cx, cy + q, cx - q, cy - q, cx + q, cy - q, k, k, k, 0.85f);
            if (p == P_ESQ) triangulo(cx - q, cy, cx + q, cy - q, cx + q, cy + q, k, k, k, 0.85f);
            if (p == P_DIR) triangulo(cx + q, cy, cx - q, cy - q, cx - q, cy + q, k, k, k, 0.85f);
            if (p == P_PULO) {
                float s = q * 0.6f;
                triangulo(cx, cy - s, cx - s, cy, cx + s, cy, k, k, k, 0.85f);
                triangulo(cx, cy + s, cx - s, cy, cx + s, cy, k, k, k, 0.85f);
            }
        }
        // pausa
        {
            Ret r = rBotao(t, P_PAUSA);
            if (g_gui.id) {
                g_mr = g_mg = g_mb = segurando(t, P_PAUSA) ? 0.6f : 1.0f;
                sprite(g_gui, r.x, r.y, r.w, r.h, 202, 66, 15, 15);
                g_mr = g_mg = g_mb = 1;
            } else {
            quad(r.x, r.y, r.w, r.h, 0.55f, 0.55f, 0.55f, 0.45f);
            moldura(r, 1, 0.8f, 0.8f, 0.8f, 0.55f);
            quad(r.x + r.w * 0.3f, r.y + r.h * 0.25f, r.w * 0.14f, r.h * 0.5f, 0.9f, 0.9f, 0.9f, 0.9f);
            quad(r.x + r.w * 0.56f, r.y + r.h * 0.25f, r.w * 0.14f, r.h * 0.5f, 0.9f, 0.9f, 0.9f, 0.9f);
            }
        }
        // barra de blocos
        {
            Ret r0 = rSlot(t, 0);
            float pitchS = r0.w;
            if (g_gui2.id) {
                sprite(g_gui2, r0.x, r0.y, pitchS * 6 * 122.0f / 120.0f, r0.h, 0, 0, 122, 22);
            } else {
                for (int i = 0; i < 6; i++) {
                    Ret r = rSlot(t, i);
                    quad(r.x, r.y, r.w, r.h, 0.05f, 0.05f, 0.05f, 0.6f);
                    moldura(r, 1, 0.45f, 0.45f, 0.45f, 0.9f);
                }
            }
            for (int i = 0; i < 6; i++) {
                Ret r = rSlot(t, i);
                if (i < 5) {
                    if (sobrevivencia()) iconeItem(t, g_inv[i].n > 0 ? g_inv[i].id : 0, g_inv[i].n, r, r.w * 0.14f, g_inv[i].dano);
                    else iconeBloco(t, barra[i], r, r.w * 0.14f);
                }
                else {
                    float d = r.w * 0.1f, cy = r.y + r.h / 2 - d / 2;
                    for (int j = 0; j < 3; j++) quad(r.x + r.w * 0.22f + j * r.w * 0.24f, cy, d, d, 0.9f, 0.9f, 0.9f, 1);
                }
            }
            Ret s = rSlot(t, sel);
            if (g_gui2.id) {
                float e = s.w * 0.1f;
                sprite(g_gui.id ? g_gui : g_gui2, s.x - e, s.y - e, s.w + 2 * e, s.h + 2 * e, 0, 22, 24, 24);
            } else moldura(s, 2, 1, 1, 1, 1);
        }
    } else {
        quad(0, 0, W, H, 0, 0, 0, 0.6f);
        Ret p = rPainel(t);
        quad(p.x, p.y, p.w, p.h, 0.2f, 0.2f, 0.2f, 0.96f);
        moldura(p, 2, 0.6f, 0.6f, 0.6f, 1);
        for (int i = 0; i < nInvItens() && !craftAberto(); i++) {
            Ret r = rInvItem(t, i);
            if (g_gui2.id) sprite(g_gui2, r.x + 1, r.y + 1, r.w - 2, r.h - 2, 0, 0, 22, 22);
            else quad(r.x + 1, r.y + 1, r.w - 2, r.h - 2, 0.1f, 0.1f, 0.1f, 0.8f);
            bool escolhido;
            if (sobrevivencia()) {
                iconeItem(t, g_inv[i].n > 0 ? g_inv[i].id : 0, g_inv[i].n, r, r.w * 0.14f, g_inv[i].dano);
                escolhido = (i == sel);
            } else {
                iconeBloco(t, INV[i], r, r.w * 0.16f);
                escolhido = (INV[i] == barra[sel]);
            }
            if (escolhido) {
                if (g_gui.id) { float e = r.w * 0.08f; sprite(g_gui, r.x - e, r.y - e, r.w + 2 * e, r.h + 2 * e, 0, 22, 24, 24); }
                else moldura(r, 2, 1, 1, 1, 1);
            } else if (sobrevivencia() && i < 5) moldura(r, 1, 0.9f, 0.8f, 0.3f, 0.8f);   // espacos da barra de blocos
        }
        if (barraNoInv()) {
            for (int i = 0; i < 5; i++) {
                Ret r = rBarraInv(t, i);
                if (g_gui2.id) sprite(g_gui2, r.x + 1, r.y + 1, r.w - 2, r.h - 2, 0, 0, 22, 22);
                else quad(r.x + 1, r.y + 1, r.w - 2, r.h - 2, 0.1f, 0.1f, 0.1f, 0.8f);
                iconeBloco(t, barra[i], r, r.w * 0.16f);
                if (i == sel) {
                    if (g_gui.id) { float e = r.w * 0.08f; sprite(g_gui, r.x - e, r.y - e, r.w + 2 * e, r.h + 2 * e, 0, 22, 24, 24); }
                    else moldura(r, 2, 1, 1, 1, 1);
                }
            }
        }
        if (sobrevivencia() && !craftAberto()) {
            float ga = g_alfa; g_alfa = 1.0f;
            float es = H / 150.0f; Ret p2 = rPainel(t);
            txtRawSombra(p2.x + 8, p2.y + 8, "Inventory", 0xFFFFFFFFu, es);
            txtRawSombra(p2.x + 8, p2.y + 8 + 10 * es, "Tap an item to swap with the selected slot", 0xFFBBBBBBu, es * 0.7f);
            g_alfa = ga;
        }
        if (sobrevivencia()) {
            float ga = g_alfa; g_alfa = 1.0f;
            Ret ab = rAba(t);
            quad(ab.x, ab.y, ab.w, ab.h, 0.3f, 0.35f, 0.6f, 1);
            moldura(ab, 1, 0.8f, 0.8f, 0.9f, 1);
            float es = H / 170.0f; const char* tx = craftAberto() ? "Items" : "Craft";
            txtRawSombra(ab.x + (ab.w - txtLarg(tx) * es) / 2, ab.y + (ab.h - 8 * es) / 2, tx, 0xFFFFFFFFu, es);
            if (craftAberto()) {
                bool mp = mesaPerto();
                Ret p2 = rPainel(t);
                float es2 = H / 150.0f;
                txtRawSombra(p2.x + 8, p2.y + 8, mp ? "Crafting Table" : "Crafting", 0xFFFFFFFFu, es2);
                txtRawSombra(p2.x + 8, p2.y + 8 + 10 * es2, mp ? "Tap a recipe to craft" : "Stand near a Crafting Table for tools", 0xFFBBBBBBu, es2 * 0.7f);
                float et = H / 190.0f;
                for (int i = 0; i < NVIS && g_scroll + i < g_nRec; i++) {
                    const Receita& rc = REC[g_scroll + i];
                    Ret r = rReceita(t, i);
                    bool ok = podeFabricar(rc, mp);
                    if (ok) quad(r.x, r.y, r.w, r.h, 0.18f, 0.38f, 0.18f, 1);
                    else quad(r.x, r.y, r.w, r.h, 0.12f, 0.12f, 0.12f, 1);
                    moldura(r, 1, ok ? 0.5f : 0.3f, ok ? 0.8f : 0.3f, ok ? 0.5f : 0.3f, 1);
                    Ret ic = { r.x + 2, r.y + 1, r.h - 2, r.h - 2 };
                    iconeItem(t, rc.res, rc.n, ic, ic.w * 0.1f);
                    float tx0 = ic.x + ic.w + 5;
                    txtRawSombra(tx0, r.y + r.h * 0.18f, nomeItem(rc.res), ok ? 0xFFFFFFFFu : 0xFF909090u, et);
                    if (rc.mesa && !mp) txtRawSombra(tx0, r.y + r.h * 0.58f, "Needs Crafting Table", 0xFF6060FFu, et * 0.7f);
                    int ni = 0; for (int k = 0; k < 3; k++) if (rc.ing[k][0]) ni++;
                    int q = 0;
                    for (int k = 0; k < 3; k++) {
                        if (!rc.ing[k][0]) continue;
                        float s = r.h - 4;
                        Ret ir = { r.x + r.w - (ni - q) * s - 2, r.y + 2, s, s };
                        iconeItem(t, rc.ing[k][0], rc.ing[k][1], ir, s * 0.08f);
                        q++;
                    }
                }
                for (int b = 0; b < 2; b++) {   // setas de rolar a lista
                    Ret r = rRolar(t, b == 1);
                    bool pode = b == 0 ? g_scroll > 0 : g_scroll < g_nRec - NVIS;
                    quad(r.x, r.y, r.w, r.h, 0.25f, 0.25f, 0.3f, pode ? 1.0f : 0.4f);
                    moldura(r, 1, 0.7f, 0.7f, 0.8f, pode ? 1.0f : 0.4f);
                    float cx = r.x + r.w / 2, cy = r.y + r.h / 2, q2 = r.w * 0.28f;
                    if (b == 0) triangulo(cx - q2, cy + q2, cx + q2, cy + q2, cx, cy - q2, 1, 1, 1, pode ? 1.0f : 0.4f);
                    else triangulo(cx - q2, cy - q2, cx + q2, cy - q2, cx, cy + q2, 1, 1, 1, pode ? 1.0f : 0.4f);
                }
            }
            g_alfa = ga;
        }
        Ret f = rFechar(t);
        quad(f.x, f.y, f.w, f.h, 0.75f, 0.2f, 0.2f, 0.9f);
        float cx = f.x + f.w / 2, cy = f.y + f.h / 2, q = f.w * 0.25f;
        float v[8] = { cx - q, cy - q, cx + q, cy + q, cx + q, cy - q, cx - q, cy + q };
        linhas(v, 4, 1);
    }

    if (t->pausado) {
        quad(0, 0, W, H, 0, 0, 0, 0.55f);
        float q = 0.1f * H;
        triangulo(W / 2 - q * 0.7f, H / 2 - q, W / 2 - q * 0.7f, H / 2 + q, W / 2 + q, H / 2, 1, 1, 1, 0.9f);
    }

fim_hud:
    g_alfa = 1.0f;
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glDisable(GL_BLEND);
}

// ---------------------------------------------------------------- particulas (pedacinhos do bloco quebrado)
struct Part { bool vivo; float p[3], v[3], vida, tam, u0, v0; unsigned cor; };
#define MAXPART 80
static Part g_part[MAXPART];
static void particulasQuebra(unsigned char id, int bx, int by, int bz) {
    if (!optParticulas()) return;
    unsigned cor; int tile = textura(id, 1, false, &cor);
    int n = 0;
    for (int i = 0; i < MAXPART && n < 10; i++) {
        if (g_part[i].vivo) continue;
        Part& q = g_part[i]; n++;
        q.vivo = true;
        q.p[0] = bx + 0.15f + (rand() % 70) / 100.0f; q.p[1] = by + 0.15f + (rand() % 70) / 100.0f; q.p[2] = bz + 0.15f + (rand() % 70) / 100.0f;
        q.v[0] = ((rand() % 200) - 100) / 50.0f; q.v[1] = 1.0f + (rand() % 100) / 50.0f; q.v[2] = ((rand() % 200) - 100) / 50.0f;
        q.vida = 0.5f + (rand() % 60) / 100.0f; q.tam = 0.07f + (rand() % 60) / 1000.0f;
        q.u0 = ((tile & 15) + (rand() % 3) * 0.25f) / TILES; q.v0 = ((tile >> 4) + (rand() % 3) * 0.25f) / TILES;
        q.cor = cor;
    }
}
static void particulasAtualizar(float dt) {
    for (int i = 0; i < MAXPART; i++) {
        Part& q = g_part[i];
        if (!q.vivo) continue;
        q.vida -= dt;
        if (q.vida <= 0) { q.vivo = false; continue; }
        q.v[1] -= 18.0f * dt;
        float nx = q.p[0] + q.v[0] * dt, ny = q.p[1] + q.v[1] * dt, nz = q.p[2] + q.v[2] * dt;
        if (solido((int)floorf(nx), (int)floorf(ny), (int)floorf(nz))) { q.v[0] *= 0.3f; q.v[2] *= 0.3f; if (q.v[1] < 0) q.v[1] = 0; continue; }
        q.p[0] = nx; q.p[1] = ny; q.p[2] = nz;
    }
}
static void particulasDesenhar() {
    static std::vector<Vertice> v;
    v.clear();
    float yr = yaw * PI / 180.0f, rx = cosf(yr), rz = sinf(yr);
    for (int i = 0; i < MAXPART; i++) {
        const Part& q = g_part[i];
        if (!q.vivo) continue;
        float s = q.tam;
        float xs[4] = { q.p[0] - rx * s, q.p[0] + rx * s, q.p[0] - rx * s, q.p[0] + rx * s };
        float zs[4] = { q.p[2] - rz * s, q.p[2] + rz * s, q.p[2] - rz * s, q.p[2] + rz * s };
        float ys[4] = { q.p[1] - s, q.p[1] - s, q.p[1] + s, q.p[1] + s };
        float us[4] = { q.u0, q.u0 + 0.25f / TILES, q.u0, q.u0 + 0.25f / TILES };
        float vs[4] = { q.v0 + 0.25f / TILES, q.v0 + 0.25f / TILES, q.v0, q.v0 };
        static const int ord[6] = { 0, 1, 2, 2, 1, 3 };
        for (int k = 0; k < 6; k++) {
            int c = ord[k]; Vertice w;
            w.x = xs[c]; w.y = ys[c]; w.z = zs[c]; w.u = us[c]; w.v = vs[c];
            w.cor[0] = (unsigned char)(210 * (q.cor & 255) / 255); w.cor[1] = (unsigned char)(210 * ((q.cor >> 8) & 255) / 255);
            w.cor[2] = (unsigned char)(210 * ((q.cor >> 16) & 255) / 255); w.cor[3] = 255;
            v.push_back(w);
        }
    }
    if (v.empty()) return;
    glDisable(GL_CULL_FACE);
    glVertexPointer(3, GL_FLOAT, sizeof(Vertice), &v[0].x);
    glTexCoordPointer(2, GL_FLOAT, sizeof(Vertice), &v[0].u);
    glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(Vertice), v[0].cor);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)v.size());
    glEnable(GL_CULL_FACE);
}

// ---------------------------------------------------------------- nuvens (mapa do clouds.png do PSP)
static unsigned char g_nuv[256 * 256];
static void nuvensCarregar() {
    std::vector<unsigned char> raw;
    int w = 0, h = 0, n = 0;
    unsigned char* p = 0;
    if (readAsset("environment/clouds.png", raw) && !raw.empty()) p = stbi_load_from_memory(&raw[0], (int)raw.size(), &w, &h, &n, 4);
    if (p && w == 256 && h == 256) { for (int i = 0; i < 256 * 256; i++) g_nuv[i] = p[i * 4 + 3] > 128; stbi_image_free(p); return; }
    if (p) stbi_image_free(p);
    for (int j = 0; j < 256; j++)   // sem o arquivo: manchas aleatorias
        for (int i = 0; i < 256; i++) {
            unsigned hsh = (unsigned)((i >> 2) * 73856093u ^ (j >> 2) * 19349663u); hsh ^= hsh >> 13; hsh *= 0x5bd1e995u; hsh ^= hsh >> 15;
            g_nuv[j * 256 + i] = (hsh & 7) < 2;
        }
}
struct NV { float x, y, z; unsigned char c[4]; };
static void nuvensDesenhar() {
    int modo = optNuvens();
    if (!modo) return;
    static std::vector<NV> v;
    v.clear();
    const float CS = 12.0f, Y0 = 110.0f, ESP = 4.0f;
    float off = (float)fmod(agora() * 0.6, 256.0 * CS);
    int R = modo == 2 ? 6 : 8;
    int ci = (int)floorf((pos[0] + off) / CS), cj = (int)floorf(pos[2] / CS);
    for (int j = cj - R; j <= cj + R; j++)
        for (int i = ci - R; i <= ci + R; i++) {
            if (!g_nuv[(j & 255) * 256 + (i & 255)]) continue;
            float x0 = i * CS - off, z0 = j * CS, x1 = x0 + CS, z1 = z0 + CS;
            float dx = x0 + CS / 2 - pos[0], dz = z0 + CS / 2 - pos[2];
            float f = 1.0f - sqrtf(dx * dx + dz * dz) / (R * CS); if (f <= 0) continue;
            unsigned char a = (unsigned char)(215 * (f > 0.5f ? 1.0f : f * 2));
            float ya = Y0, yb = Y0 + (modo == 2 ? ESP : 0);
            #define NQ(c0,x_a,y_a,z_a,x_b,y_b,z_b,x_c,y_c,z_c,x_d,y_d,z_d) { \
                NV q[4] = { {x_a,y_a,z_a,{c0,c0,c0,a}}, {x_b,y_b,z_b,{c0,c0,c0,a}}, {x_c,y_c,z_c,{c0,c0,c0,a}}, {x_d,y_d,z_d,{c0,c0,c0,a}} }; \
                static const int o_[6] = { 0, 1, 2, 2, 1, 3 }; for (int k_ = 0; k_ < 6; k_++) v.push_back(q[o_[k_]]); }
            NQ(255, x0,yb,z0, x1,yb,z0, x0,yb,z1, x1,yb,z1)                       // topo (ou o unico plano)
            if (modo == 2) {
                NQ(190, x0,ya,z0, x0,ya,z1, x1,ya,z0, x1,ya,z1)                   // base
                if (!g_nuv[(j & 255) * 256 + ((i + 1) & 255)]) NQ(225, x1,ya,z0, x1,ya,z1, x1,yb,z0, x1,yb,z1)
                if (!g_nuv[(j & 255) * 256 + ((i - 1) & 255)]) NQ(225, x0,ya,z1, x0,ya,z0, x0,yb,z1, x0,yb,z0)
                if (!g_nuv[((j + 1) & 255) * 256 + (i & 255)]) NQ(210, x1,ya,z1, x0,ya,z1, x1,yb,z1, x0,yb,z1)
                if (!g_nuv[((j - 1) & 255) * 256 + (i & 255)]) NQ(210, x0,ya,z0, x1,ya,z0, x0,yb,z0, x1,yb,z0)
            }
            #undef NQ
        }
    if (v.empty()) return;
    glDisable(GL_FOG);
    glDisable(GL_TEXTURE_2D);
    glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    glDisable(GL_CULL_FACE);
    glDisable(GL_ALPHA_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    glVertexPointer(3, GL_FLOAT, sizeof(NV), &v[0].x);
    glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(NV), v[0].c);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)v.size());
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glEnable(GL_CULL_FACE);
    glEnable(GL_TEXTURE_2D);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glEnable(GL_FOG);
}

// sol, lua e estrelas (desenhados so com a rotacao da camera, bem longe)
static void ceuDesenhar() {
    static float estr[90][3];
    static bool ini = false;
    if (!ini) {
        ini = true;
        unsigned r = 12345u;
        for (int i = 0; i < 90; i++) {
            float v[3];
            for (int k = 0; k < 3; k++) { r = r * 1103515245u + 12345u; v[k] = ((r >> 16) & 0x7FFF) / 16383.5f - 1.0f; }
            float n = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); if (n < 0.2f) { v[0] = 1; v[1] = 0; v[2] = 0; n = 1; }
            for (int k = 0; k < 3; k++) estr[i][k] = v[k] / n * 90.0f;
        }
    }
    glDisable(GL_FOG); glDisable(GL_TEXTURE_2D); glDisable(GL_CULL_FACE); glDisable(GL_ALPHA_TEST);
    glDisable(GL_DEPTH_TEST);
    glDisableClientState(GL_TEXTURE_COORD_ARRAY); glDisableClientState(GL_COLOR_ARRAY);
    glEnableClientState(GL_VERTEX_ARRAY);
    glPushMatrix();
    glRotatef(g_dia * 360.0f, 0, 0, 1);
    float noite = 1.0f - luzDia();
    if (noite > 0.05f) {
        glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glColor4f(1, 1, 1, noite);
        glPointSize(2.0f);
        glVertexPointer(3, GL_FLOAT, 0, &estr[0][0]);
        glDrawArrays(GL_POINTS, 0, 90);
        glDisable(GL_BLEND);
    }
    static const float sq[4][3] = { { 100, -1, -1 }, { 100, 1, -1 }, { 100, -1, 1 }, { 100, 1, 1 } };
    for (int astro = 0; astro < 2; astro++) {
        float r = astro == 0 ? 14.0f : 10.0f, sg = astro == 0 ? 1.0f : -1.0f;
        float q[12];
        for (int i = 0; i < 4; i++) { q[i * 3] = sq[i][0] * sg; q[i * 3 + 1] = sq[i][1] * r; q[i * 3 + 2] = sq[i][2] * r; }
        if (astro == 0) glColor4f(1.0f, 0.95f, 0.6f, 1.0f); else glColor4f(0.85f, 0.88f, 0.95f, 1.0f);
        glVertexPointer(3, GL_FLOAT, 0, q);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    }
    glPopMatrix();
    glColor4f(1, 1, 1, 1);
    glEnable(GL_FOG);
}

// escurece a tela de noite (cobre o mundo todo com um azul escuro transparente)
static void noiteDesenhar() {
    float a = (1.0f - luzDia()) * 0.78f;
    if (a < 0.01f) return;
    glDisable(GL_FOG); glDisable(GL_TEXTURE_2D); glDisable(GL_CULL_FACE); glDisable(GL_ALPHA_TEST);
    glDisable(GL_DEPTH_TEST);
    glDisableClientState(GL_TEXTURE_COORD_ARRAY); glDisableClientState(GL_COLOR_ARRAY);
    glEnableClientState(GL_VERTEX_ARRAY);
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity();
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(0.02f, 0.03f, 0.12f, a);
    static const float q[8] = { -1, -1, 1, -1, -1, 1, 1, 1 };
    glVertexPointer(2, GL_FLOAT, 0, q);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glDisable(GL_BLEND);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION); glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glColor4f(1, 1, 1, 1);
    glEnable(GL_DEPTH_TEST); glEnable(GL_CULL_FACE); glEnable(GL_TEXTURE_2D);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY); glEnableClientState(GL_COLOR_ARRAY);
    glEnable(GL_FOG);
}

static void desenhar(Tela* t, bool comHud) {
    float olhoY = pos[1] + ALTURA_OLHOS;
    bool sub = isLiquidId(bloco((int)floorf(pos[0]), (int)floorf(olhoY), (int)floorf(pos[2])));
    float ceu[4]; corCeu(ceu);
    float mar[4] = { 0.08f, 0.2f, 0.55f, 1.0f };
    const float* cl = sub ? mar : ceu;
    glClearColor(cl[0], cl[1], cl[2], 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    if (sub) {
        glEnable(GL_FOG);
        glFogf(GL_FOG_MODE, GL_LINEAR);
        glFogf(GL_FOG_START, 0.0f);
        glFogf(GL_FOG_END, 18.0f);
        glFogfv(GL_FOG_COLOR, mar);
    } else {   // neblina de distancia: esconde os pedacos do mapa que aparecem ao longe
        static const float limF[4] = { 24, 40, 64, 120 };
        float fim = limF[optDist()];
        glEnable(GL_FOG);
        glFogf(GL_FOG_MODE, GL_LINEAR);
        glFogf(GL_FOG_START, fim * 0.55f);
        glFogf(GL_FOG_END, fim);
        glFogfv(GL_FOG_COLOR, ceu);
    }

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    diagMarca(20);
    g_tp = optTerceira();
    float cam[3] = { pos[0], olhoY, pos[2] }, camYaw = yaw, camPitch = pitch;
    if (g_tp) {   // camera atras (1) ou na frente (2); para antes de entrar em um bloco
        float yr0 = yaw * PI / 180.0f, pr0 = pitch * PI / 180.0f, sg = g_tp == 1 ? -1.0f : 1.0f;
        float dd[3] = { sinf(yr0) * cosf(pr0) * sg, sinf(pr0) * sg, -cosf(yr0) * cosf(pr0) * sg };
        float dist = 0;
        for (float d = 0.1f; d <= 3.5f; d += 0.1f) {
            if (solido((int)floorf(pos[0] + dd[0] * d), (int)floorf(olhoY + dd[1] * d), (int)floorf(pos[2] + dd[2] * d))) break;
            dist = d;
        }
        if (dist > 0.3f) dist -= 0.2f;
        for (int i = 0; i < 3; i++) cam[i] += dd[i] * dist;
        if (g_tp == 2) { camYaw = yaw + 180.0f; camPitch = -pitch; }
    } else if (optBalanco() && g_bobAmt > 0.01f) {
        float s = sinf(g_bobFase);
        glTranslatef(s * g_bobAmt * 0.02f, 0, 0);
        glRotatef(s * g_bobAmt * 0.8f, 0, 0, 1);
    }
    glRotatef(-camPitch, 1, 0, 0);
    glRotatef(camYaw, 0, 1, 0);
    if (!sub) ceuDesenhar();
    glTranslatef(-cam[0], -cam[1], -cam[2]);

    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glEnable(GL_ALPHA_TEST);
    glAlphaFunc(GL_GREATER, 0.5f);
    glEnable(GL_CULL_FACE);
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, t->atlas);
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glEnableClientState(GL_COLOR_ARRAY);

    float yr = yaw * PI / 180.0f;
    float fx = sinf(yr), fz = -cosf(yr);
    for (int cx = 0; cx < CHUNKS; cx++)
        for (int cz = 0; cz < CHUNKS; cz++) {
            std::vector<Vertice>& m = malha[cx][cz];
            if (m.empty()) continue;
            // pula pedacos que ficam atras de voce (se nao estiver olhando para baixo)
            float ddx = cx * 16 + 8 - pos[0], ddz = cz * 16 + 8 - pos[2];
            if (!g_tp && pitch < 50 && pitch > -50 && ddx * fx + ddz * fz < -12) continue;
            { static const float lim[4] = { 24, 40, 64, 120 };
              if (sqrtf(ddx * ddx + ddz * ddz) > lim[optDist()] + 12) continue; }
            glVertexPointer(3, GL_FLOAT, sizeof(Vertice), &m[0].x);
            glTexCoordPointer(2, GL_FLOAT, sizeof(Vertice), &m[0].u);
            glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(Vertice), m[0].cor);
            glDrawArrays(GL_TRIANGLES, 0, (GLsizei)m.size());
        }

    // itens soltos e criaturas
    diagMarca(21);
    dropsDesenhar(t->atlas);
    diagMarca(22);
    mobsDesenhar();
    diagMarca(23);
    if (g_tp && comHud) jogadorDesenhar();
    glBindTexture(GL_TEXTURE_2D, t->atlas);
    particulasDesenhar();
    diagMarca(24);

    // agua: translucida, desenhada depois do resto
    glDisable(GL_ALPHA_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    for (int cx = 0; cx < CHUNKS; cx++)
        for (int cz = 0; cz < CHUNKS; cz++) {
            std::vector<Vertice>& m = malhaAgua[cx][cz];
            if (m.empty()) continue;
            float ddx = cx * 16 + 8 - pos[0], ddz = cz * 16 + 8 - pos[2];
            if (!g_tp && pitch < 50 && pitch > -50 && ddx * fx + ddz * fz < -12) continue;
            glVertexPointer(3, GL_FLOAT, sizeof(Vertice), &m[0].x);
            glTexCoordPointer(2, GL_FLOAT, sizeof(Vertice), &m[0].u);
            glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(Vertice), m[0].cor);
            glDrawArrays(GL_TRIANGLES, 0, (GLsizei)m.size());
        }
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    diagMarca(25);
    if (!sub) nuvensDesenhar();
    noiteDesenhar();
    if (!g_tochas.empty() && !sub) {   // luz das tochas: soma o brilho quente por cima (escuro dos lugares fechados e da noite)
        glDisable(GL_FOG);
        glEnable(GL_ALPHA_TEST);
        glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE);
        glDepthMask(GL_FALSE);
        glBindTexture(GL_TEXTURE_2D, t->atlas);
        for (int cx = 0; cx < CHUNKS; cx++)
            for (int cz = 0; cz < CHUNKS; cz++) {
                float ddx = cx * 16 + 8 - pos[0], ddz = cz * 16 + 8 - pos[2];
                if (!g_tp && pitch < 50 && pitch > -50 && ddx * fx + ddz * fz < -12) continue;
                if (ddx * ddx + ddz * ddz > 70.0f * 70.0f) continue;
                for (int qual = 0; qual < 2; qual++) {
                    if (qual == 1 && luzDia() >= 0.7f) break;   // ao ar livre so de noite
                    std::vector<Vertice>& m = qual == 0 ? malhaLuz[cx][cz] : malhaLuzS[cx][cz];
                    if (m.empty()) continue;
                    glVertexPointer(3, GL_FLOAT, sizeof(Vertice), &m[0].x);
                    glTexCoordPointer(2, GL_FLOAT, sizeof(Vertice), &m[0].u);
                    glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(Vertice), m[0].cor);
                    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)m.size());
                }
            }
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
        glDisable(GL_ALPHA_TEST);
        glEnable(GL_FOG);
    }
    diagMarca(26);

    // rachaduras no bloco que esta sendo quebrado
    if (g_mProg > 0.03f && g_mx >= 0 && sobrevivencia() && comHud) {
        int est = (int)(g_mProg * 10.0f); if (est > 9) est = 9;
        float u0 = est / 16.0f + 0.002f, u1 = (est + 1) / 16.0f - 0.002f, v0 = 15.0f / 16 + 0.002f, v1 = 1.0f - 0.002f;
        float e = 0.004f, x0 = g_mx - e, y0 = g_my - e, z0 = g_mz - e, x1 = g_mx + 1 + e, y1 = g_my + 1 + e, z1 = g_mz + 1 + e;
        const float P[6][4][3] = {
            { { x0,y0,z1 }, { x1,y0,z1 }, { x0,y1,z1 }, { x1,y1,z1 } },
            { { x1,y0,z1 }, { x1,y0,z0 }, { x1,y1,z1 }, { x1,y1,z0 } },
            { { x1,y0,z0 }, { x0,y0,z0 }, { x1,y1,z0 }, { x0,y1,z0 } },
            { { x0,y0,z0 }, { x0,y0,z1 }, { x0,y1,z0 }, { x0,y1,z1 } },
            { { x0,y1,z1 }, { x1,y1,z1 }, { x0,y1,z0 }, { x1,y1,z0 } },
            { { x0,y0,z0 }, { x1,y0,z0 }, { x0,y0,z1 }, { x1,y0,z1 } } };
        const float uv[8] = { u0, v1, u1, v1, u0, v0, u1, v0 };
        glDisableClientState(GL_COLOR_ARRAY);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);
        glDisable(GL_ALPHA_TEST);
        glDisable(GL_CULL_FACE);
        glColor4f(1, 1, 1, 0.9f);
        glTexCoordPointer(2, GL_FLOAT, 0, uv);
        for (int f = 0; f < 6; f++) {
            glVertexPointer(3, GL_FLOAT, 0, P[f]);
            glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
        }
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
        glEnable(GL_ALPHA_TEST);
        glEnable(GL_CULL_FACE);
        glEnableClientState(GL_COLOR_ARRAY);
        glColor4f(1, 1, 1, 1);
    }

    // contorno do bloco mirado
    Alvo a = mirar();
    if (a.ok && !t->inventario && optContorno() && comHud) {
        float e = 0.003f, x0 = a.x - e, y0 = a.y - e, z0 = a.z - e;
        float x1 = a.x + 1 + e, y1 = a.y + 1 + e, z1 = a.z + 1 + e;
        float v[72] = {
            x0,y0,z0, x1,y0,z0,  x1,y0,z0, x1,y0,z1,  x1,y0,z1, x0,y0,z1,  x0,y0,z1, x0,y0,z0,
            x0,y1,z0, x1,y1,z0,  x1,y1,z0, x1,y1,z1,  x1,y1,z1, x0,y1,z1,  x0,y1,z1, x0,y1,z0,
            x0,y0,z0, x0,y1,z0,  x1,y0,z0, x1,y1,z0,  x1,y0,z1, x1,y1,z1,  x0,y0,z1, x0,y1,z1 };
        glDisable(GL_TEXTURE_2D);
        glDisableClientState(GL_TEXTURE_COORD_ARRAY);
        glDisableClientState(GL_COLOR_ARRAY);
        glLineWidth(2);
        glColor4f(0, 0, 0, 1);
        glVertexPointer(3, GL_FLOAT, 0, v);
        glDrawArrays(GL_LINES, 0, 24);
    }

    diagMarca(27);
    if (comHud) desenharHud(t);
    diagMarca(28);

    t->quadros++;
    double decorrido = agora() - t->inicio;
    if (decorrido >= 1.0) {
        t->fps = (int)(t->quadros / decorrido + 0.5);
        t->quadros = 0;
        t->inicio = agora();
    }
}

// ---- ligacao entre os menus e o jogo
#ifndef AWINDOW_FLAG_KEEP_SCREEN_ON
#define AWINDOW_FLAG_KEEP_SCREEN_ON 0x00000080
#endif
static android_app* g_app = 0;
static WInfo g_pendente;
static bool g_temPendente = false, g_pendenteNovo = false;

static void hookJogar(const WInfo& w, bool novo) { g_pendente = w; g_pendenteNovo = novo; g_temPendente = true; }
static void hookSair() { if (pronto) salvarMundo(caminhoSave); pronto = false; }
static void hookTeclado(bool mostrar) {
    if (!g_app || !g_app->activity) return;
    if (mostrar) ANativeActivity_showSoftInput(g_app->activity, ANATIVEACTIVITY_SHOW_SOFT_INPUT_FORCED);
    else ANativeActivity_hideSoftInput(g_app->activity, 0);
}

static Tela* g_telaCarga = 0;
static void telaCarga(float f) {   // fundo, texto e barra verde de progresso
    if (!g_telaCarga) return;
    if (f < 0) f = 0; if (f > 1) f = 1;
    uiComeco();
    fundo(0.016f);
    rect(0, 0, VW, VH, 0x90000000u);
    txtCentro(VW / 2, VH / 2 - 12, "Generating level...", C_WHITE);
    float bw = 100, bh = 4, bx = VW / 2 - bw / 2, by = VH / 2 + 2;
    rect(bx - 1, by - 1, bw + 2, bh + 2, 0xFF000000u);
    rect(bx, by, bw, bh, 0xFF505050u);
    rect(bx, by, bw * f, bh, 0xFF40E040u);
    uiFim();
    eglSwapBuffers(g_telaCarga->display, g_telaCarga->surface);
}

static void abrirMundo(Tela* t) {
    g_diagFn[0] = (unsigned long)&addFace; g_diagFn[1] = (unsigned long)&addCruz; g_diagFn[2] = (unsigned long)&textura;
    g_diagFn[3] = (unsigned long)&planta; g_diagFn[4] = (unsigned long)&construirChunk;
    g_diagAtivo = true; g_diagQuadros = 0; diagMarca(1);
    g_telaCarga = t;
    g_progresso = telaCarga;
    telaCarga(0.0f);

    const WInfo& w = g_pendente;
    caminhoMundo(w.id, caminhoSave, sizeof(caminhoSave));
    modoAtual = w.modo;
    memset(&mundo, 0, sizeof(mundo));
    survivalReiniciar();
    g_mProg = 0; g_mx = -1;
    for (int c = 0; c < CHUNKS; c++) for (int d = 0; d < CHUNKS; d++) { malha[c][d].clear(); malhaAgua[c][d].clear(); }
    folhasBonitas = (g_opt[2][2] == 2) ? 1 : 0;
    sel = 0;
    barra[0] = BLOCK_GRASS; barra[1] = BLOCK_DIRT; barra[2] = BLOCK_STONE; barra[3] = BLOCK_SAND; barra[4] = BLOCK_LOG;
    bool ok = !g_pendenteNovo && carregarMundo(caminhoSave);
    if (ok) telaCarga(0.7f);
    if (!ok) {
   
