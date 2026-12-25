// survival.h - sobrevivencia: inventario com quantidades, dureza dos blocos, itens soltos no chao (drops).
// Incluido pelo main.cpp antes do mobs.h.
#ifndef SURVIVAL_H
#define SURVIVAL_H

// onde esta o desenho de cada item em gui_blocks.png (quadradinho de 16x16)
static bool itemSprite(int id, float* sx, float* sy) {
    if (id >= ITEM_FERR0 && id < ITEM_FERR0 + 16) {
        static const short T[16][2] = {
            { 64, 448 }, { 96, 448 }, { 112, 448 }, { 400, 448 },      // madeira
            { 144, 448 }, { 160, 448 }, { 176, 448 }, { 416, 448 },    // pedra
            { 208, 448 }, { 224, 448 }, { 240, 448 }, { 288, 432 },    // ferro
            { 256, 448 }, { 272, 448 }, { 288, 448 }, { 432, 448 } };  // diamante
        *sx = T[id - ITEM_FERR0][0]; *sy = T[id - ITEM_FERR0][1]; return true;
    }
    switch (id) {
        case ITEM_GRAVETO:  *sx = 80;  *sy = 448; return true;
        case ITEM_LINGOTE:  *sx = 352; *sy = 432; return true;
        case ITEM_PENA:     *sx = 80;  *sy = 464; return true;
        case ITEM_COURO:    *sx = 112; *sy = 464; return true;
        case ITEM_POLVORA:  *sx = 64;  *sy = 480; return true;
        case ITEM_CARVAO:   *sx = 0;   *sy = 464; return true;
        case ITEM_DIAMANTE: *sx = 400; *sy = 432; return true;
        case ITEM_OSSO:     *sx = 496; *sy = 464; return true;
        case ITEM_FLECHA:   *sx = 480; *sy = 448; return true;
        case ITEM_FIO:      *sx = 464; *sy = 448; return true;
        case ITEM_OURO:     *sx = 336; *sy = 432; return true;
        case ITEM_BIFE_C:   *sx = 0;   *sy = 448; return true;
        case ITEM_BIFE:     *sx = 16;  *sy = 448; return true;
        case ITEM_FRANGO_C: *sx = 32;  *sy = 448; return true;
        case ITEM_FRANGO:   *sx = 48;  *sy = 448; return true;
        case ITEM_PORCO_C:  *sx = 448; *sy = 432; return true;
        case ITEM_PORCO:    *sx = 16;  *sy = 448; return true;
    }
    return false;
}

struct Pilha { int id; int n; int dano; };      // id 0 = espaco vazio; dano = desgaste da ferramenta
#define NSLOT 36
#define PILHA_MAX 64
static Pilha g_inv[NSLOT];            // os 5 primeiros sao a barra de blocos

static bool sobrevivencia() { return modoAtual == 0; }

// numero de blocos/itens que o espaco da barra tem na mao (0 = nada)
static int idNaMao() {
    if (!sobrevivencia()) return barra[sel];
    return g_inv[sel].n > 0 ? g_inv[sel].id : 0;
}

// coloca no inventario. devolve quantos NAO couberam
static bool ehFerr(int id) { return id >= ITEM_FERR0 && id < ITEM_FERR0 + 16; }
static int ferrMat(int id)  { return (id - ITEM_FERR0) >> 2; }      // 0 madeira 1 pedra 2 ferro 3 diamante
static int ferrTipo(int id) { return (id - ITEM_FERR0) & 3; }       // 0 picareta 1 pa 2 machado 3 espada
static const int DURAB[4] = { 59, 131, 250, 1561 };
static int pilhaMax(int id) { return ehFerr(id) ? 1 : PILHA_MAX; }

