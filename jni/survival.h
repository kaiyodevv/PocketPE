// survival.h - sobrevivencia: inventario com quantidades, dureza dos blocos, itens soltos no chao (drops).
// Incluido pelo main.cpp antes do mobs.h.
#ifndef SURVIVAL_H
#define SURVIVAL_H

// onde esta o desenho de cada item em gui_blocks.png (quadradinho de 16x16)
static bool itemSprite(int id, float* sx, float* sy) {
    switch (id) {
        case ITEM_PENA:     *sx = 80;  *sy = 464; return true;
        case ITEM_COURO:    *sx = 112; *sy = 464; return true;
        case ITEM_POLVORA:  *sx = 64;  *sy = 480; return true;
        case ITEM_CARVAO:   *sx = 0;   *sy = 464; return true;
        case ITEM_DIAMANTE: *sx = 400; *sy = 432; return true;
    }
    return false;
}

struct Pilha { int id; int n; };      // id 0 = espaco vazio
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
static int invAdd(int id, int n) {
    for (int i = 0; i < NSLOT && n > 0; i++)
        if (g_inv[i].id == id && g_inv[i].n > 0 && g_inv[i].n < PILHA_MAX) {
            int c = PILHA_MAX - g_inv[i].n; if (c > n) c = n;
            g_inv[i].n += c; n -= c;
        }
    for (int i = 0; i < NSLOT && n > 0; i++)
        if (g_inv[i].n <= 0) {
            int c = n > PILHA_MAX ? PILHA_MAX : n;
            g_inv[i].id = id; g_inv[i].n = c; n -= c;
        }
    return n;
}

static void invGastar(int slot) {
    if (g_inv[slot].n > 0 && --g_inv[slot].n <= 0) { g_inv[slot].id = 0; g_inv[slot].n = 0; }
}

// quanto tempo (em "unidades de dureza") cada bloco demora. Sem ferramentas: dureza * 1,5 s
static float dureza(unsigned char id) {
    switch (id) {
        case BLOCK_LEAVES: return 0.2f;
        case BLOCK_SNOW_BLOCK: return 0.2f;
        case BLOCK_DIRT: case BLOCK_SAND: case BLOCK_ICE: return 0.5f;
        case BLOCK_GRAVEL: case BLOCK_GRASS: case BLOCK_CLAY: return 0.6f;
        case BLOCK_CACTUS: return 0.4f;
        case BLOCK_GLASS: return 0.3f;
        case BLOCK_SANDSTONE: case BLOCK_WOOL: return 0.8f;
        case BLOCK_STONE: return 1.5f;
        case BLOCK_COBBLESTONE: case BLOCK_LOG: case BLOCK_PLANKS: return 2.0f;
        case BLOCK_ORE_COAL: case BLOCK_ORE_IRON: case BLOCK_ORE_GOLD: case BLOCK_ORE_DIAMOND:
        case BLOCK_ORE_REDSTONE: case BLOCK_ORE_LAPIS: return 3.0f;
        default: return 1.0f;
    }
}

// o que o bloco solta quando quebrado (0 = nada)
static int dropDoBloco(unsigned char id) {
    switch (id) {
        case BLOCK_GRASS: return BLOCK_DIRT;
        case BLOCK_STONE: return BLOCK_COBBLESTONE;
        case BLOCK_LEAVES: case BLOCK_ICE: case BLOCK_SNOW_BLOCK: case BLOCK_GLASS: return 0;
        case BLOCK_ORE_COAL: return ITEM_CARVAO;
        case BLOCK_ORE_DIAMOND: return ITEM_DIAMANTE;
        default: return id;
    }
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