static int invAdd(int id, int n) {
    int mx = pilhaMax(id);
    for (int i = 0; i < NSLOT && n > 0; i++)
        if (g_inv[i].id == id && g_inv[i].n > 0 && g_inv[i].n < mx) {
            int c = mx - g_inv[i].n; if (c > n) c = n;
            g_inv[i].n += c; n -= c;
        }
    for (int i = 0; i < NSLOT && n > 0; i++)
        if (g_inv[i].n <= 0) {
            int c = n > mx ? mx : n;
            g_inv[i].id = id; g_inv[i].n = c; g_inv[i].dano = 0; n -= c;
        }
    return n;
}
static int invContar(int id) { int t = 0; for (int i = 0; i < NSLOT; i++) if (g_inv[i].id == id && g_inv[i].n > 0) t += g_inv[i].n; return t; }
static void invTirar(int id, int n) {
    for (int i = NSLOT - 1; i >= 0 && n > 0; i--)
        if (g_inv[i].id == id && g_inv[i].n > 0) {
            int c = g_inv[i].n < n ? g_inv[i].n : n;
            g_inv[i].n -= c; n -= c;
            if (g_inv[i].n <= 0) { g_inv[i].id = 0; g_inv[i].n = 0; g_inv[i].dano = 0; }
        }
}
static bool invCabe(int id, int n) {   // cabe no inventario?
    int mx = pilhaMax(id), livre = 0;
    for (int i = 0; i < NSLOT; i++) {
        if (g_inv[i].n <= 0) livre += mx;
        else if (g_inv[i].id == id) livre += mx - g_inv[i].n;
    }
    return livre >= n;
}

static void invGastar(int slot) {
    if (g_inv[slot].n > 0 && --g_inv[slot].n <= 0) { g_inv[slot].id = 0; g_inv[slot].n = 0; g_inv[slot].dano = 0; }
}

// quanto tempo (em "unidades de dureza") cada bloco demora. Sem ferramentas: dureza * 1,5 s
static float dureza(unsigned char id) {
    if (ehTocha(id)) return 0.0f;
    switch (id) {
        case BLOCK_LEAVES: return 0.2f;
        case BLOCK_SNOW_BLOCK: return 0.2f;
        case BLOCK_DIRT: case BLOCK_SAND: case BLOCK_ICE: return 0.5f;
        case BLOCK_GRAVEL: case BLOCK_GRASS: case BLOCK_CLAY: return 0.6f;
        case BLOCK_CACTUS: return 0.4f;
        case BLOCK_GLASS: return 0.3f;
        case BLOCK_SANDSTONE: case BLOCK_WOOL: return 0.8f;
        case BLOCK_STONE: return 1.5f;
        case BLOCK_COBBLESTONE: case BLOCK_LOG: case BLOCK_PLANKS: case BLOCK_STONE_BRICKS: return 2.0f;
        case BLOCK_IRON_BLOCK: case BLOCK_GOLD_BLOCK: case BLOCK_DIAMOND_BLOCK: case BLOCK_COAL_BLOCK: return 4.0f;
        case BLOCK_CRAFTING_TABLE: return 2.5f;
        case BLOCK_CHEST: return 2.5f;
        case BLOCK_FURNACE: case BLOCK_FURNACE_LIT: return 3.5f;
        case BLOCK_ORE_COAL: case BLOCK_ORE_IRON: case BLOCK_ORE_GOLD: case BLOCK_ORE_DIAMOND:
        case BLOCK_ORE_REDSTONE: case BLOCK_ORE_LAPIS: return 3.0f;
        default: return 1.0f;
    }
}

// o que o bloco solta quando quebrado (0 = nada)
static int dropDoBloco(unsigned char id) {
    if (ehTocha(id)) return BLOCK_TORCH;
    switch (id) {
        case BLOCK_GRASS: return BLOCK_DIRT;
        case BLOCK_STONE: return BLOCK_COBBLESTONE;
        case BLOCK_LEAVES: case BLOCK_ICE: case BLOCK_SNOW_BLOCK: case BLOCK_GLASS: return 0;
        case BLOCK_ORE_COAL: return ITEM_CARVAO;
        case BLOCK_FURNACE_LIT: return BLOCK_FURNACE;
        case BLOCK_ORE_DIAMOND: return ITEM_DIAMANTE;
        default: return id;
    }
}

// ---------------------------------------------------------------- ferramentas
static int ferrMao() {   // ferramenta na mao (0 = nenhuma)
    if (!sobrevivencia() || g_inv[sel].n <= 0 || !ehFerr(g_inv[sel].id)) return 0;
    return g_inv[sel].id;
}
// qual ferramenta e a certa para o bloco: 0 picareta, 1 pa, 2 machado, -1 nenhuma
static int blocoFerr(unsigned char id) {
    switch (id) {
        case BLOCK_STONE: case BLOCK_COBBLESTONE: case BLOCK_SANDSTONE: case BLOCK_ICE:
        case BLOCK_STONE_BRICKS: case BLOCK_IRON_BLOCK: case BLOCK_GOLD_BLOCK: case BLOCK_DIAMOND_BLOCK: case BLOCK_COAL_BLOCK:
        case BLOCK_ORE_COAL: case BLOCK_ORE_IRON: case BLOCK_ORE_GOLD: case BLOCK_ORE_DIAMOND:
        case BLOCK_ORE_REDSTONE: case BLOCK_ORE_LAPIS: case BLOCK_FURNACE: case BLOCK_FURNACE_LIT: return 0;
        case BLOCK_DIRT: case BLOCK_GRASS: case BLOCK_SAND: case BLOCK_GRAVEL: case BLOCK_CLAY:
        case BLOCK_SNOW_BLOCK: return 1;
        case BLOCK_LOG: case BLOCK_PLANKS: case BLOCK_CRAFTING_TABLE: case BLOCK_CHEST: return 2;
        default: return -1;
    }
}
// material minimo da picareta para o bloco soltar algo (-1 = qualquer mao)
static int blocoMatMin(unsigned char id) {
    switch (id) {
        case BLOCK_STONE: case BLOCK_COBBLESTONE: case BLOCK_SANDSTONE: case BLOCK_ORE_COAL: case BLOCK_FURNACE: case BLOCK_FURNACE_LIT:
        case BLOCK_STONE_BRICKS: case BLOCK_COAL_BLOCK: return 0;
        case BLOCK_ORE_IRON: case BLOCK_ORE_LAPIS: case BLOCK_IRON_BLOCK: case BLOCK_GOLD_BLOCK: case BLOCK_DIAMOND_BLOCK: return 1;
        case BLOCK_ORE_GOLD: case BLOCK_ORE_DIAMOND: case BLOCK_ORE_REDSTONE: return 2;
        default: return -1;
    }
}
static bool colheita(unsigned char id) {   // o bloco solta item com a mao atual?
    int mn = blocoMatMin(id);
    if (mn < 0) return true;
    int m = ferrMao();
    return m && ferrTipo(m) == 0 && ferrMat(m) >= mn;
}
static float velFerr(unsigned char id) {
    int m = ferrMao();
    if (!m) return 1.0f;
    if (ferrTipo(m) == blocoFerr(id)) { static const float v[4] = { 2, 4, 6, 8 }; return v[ferrMat(m)]; }
    return 1.0f;
}
static void ferrDesgaste(int q) {
    if (!ferrMao()) return;
    Pilha& p = g_inv[sel];
    p.dano += q;
    if (p.dano >= DURAB[ferrMat(p.id)]) {
        p.id = 0; p.n = 0; p.dano = 0;
        somTocar("random.pop", 0.8f, 0.6f, CAT_JOGADOR);
    }
}
static float danoArma() {   // dano de um golpe em um mob (gasta a ferramenta)
    int m = ferrMao();
    if (!m) return 1.0f;
    static const float base[4] = { 3, 2, 4, 5 };
    float d = base[ferrTipo(m)] + ferrMat(m);
    ferrDesgaste(ferrTipo(m) == 3 ? 1 : 2);
    return d;
}

// ---------------------------------------------------------------- receitas
struct Receita { int res, n; int ing[3][2]; bool mesa; };
#define MAXREC 40
static Receita REC[MAXREC];
static int g_nRec = 0;
static void receitasIniciar() {
    if (g_nRec) return;
    Receita b[4] = {
        { BLOCK_PLANKS, 4, { { BLOCK_LOG, 1 }, { 0, 0 }, { 0, 0 } }, false },
        { ITEM_GRAVETO, 4, { { BLOCK_PLANKS, 2 }, { 0, 0 }, { 0, 0 } }, false },
        { BLOCK_CRAFTING_TABLE, 1, { { BLOCK_PLANKS, 4 }, { 0, 0 }, { 0, 0 } }, false },
        { BLOCK_TORCH, 4, { { ITEM_CARVAO, 1 }, { ITEM_GRAVETO, 1 }, { 0, 0 } }, false } };
    for (int i = 0; i < 4; i++) REC[g_nRec++] = b[i];
    { Receita r = { BLOCK_CHEST, 1, { { BLOCK_PLANKS, 8 }, { 0, 0 }, { 0, 0 } }, true }; REC[g_nRec++] = r; }
    { Receita r = { BLOCK_FURNACE, 1, { { BLOCK_COBBLESTONE, 8 }, { 0, 0 }, { 0, 0 } }, true }; REC[g_nRec++] = r; }
    static const int mat[4] = { BLOCK_PLANKS, BLOCK_COBBLESTONE, ITEM_LINGOTE, ITEM_DIAMANTE };
    static const int qm[4] = { 3, 1, 3, 2 }, qg[4] = { 2, 2, 2, 1 };   // material e gravetos por tipo
    for (int m = 0; m < 4; m++)
        for (int t = 0; t < 4; t++) {
            Receita r = { ITEM_FERR0 + m * 4 + t, 1, { { mat[m], qm[t] }, { ITEM_GRAVETO, qg[t] }, { 0, 0 } }, true };
            REC[g_nRec++] = r;
        }
    // blocos novos
    { Receita r = { BLOCK_STONE_BRICKS, 4, { { BLOCK_STONE, 4 }, { 0, 0 }, { 0, 0 } }, false }; REC[g_nRec++] = r; }
    { Receita r = { BLOCK_SANDSTONE, 1, { { BLOCK_SAND, 4 }, { 0, 0 }, { 0, 0 } }, false }; REC[g_nRec++] = r; }
    static const int blk[4] = { BLOCK_IRON_BLOCK, BLOCK_GOLD_BLOCK, BLOCK_DIAMOND_BLOCK, BLOCK_COAL_BLOCK };
    static const int mat2[4] = { ITEM_LINGOTE, ITEM_OURO, ITEM_DIAMANTE, ITEM_CARVAO };
    for (int k = 0; k < 4; k++) {
        Receita a = { blk[k], 1, { { mat2[k], 9 }, { 0, 0 }, { 0, 0 } }, true }; REC[g_nRec++] = a;
        Receita b2 = { mat2[k], 9, { { blk[k], 1 }, { 0, 0 }, { 0, 0 } }, false }; REC[g_nRec++] = b2;
    }
}
static const char* nomeItem(int id) {
    static char b[32];
    static const char* M[4] = { "Wooden", "Stone", "Iron", "Diamond" };
    static const char* T[4] = { "Pickaxe", "Shovel", "Axe", "Sword" };
    if (ehFerr(id)) { snprintf(b, sizeof(b), "%s %s", M[ferrMat(id)], T[ferrTipo(id)]); return b; }
    switch (id) {
        case BLOCK_PLANKS: return "Planks";
        case BLOCK_CRAFTING_TABLE: return "Crafting Table";
        case BLOCK_TORCH: return "Torch";
        case BLOCK_CHEST: return "Chest";
        case BLOCK_FURNACE: case BLOCK_FURNACE_LIT: return "Furnace";
        case BLOCK_ORE_IRON: return "Iron Ore";
        case BLOCK_COBBLESTONE: return "Cobblestone";
        case BLOCK_SAND: return "Sand";
        case BLOCK_GLASS: return "Glass";
        case BLOCK_STONE: return "Stone";
        case ITEM_CARVAO: return "Coal";
        case ITEM_LINGOTE: return "Iron Ingot";
        case ITEM_GRAVETO: return "Sticks";
        case ITEM_OSSO: return "Bone";
        case ITEM_FLECHA: return "Arrow";
        case ITEM_FIO: return "String";
        case ITEM_OURO: return "Gold Ingot";
        case ITEM_BIFE_C: return "Raw Beef";
        case ITEM_BIFE: return "Steak";
        case ITEM_FRANGO_C: return "Raw Chicken";
        case ITEM_FRANGO: return "Cooked Chicken";
        case ITEM_PORCO_C: return "Raw Porkchop";
        case ITEM_PORCO: return "Cooked Porkchop";
        case BLOCK_STONE_BRICKS: return "Stone Bricks";
        case BLOCK_SANDSTONE: return "Sandstone";
        case BLOCK_IRON_BLOCK: return "Iron Block";
        case BLOCK_GOLD_BLOCK: return "Gold Block";
        case BLOCK_DIAMOND_BLOCK: return "Diamond Block";
        case BLOCK_COAL_BLOCK: return "Coal Block";
        case BLOCK_ORE_GOLD: return "Gold Ore";
    }
    return "Item";
}
// comida: quantos pontos de fome (2 = uma coxinha) cada item restaura; 0 = nao se come
static int comidaCura(int id) {
    switch (id) {
        case ITEM_BIFE_C: case ITEM_PORCO_C: return 3;
        case ITEM_FRANGO_C: return 2;
        case ITEM_FRANGO: return 6;
        case ITEM_BIFE: case ITEM_PORCO: return 8;
    }
    return 0;
}
// toque com comida na mao: come se a fome nao estiver cheia
static bool comerNaMao() {
    if (!sobrevivencia() || vidaJog <= 0 || fomeJog >= 20.0f) return false;
    int c = comidaCura(idNaMao());
    if (!c) return false;
    fomeJog += c; if (fomeJog > 20.0f) fomeJog = 20.0f;
    satJog += c * 0.6f; if (satJog > fomeJog) satJog = fomeJog;
    invGastar(sel);
    somTocar("random.eat", 0.8f, 0.9f + (rand() % 20) / 100.0f, CAT_JOGADOR);
    return true;
}
static bool mesaPerto() {   // ha uma mesa de trabalho a ate 3 blocos?
    int px = (int)floorf(pos[0]), py = (int)floorf(pos[1]), pz = (int)floorf(pos[2]);
    for (int x = px - 3; x <= px + 3; x++)
        for (int y = py - 2; y <= py + 3; y++)
            for (int z = pz - 3; z <= pz + 3; z++)
                if (dentroXZ(x, z) && y >= 0 && y < WORLD_H && bloco(x, y, z) == BLOCK_CRAFTING_TABLE) return true;
    return false;
}
static bool podeFabricar(const Receita& r, bool mesa) {
    if (r.mesa && !mesa) return false;
    for (int k = 0; k < 3; k++)
        if (r.ing[k][0] && invContar(r.ing[k][0]) < r.ing[k][1]) return false;
    return true;
}
static bool fabricar(int i) {
    if (i < 0 || i >= g_nRec) return false;
    const Receita& r = REC[i];
    if (!podeFabricar(r, mesaPerto())) return false;
    // tira os ingredientes antes de checar o espaco (o resultado pode ocupar o lugar liberado)
    Pilha copia[NSLOT]; memcpy(copia, g_inv, sizeof(copia));
    for (int k = 0; k < 3; k++) if (r.ing[k][0]) invTirar(r.ing[k][0], r.ing[k][1]);
    if (!invCabe(r.res, r.n)) { memcpy(g_inv, copia, sizeof(copia)); return false; }
    invAdd(r.res, r.n);
    somTocar("random.pop", 0.7f, 1.1f, CAT_JOGADOR);
    return true;
}

// ---------------------------------------------------------------- itens soltos no chao
struct Drop { bool vivo; int id, n; float p[3], v[3]; float idade; };
#define MAXDROP 64
static Drop g_drop[MAXDROP];

static void soltar(int id, int n, float x, float y, float z, float forca) {
    if (!sobrevivencia() || id == 0 || n <= 0) return;
    int pior = 0;
    for (int i = 0; i < MAXDROP; i++) {
        if (!g_drop[i].vivo) { pior = i; break; }
        if (g_drop[i].idade > g_drop[pior].idade) pior = i;
    }
    Drop& d = g_drop[pior];
    d.vivo = true; d.id = id; d.n = n;
    d.p[0] = x; d.p[1] = y; d.p[2] = z;
    float a = (rand() & 1023) / 1023.0f * 6.2832f;
    d.v[0] = cosf(a) * forca; d.v[2] = sinf(a) * forca; d.v[1] = 3.0f;
    d.idade = 0;
}

static void dropsAtualizar(float dt) {
    for (int i = 0; i < MAXDROP; i++) {
        Drop& d = g_drop[i];
        if (!d.vivo) continue;
        d.idade += dt;
        if (d.idade > 300.0f || d.p[1] < -5) { d.vivo = false; continue; }
        d.v[1] -= 20.0f * dt;
        if (d.v[1] < -20) d.v[1] = -20;
        float nx = d.p[0] + d.v[0] * dt, nz = d.p[2] + d.v[2] * dt, ny = d.p[1] + d.v[1] * dt;
        if (solido((int)floorf(nx), (int)floorf(d.p[1] + 0.1f), (int)floorf(d.p[2]))) { d.v[0] = 0; nx = d.p[0]; }
        if (solido((int)floorf(d.p[0]), (int)floorf(d.p[1] + 0.1f), (int)floorf(nz))) { d.v[2] = 0; nz = d.p[2]; }
        if (d.v[1] < 0 && solido((int)floorf(nx), (int)floorf(ny), (int)floorf(nz))) {
            ny = floorf(ny) + 1.0f; d.v[1] = 0;
            float at = 1.0f - 8.0f * dt; if (at < 0) at = 0;
            d.v[0] *= at; d.v[2] *= at;
        }
        d.p[0] = nx; d.p[1] = ny; d.p[2] = nz;
        // o jogador pega ao chegar perto
        if (d.idade > 0.5f && vidaJog > 0) {
            float dx = pos[0] - d.p[0], dz = pos[2] - d.p[2], dy = (pos[1] + 0.8f) - d.p[1];
            if (dx * dx + dz * dz < 1.2f * 1.2f && dy > -1.4f && dy < 2.3f) {
                int sobra = invAdd(d.id, d.n);
                if (sobra < d.n) somTocar("random.pop", 0.5f, 0.9f + (rand() % 30) / 100.0f, CAT_JOGADOR);
                d.n = sobra;
                if (d.n <= 0) d.vivo = false;
            }
        }
    }
}

// desenho: blocos viram cubinhos girando; itens viram um desenho em duas telas cruzadas
static std::vector<Vertice> g_cubo[256];
static bool g_cuboOk[256];

static void dropsDesenhar(GLuint atlas) {
    bool algum = false;
    for (int i = 0; i < MAXDROP; i++) if (g_drop[i].vivo) { algum = true; break; }
    if (!algum) return;
    glEnable(GL_TEXTURE_2D);
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    for (int pass = 0; pass < 2; pass++) {
        if (pass == 0) { glBindTexture(GL_TEXTURE_2D, atlas); glEnableClientState(GL_COLOR_ARRAY); }
        else { if (!g_blk.id) break; glBindTexture(GL_TEXTURE_2D, g_blk.id); glDisableClientState(GL_COLOR_ARRAY); glColor4f(1, 1, 1, 1); glDisable(GL_CULL_FACE); }
        for (int i = 0; i < MAXDROP; i++) {
            Drop& d = g_drop[i];
            if (!d.vivo) continue;
            float dx = d.p[0] - pos[0], dz = d.p[2] - pos[2];
            if (dx * dx + dz * dz > 40 * 40) continue;
            bool bloco = d.id < 256;
            if ((pass == 0) != bloco) continue;
            float bob = 0.12f + sinf(d.idade * 3.0f) * 0.06f;
            float giro = d.idade * 60.0f;
            glPushMatrix();
            glTranslatef(d.p[0], d.p[1] + bob, d.p[2]);
            glRotatef(giro, 0, 1, 0);
            if (bloco) {
                if (!g_cuboOk[d.id]) {
                    g_cuboOk[d.id] = true;
                    for (int f = 0; f < 6; f++) { unsigned cor; int tile = textura((unsigned char)d.id, f, false, &cor); addFace(g_cubo[d.id], f, tile, 0, 0, 0, cor); }
                }
                std::vector<Vertice>& m = g_cubo[d.id];
                glScalef(0.25f, 0.25f, 0.25f);
                glTranslatef(-0.5f, 0, -0.5f);
                glVertexPointer(3, GL_FLOAT, sizeof(Vertice), &m[0].x);
                glTexCoordPointer(2, GL_FLOAT, sizeof(Vertice), &m[0].u);
                glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(Vertice), m[0].cor);
                glDrawArrays(GL_TRIANGLES, 0, (GLsizei)m.size());
            } else {
                float sx, sy;
                if (itemSprite(d.id, &sx, &sy)) {
                    float u0 = (sx + 0.3f) / g_blk.w, v0 = (sy + 0.3f) / g_blk.h, u1 = (sx + 15.7f) / g_blk.w, v1 = (sy + 15.7f) / g_blk.h;
                    const float h = 0.3f;
                    float q1[12] = { -h, 0, 0,  h, 0, 0,  -h, 2 * h, 0,  h, 2 * h, 0 };
                    float q2[12] = { 0, 0, -h,  0, 0, h,  0, 2 * h, -h,  0, 2 * h, h };
                    float uv[8] = { u0, v1, u1, v1, u0, v0, u1, v0 };
                    glVertexPointer(3, GL_FLOAT, 0, q1);
                    glTexCoordPointer(2, GL_FLOAT, 0, uv);
                    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
                    glVertexPointer(3, GL_FLOAT, 0, q2);
                    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
                }
            }
            glPopMatrix();
        }
    }
    glEnableClientState(GL_COLOR_ARRAY);
    glEnable(GL_CULL_FACE);
    glBindTexture(GL_TEXTURE_2D, atlas);
}

static void survivalReiniciar() {
    memset(g_inv, 0, sizeof(g_inv));
    memset(g_drop, 0, sizeof(g_drop));
}

#endif
