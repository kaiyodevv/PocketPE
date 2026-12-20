// mobs.h - criaturas (porco, vaca, ovelha, galinha, zumbi, creeper) e vida do jogador.
// Os modelos e as texturas sao os do projeto de PSP (caixas com pernas que mexem).
// Este arquivo e incluido pelo main.cpp, depois das funcoes de mundo e fisica do jogador.
#ifndef MOBS_H
#define MOBS_H

enum { M_PORCO, M_VACA, M_OVELHA, M_GALINHA, M_ZUMBI, M_CREEPER, M_ARQUEIRO, M_RASTEJADOR, M_NTIPOS };
#define MAXMOB 24
#define DEG2RAD 0.01745329252f
#define RAD2DEG 57.2957795f

// itens que nao sao blocos (numeros a partir de 256)
enum { ITEM_PENA = 256, ITEM_COURO, ITEM_POLVORA, ITEM_CARVAO, ITEM_DIAMANTE, ITEM_GRAVETO, ITEM_LINGOTE,
       ITEM_FERR0,                       // 16 ferramentas: ITEM_FERR0 + material*4 + tipo (0 picareta, 1 pa, 2 machado, 3 espada)
       ITEM_OSSO = ITEM_FERR0 + 16, ITEM_FLECHA, ITEM_FIO,
       ITEM_FIM };
static float danoArma();                                                       // survival.h
static void soltar(int id, int n, float x, float y, float z, float forca);   // survival.h
static float mRand() { return (rand() & 0x7FFF) / 32768.0f; }                 // 0..1
static float mRand(float a, float b) { return a + (b - a) * mRand(); }
static float mWrap(float a) { while (a > 180.0f) a -= 360.0f; while (a < -180.0f) a += 360.0f; return a; }

// ---------------------------------------------------------------- vida do jogador
static float vidaJog = 20.0f;      // 20 = 10 coracoes
static float jogInv = 0, flashJog = 0, kbJx = 0, kbJz = 0, msgMorte = 0, regenJog = 0;
static float yTopoQueda = 0;       // altura mais alta desde que saiu do chao (dano de queda)

static int dificuldade() { return g_opt[0][0]; }   // 0 pacifico, 1 facil, 2 normal, 3 dificil

static void jogadorReviver() {
    vidaJog = 20.0f; jogInv = 1.0f; flashJog = 0; kbJx = kbJz = 0; regenJog = 0;
    nascer();
    vy = 0; noChao = false; yTopoQueda = pos[1];
}

static void jogadorDano(float d, float fx, float fz, bool recuo = true) {
    if (modoAtual != 0 || d <= 0 || jogInv > 0 || vidaJog <= 0) return;
    vidaJog -= d;
    jogInv = 0.5f; flashJog = 0.45f;
    float dx = pos[0] - fx, dz = pos[2] - fz, l = sqrtf(dx * dx + dz * dz);
    if (recuo && l > 0.001f) { kbJx = dx / l * 5.0f; kbJz = dz / l * 5.0f; }
    if (recuo && noChao) { vy = 4.5f; noChao = false; }
    somTocar("random.hurt", 0.9f, 0.95f + mRand() * 0.1f, CAT_JOGADOR);
    if (vidaJog <= 0) { msgMorte = 2.0f; }
}

// ---------------------------------------------------------------- dados dos mobs
struct MobInfo { float larg, alt, vida, vel, fuga; bool hostil; };
static const MobInfo MI[M_NTIPOS] = {
    { 0.9f, 0.9f, 10, 1.5f, 2.6f, false },   // porco
    { 0.9f, 1.3f, 10, 1.5f, 2.6f, false },   // vaca
    { 0.9f, 1.3f,  8, 1.5f, 2.6f, false },   // ovelha
    { 0.3f, 0.4f,  4, 1.5f, 2.6f, false },   // galinha
    { 0.6f, 1.8f, 20, 2.7f, 0.0f, true  },   // zumbi
    { 0.6f, 1.7f, 20, 2.5f, 0.0f, true  },   // creeper
    { 0.6f, 1.8f, 20, 2.4f, 0.0f, true  },   // arqueiro de ossos
    { 1.3f, 0.9f, 16, 3.5f, 0.0f, true  },   // rastejador
};

struct Mob {
    bool vivo; int tipo;
    float p[3], vy, kx, kz;
    float ang, cabY, cabX;      // ang: giro do corpo (graus, como o Minecraft: 0 olha para +z)
    float vida, inv, hurt, morte;
    float wp, ws;               // animacao das pernas
    float tIA, dirAng; bool andando;
    float fuga, cd, fuse, somT, flap, idade, fogo;   // flap: (rastejador) tempo furioso depois de apanhar
    bool noChao;
    float cor[3];               // cor da la (ovelha)
};
static Mob g_mob[MAXMOB];

static void somMob(const Mob& m, int que, float vol) {   // que: 0 normal, 1 dor, 2 morte
    static const char* N[M_NTIPOS][3] = {
        { "mob.pig", "mob.pig", "mob.pigdeath" },
        { "mob.cow", "mob.cowhurt", "mob.cowhurt" },
        { "mob.sheep", "mob.sheep", "mob.sheep" },
        { "mob.chicken", "mob.chickenhurt", "mob.chickenhurt" },
        { "mob.zombie", "mob.zombiehurt", "mob.zombiedeath" },
        { "mob.creeper", "mob.creeper", "mob.creeperdeath" },
        { "mob.skeleton", "mob.skeletonhurt", "mob.skeletonhurt" },
        { "mob.spider", "mob.spider", "mob.spiderdeath" } };
    float dx = m.p[0] - pos[0], dz = m.p[2] - pos[2], d = sqrtf(dx * dx + dz * dz);
    float v = vol * (1.0f - d / 18.0f);
    if (v <= 0.02f) return;
    somTocar(N[m.tipo][que], v, mRand(0.9f, 1.15f), MI[m.tipo].hostil ? CAT_HOSTIL : CAT_AMIGO);
}

// ---------------------------------------------------------------- colisao (igual a do jogador, mas por tamanho)
static bool colideM(float x, float y, float z, float w, float h) {
    float r = w * 0.5f;
    int x0 = (int)floorf(x - r), x1 = (int)floorf(x + r);
    int y0 = (int)floorf(y), y1 = (int)floorf(y + h - 0.001f);
    int z0 = (int)floorf(z - r), z1 = (int)floorf(z + r);
    for (int xx = x0; xx <= x1; xx++)
        for (int yy = y0; yy <= y1; yy++)
            for (int zz = z0; zz <= z1; zz++)
                if (solido(xx, yy, zz)) return true;
    return false;
}

static bool moverM(Mob& m, int eixo, float d) {
    if (d == 0) return false;
    const MobInfo& I = MI[m.tipo];
    int n = (int)(fabsf(d) / 0.05f) + 1;
    float s = d / n;
    for (int i = 0; i < n; i++) {
        m.p[eixo] += s;
        if (colideM(m.p[0], m.p[1], m.p[2], I.larg, I.alt)) {
            m.p[eixo] -= s;
            float lo = 0, hi = s;
            for (int k = 0; k < 6; k++) {
                float md = (lo + hi) * 0.5f;
                m.p[eixo] += md;
                bool c = colideM(m.p[0], m.p[1], m.p[2], I.larg, I.alt);
                m.p[eixo] -= md;
                if (c) hi = md; else lo = md;
            }
            m.p[eixo] += lo;
            return true;
        }
    }
    return false;
}

// ---------------------------------------------------------------- criar mobs
static int contaMobs(bool hostil) {
    int n = 0;
    for (int i = 0; i < MAXMOB; i++) if (g_mob[i].vivo && MI[g_mob[i].tipo].hostil == hostil) n++;
    return n;
}

// acha o chao em (x,z): devolve y dos pes (primeiro ar acima de bloco solido), ou -1
static float achaChao(int x, int z) {
    if (!dentroXZ(x, z)) return -1;
    for (int y = WORLD_H - 2; y > 0; y--) {
        if (solido(x, y, z)) {
            if (isLiquidId(bloco(x, y + 1, z))) return -1;
            return (float)(y + 1);
        }
        if (isLiquidId(bloco(x, y, z))) return -1;
    }
    return -1;
}

static int criarMob(int tipo, float x, float z) {
    float y = achaChao((int)floorf(x), (int)floorf(z));
    if (y < 0) return -1;
    if (MI[tipo].hostil == false) {
        unsigned char sob = bloco((int)floorf(x), (int)y - 1, (int)floorf(z));
        if (sob != BLOCK_GRASS && sob != BLOCK_SAND && sob != BLOCK_DIRT) return -1;
    }
    for (int i = 0; i < MAXMOB; i++) {
        if (g_mob[i].vivo) continue;
        Mob& m = g_mob[i];
        memset(&m, 0, sizeof(m));
        m.vivo = true; m.tipo = tipo;
        m.p[0] = x; m.p[1] = y + 0.02f; m.p[2] = z;
        if (colideM(m.p[0], m.p[1], m.p[2], MI[tipo].larg, MI[tipo].alt)) { m.vivo = false; return -1; }
        m.ang = mRand(0, 360); m.dirAng = m.ang;
        m.vida = MI[tipo].vida;
        m.tIA = mRand(0.5f, 3.0f);
        m.somT = mRand(3, 9);
        m.idade = mRand(0, 100);
        m.cor[0] = m.cor[1] = m.cor[2] = 1.0f;
        if (tipo == M_OVELHA) {
            int c = rand() % 100;
            if (c >= 82) {
                static const float T[4][3] = { { 0.65f, 0.65f, 0.65f }, { 0.55f, 0.4f, 0.25f }, { 0.25f, 0.25f, 0.25f }, { 0.95f, 0.65f, 0.75f } };
                const float* t = T[c % 4];
                m.cor[0] = t[0]; m.cor[1] = t[1]; m.cor[2] = t[2];
            }
        }
        return i;
    }
    return -1;
}

static float g_tSpawnH = 6, g_tSpawnA = 20;

static void mobsIniciar() {
    memset(g_mob, 0, sizeof(g_mob));
    g_tSpawnH = 8; g_tSpawnA = 20;
    static const int N[4] = { 3, 3, 4, 3 };
    for (int t = 0; t < 4; t++) {
        int feitos = 0;
        for (int tent = 0; tent < 80 && feitos < N[t]; tent++) {
            float a = mRand(0, 6.2832f), d = mRand(6, 30);
            if (criarMob(t, pos[0] + cosf(a) * d, pos[2] + sinf(a) * d) >= 0) feitos++;
        }
    }
    msgMorte = 0; jogInv = 0; flashJog = 0; kbJx = kbJz = 0;
    yTopoQueda = pos[1];
}

// ---------------------------------------------------------------- dano nos mobs
static void danoMob(Mob& m, float d, float fx, float fz) {
    if (!m.vivo || m.morte > 0 || m.inv > 0) return;
    m.vida -= d;
    m.inv = 0.5f; m.hurt = 0.5f;
    float dx = m.p[0] - fx, dz = m.p[2] - fz, l = sqrtf(dx * dx + dz * dz);
    if (l < 0.001f) { dx = 1; dz = 0; l = 1; }
    m.kx = dx / l * 6.0f; m.kz = dz / l * 6.0f;
    if (m.noChao) { m.vy = 5.0f; m.noChao = false; }
    if (m.vida <= 0) {
        m.morte = 0.001f; somMob(m, 2, 1.0f);
        int item = 0, q = 1;
        switch (m.tipo) {
            case M_OVELHA: item = BLOCK_WOOL; q = 1; break;
            case M_VACA: item = ITEM_COURO; q = rand() % 3; break;
            case M_GALINHA: item = ITEM_PENA; q = rand() % 3; break;
            case M_CREEPER: item = ITEM_POLVORA; q = rand() % 3; break;
            case M_ARQUEIRO: item = ITEM_OSSO; q = rand() % 3; break;
            case M_RASTEJADOR: item = ITEM_FIO; q = rand() % 3; break;
        }
        if (item && q > 0) soltar(item, q, m.p[0], m.p[1] + 0.4f, m.p[2], 1.2f);
        if (m.tipo == M_ARQUEIRO && rand() % 3) soltar(ITEM_FLECHA, 1 + rand() % 2, m.p[0], m.p[1] + 0.4f, m.p[2], 1.2f);
    }
    else {
        somMob(m, 1, 1.0f);
        if (m.tipo == M_RASTEJADOR) m.flap = 25.0f;   // apanhou: fica furioso mesmo de dia
        if (!MI[m.tipo].hostil) { m.fuga = 3.0f; m.dirAng = atan2f(-dx, dz) * RAD2DEG + mRand(-40, 40); m.andando = true; }
    }
}

// raio contra caixa alinhada aos eixos. devolve true e a distancia t
static bool raioCaixa(const float* o, const float* d, const float* mn, const float* mx, float* tOut) {
    float t0 = 0, t1 = 1e9f;
    for (int i = 0; i < 3; i++) {
        if (fabsf(d[i]) < 1e-6f) { if (o[i] < mn[i] || o[i] > mx[i]) return false; }
        else {
            float a = (mn[i] - o[i]) / d[i], b = (mx[i] - o[i]) / d[i];
            if (a > b) { float tmp = a; a = b; b = tmp; }
            if (a > t0) t0 = a;
            if (b < t1) t1 = b;
            if (t0 > t1) return false;
        }
    }
    *tOut = t0;
    return true;
}

static float distBlocoRaio(const float* o, const float* d, float maxT) {
    for (float t = 0; t < maxT; t += 0.03f) {
        int x = (int)floorf(o[0] + d[0] * t), y = (int)floorf(o[1] + d[1] * t), z = (int)floorf(o[2] + d[2] * t);
        if (dentroXZ(x, z) && y >= 0 && y < WORLD_H && solido(x, y, z)) return t;
    }
    return 1e9f;
}

// Bate no mob que esta na mira (se houver e nao tiver um bloco na frente). true = bateu
static bool atacarMob() {
    float o[3] = { pos[0], pos[1] + ALTURA_OLHOS, pos[2] };
    float d[3]; raioMira(d);
    int best = -1; float bt = 3.6f;
    for (int i = 0; i < MAXMOB; i++) {
        Mob& m = g_mob[i];
        if (!m.vivo || m.morte > 0) continue;
        const MobInfo& I = MI[m.tipo];
        float r = I.larg * 0.5f + 0.1f;
        float mn[3] = { m.p[0] - r, m.p[1] - 0.05f, m.p[2] - r };
        float mx[3] = { m.p[0] + r, m.p[1] + I.alt + 0.05f, m.p[2] + r };
        float t;
        if (raioCaixa(o, d, mn, mx, &t) && t < bt) { bt = t; best = i; }
    }
    if (best < 0) return false;
    if (distBlocoRaio(o, d, bt) < bt) return false;
    Mob& m = g_mob[best];
    danoMob(m, modoAtual == 1 ? 1000.0f : (m.inv > 0 ? 0.0f : danoArma()), pos[0], pos[2]);
    return true;
}

// ---------------------------------------------------------------- explosao do creeper
static float danoExplosao(float dist, float R) {
    if (dist >= 2 * R) return 0;
    float imp = 1.0f - dist / (2 * R);
    return (imp * imp + imp) / 2.0f * 7.0f * R + 1.0f;
}

static void explodir(float cx, float cy, float cz, float R) {
    somTocar("random.explode", 1.0f, 0.85f + mRand() * 0.25f, CAT_HOSTIL);
    bool re[CHUNKS][CHUNKS];
    memset(re, 0, sizeof(re));
    int r = (int)ceilf(R);
    int ix = (int)floorf(cx), iy = (int)floorf(cy), iz = (int)floorf(cz);
    for (int x = ix - r; x <= ix + r; x++)
        for (int y = iy - r; y <= iy + r; y++)
            for (int z = iz - r; z <= iz + r; z++) {
                if (!dentroXZ(x, z) || y < 1 || y >= WORLD_H) continue;
                float dx = x + 0.5f - cx, dy = y + 0.5f - cy, dz = z + 0.5f - cz;
                float dist = sqrtf(dx * dx + dy * dy + dz * dz);
                if (dist > R) continue;
                unsigned char id = mundo.blocos[x][z][y];
                if (id == BLOCK_AIR || id == BLOCK_BEDROCK || isLiquidId(id)) continue;
                if (dist > R * 0.55f && mRand() > (1.0f - dist / R) * 1.7f) continue;
                mundo.blocos[x][z][y] = BLOCK_AIR;
                if (y + 1 < WORLD_H) {
                    unsigned char ac = mundo.blocos[x][z][y + 1];
                    if (ac != BLOCK_AIR && vazio(ac)) mundo.blocos[x][z][y + 1] = BLOCK_AIR;
                }
                int c0 = x >> 4, c1 = z >> 4;
                re[c0][c1] = true;
                if ((x & 15) == 0 && c0 > 0) re[c0 - 1][c1] = true;
                if ((x & 15) == 15 && c0 < CHUNKS - 1) re[c0 + 1][c1] = true;
                if ((z & 15) == 0 && c1 > 0) re[c0][c1 - 1] = true;
                if ((z & 15) == 15 && c1 < CHUNKS - 1) re[c0][c1 + 1] = true;
            }
    for (int a = 0; a < CHUNKS; a++)
        for (int b = 0; b < CHUNKS; b++) if (re[a][b]) construirChunk(a, b);
    sujo = true;

    // dano no jogador
    if (modoAtual == 0 && dificuldade() > 0) {
        float dx = pos[0] - cx, dy = pos[1] + 0.9f - cy, dz = pos[2] - cz;
        float dm = danoExplosao(sqrtf(dx * dx + dy * dy + dz * dz), R);
        int df = dificuldade();
        if (df == 1) dm = dm / 2 + 1; else if (df == 3) dm *= 1.5f;
        if (dm > 0) { jogInv = 0; jogadorDano(floorf(dm), cx, cz); }
    }
    // dano nos outros mobs
    for (int i = 0; i < MAXMOB; i++) {
        Mob& m = g_mob[i];
        if (!m.vivo || m.morte > 0) continue;
        float dx = m.p[0] - cx, dy = m.p[1] + MI[m.tipo].alt * 0.5f - cy, dz = m.p[2] - cz;
        float dm = danoExplosao(sqrtf(dx * dx + dy * dy + dz * dz), R);
        if (dm > 0) { m.inv = 0; danoMob(m, floorf(dm), cx, cz); }
    }
}

// ---------------------------------------------------------------- flechas do arqueiro
struct Flecha { bool vivo, cravada; float p[3], v[3], t; };
#define MAXFL 12
static Flecha g_fl[MAXFL];
static void flechaDisparar(float ox, float oy, float oz, float alvoX, float alvoY, float alvoZ, float erro) {
    int k = -1;
    for (int i = 0; i < MAXFL; i++) if (!g_fl[i].vivo) { k = i; break; }
    if (k < 0) return;
    float dx = alvoX - ox, dz = alvoZ - oz, dy = alvoY - oy;
    float h = sqrtf(dx * dx + dz * dz); if (h < 0.5f) h = 0.5f;
    const float VH = 20.0f, G = 14.0f;
    float t = h / VH;
    Flecha& f = g_fl[k];
    f.vivo = true; f.cravada = false; f.t = 0;
    f.p[0] = ox; f.p[1] = oy; f.p[2] = oz;
    f.v[0] = dx / h * VH + mRand(-erro, erro);
    f.v[2] = dz / h * VH + mRand(-erro, erro);
    f.v[1] = (dy + 0.5f * G * t * t) / t + mRand(-erro, erro) * 0.5f;
    somTocar("random.bow", 0.8f, mRand(0.9f, 1.1f), CAT_HOSTIL);
}
static void flechasAtualizar(float dt) {
    for (int i = 0; i < MAXFL; i++) {
        Flecha& f = g_fl[i];
        if (!f.vivo) continue;
        f.t += dt;
        if (f.cravada) { if (f.t > 6.0f) f.vivo = false; continue; }
        if (f.t > 8.0f || f.p[1] < -10) { f.vivo = false; continue; }
        f.v[1] -= 14.0f * dt;
        int n = (int)(sqrtf(f.v[0] * f.v[0] + f.v[1] * f.v[1] + f.v[2] * f.v[2]) * dt / 0.25f) + 1;
        for (int s = 0; s < n && f.vivo && !f.cravada; s++) {
            for (int a = 0; a < 3; a++) f.p[a] += f.v[a] * dt / n;
            if (solido((int)floorf(f.p[0]), (int)floorf(f.p[1]), (int)floorf(f.p[2]))) { f.cravada = true; f.t = 0; break; }
            if (modoAtual == 0 && vidaJog > 0 && fabsf(f.p[0] - pos[0]) < 0.45f && fabsf(f.p[2] - pos[2]) < 0.45f &&
                f.p[1] > pos[1] && f.p[1] < pos[1] + ALTURA) {
                int df = dificuldade();
                jogadorDano(df == 1 ? 2.0f : df == 2 ? 3.0f : 4.0f, f.p[0] - f.v[0], f.p[2] - f.v[2]);
                f.vivo = false;
            }
        }
    }
}
static void flechasDesenhar() {
    bool algum = false;
    for (int i = 0; i < MAXFL; i++) if (g_fl[i].vivo) { algum = true; break; }
    if (!algum) return;
    static float v[MAXFL * 12];
    int n = 0;
    for (int i = 0; i < MAXFL; i++) {
        const Flecha& f = g_fl[i];
        if (!f.vivo) continue;
        float l = sqrtf(f.v[0] * f.v[0] + f.v[1] * f.v[1] + f.v[2] * f.v[2]);
        float dx = 0, dy = 1, dz = 0;
        if (f.cravada) { dx = f.v[0]; dy = f.v[1]; dz = f.v[2]; l = sqrtf(dx * dx + dy * dy + dz * dz); }
        if (l > 0.001f) { dx = f.v[0] / l; dy = f.v[1] / l; dz = f.v[2] / l; }
        float* q = &v[n * 6];
        q[0] = f.p[0] - dx * 0.7f; q[1] = f.p[1] - dy * 0.7f; q[2] = f.p[2] - dz * 0.7f;
        q[3] = f.p[0]; q[4] = f.p[1]; q[5] = f.p[2];
        n++;
    }
    glDisable(GL_TEXTURE_2D);
    glDisableClientState(GL_TEXTURE_COORD_ARRAY); glDisableClientState(GL_COLOR_ARRAY);
    glEnableClientState(GL_VERTEX_ARRAY);
    glLineWidth(2.0f);
    glColor4f(0.62f, 0.5f, 0.32f, 1);
    glVertexPointer(3, GL_FLOAT, 0, v);
    glDrawArrays(GL_LINES, 0, n * 2);
    glLineWidth(1.0f);
    glColor4f(1, 1, 1, 1);
    glEnable(GL_TEXTURE_2D);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY); glEnableClientState(GL_COLOR_ARRAY);
}

// ---------------------------------------------------------------- atualizacao
static bool ceuAberto(const Mob& m) {   // nenhum bloco solido acima (sol bate)
    int x = (int)floorf(m.p[0]), z = (int)floorf(m.p[2]);
    for (int y = (int)floorf(m.p[1] + MI[m.tipo].alt) ; y < WORLD_H; y++) if (solido(x, y, z)) return false;
    return true;
}
static void mobUm(Mob& m, int idx, float dt) {
    const MobInfo& I = MI[m.tipo];
    m.idade += dt;
    if (m.inv > 0) m.inv -= dt;
    if (m.hurt > 0) m.hurt -= dt;
    if (m.cd > 0) m.cd -= dt;

    float dxp = pos[0] - m.p[0], dzp = pos[2] - m.p[2];
    float dp = sqrtf(dxp * dxp + dzp * dzp);
    bool vivoAI = m.morte <= 0;
    bool temAlvo = I.hostil && modoAtual == 0 && dificuldade() > 0 && vidaJog > 0;
    if (m.tipo == M_RASTEJADOR) {   // de dia ele so ataca se apanhou
        if (m.flap > 0) m.flap -= dt;
        if (luzDia() > 0.6f && m.flap <= 0) temAlvo = false;
    }
    if (m.tipo == M_ARQUEIRO && m.morte <= 0 && luzDia() > 0.85f && ceuAberto(m)) {   // de dia pega fogo
        m.hurt = 0.15f;
        m.fogo += dt;
        if (m.fogo >= 1.0f) {
            m.fogo -= 1.0f; m.vida -= 2;
            if (m.vida <= 0) { m.morte = 0.001f; somMob(m, 2, 1.0f); }
        }
    }

    float vel = 0;       // velocidade desejada (blocos/s)
    float alvoAng = m.ang;
    bool parado = false;

    if (m.morte > 0) {
        m.morte += dt;
        if (m.morte > 1.0f) { m.vivo = false; return; }
    } else if (I.hostil) {
        if (temAlvo && dp < 24.0f) {
            alvoAng = atan2f(-dxp, dzp) * RAD2DEG;
            vel = I.vel;
            if (m.tipo == M_ZUMBI) {
                if (dp < 1.25f && fabsf(pos[1] - m.p[1]) < 1.6f && m.cd <= 0) {
                    float dmg = dificuldade() == 1 ? 2.0f : dificuldade() == 2 ? 3.0f : 4.0f;
                    jogadorDano(dmg, m.p[0], m.p[2]);
                    m.cd = 1.0f;
                }
                if (dp < 0.9f) vel = 0;
            } else if (m.tipo == M_CREEPER) {
                if (dp < 1.8f) vel = 0;
                float dyp = pos[1] - m.p[1], dp3 = sqrtf(dp * dp + dyp * dyp);
                if (dp3 < 3.0f) {
                    if (m.fuse <= 0) somTocar("random.fuse", 0.9f, 1.0f, CAT_HOSTIL);
                    m.fuse += dt; vel = 0; parado = true;
                    if (m.fuse >= 1.5f) {
                        float cx = m.p[0], cy = m.p[1] + 0.8f, cz = m.p[2];
                        m.vivo = false;
                        explodir(cx, cy, cz, 3.0f);
                        return;
                    }
                } else if (dp3 > 7.0f || m.fuse > 0) {
                    m.fuse -= dt * 2; if (m.fuse < 0) m.fuse = 0;
                }
            } else if (m.tipo == M_ARQUEIRO) {
                float ey = m.p[1] + 1.5f, ty = pos[1] + 1.3f;
                float ox[3] = { m.p[0], ey, m.p[2] }, dd[3] = { pos[0] - m.p[0], ty - ey, pos[2] - m.p[2] };
                float d3 = sqrtf(dd[0] * dd[0] + dd[1] * dd[1] + dd[2] * dd[2]);
                bool vejo = false;
                if (d3 > 0.5f) { for (int k = 0; k < 3; k++) dd[k] /= d3; vejo = distBlocoRaio(ox, dd, d3) >= d3; }
                if (!vejo || dp > 11.0f) vel = I.vel;                       // chega mais perto
                else if (dp < 5.0f) { vel = I.vel * 0.7f; alvoAng += 180.0f; }   // recua
                else vel = 0;                                                // para e atira
                if (vejo && dp < 16.0f && m.cd <= 0) {
                    int df = dificuldade();
                    flechaDisparar(m.p[0], ey, m.p[2], pos[0], ty, pos[2], df == 1 ? 2.2f : df == 2 ? 1.4f : 0.7f);
                    m.cd = df == 1 ? 2.6f : df == 2 ? 2.0f : 1.4f;
                }
            } else {   // rastejador
                float fa = m.ang * DEG2RAD;
                if (dp < 1.6f && fabsf(pos[1] - m.p[1]) < 1.5f) {
                    vel = 0;
                    if (m.cd <= 0) { jogadorDano(dificuldade() == 3 ? 3.0f : 2.0f, m.p[0], m.p[2]); m.cd = 1.0f; }
                } else if (dp < 6.0f && dp > 2.2f && m.noChao && m.cd <= 0 && mRand() < dt * 2.5f) {
                    m.vy = 7.5f; m.kx = -sinf(fa) * 10.0f; m.kz = cosf(fa) * 10.0f; m.noChao = false; m.cd = 1.4f;
                }
            }
            m.andando = vel > 0;
        } else {
            m.fuse = 0;
            goto vagar;
        }
    } else {
    vagar:
        m.tIA -= dt;
        if (m.fuga > 0) { m.fuga -= dt; vel = I.fuga; alvoAng = m.dirAng; }
        else {
            if (m.tIA <= 0) {
                if (mRand() < 0.55f) { m.andando = true; m.dirAng = mRand(0, 360); m.tIA = mRand(1.0f, 3.0f); }
                else { m.andando = false; m.tIA = mRand(1.5f, 4.0f); }
            }
            if (m.andando) { vel = I.vel; alvoAng = m.dirAng; }
        }
        // sons ocasionais
        m.somT -= dt;
        if (m.somT <= 0) { m.somT = mRand(5, 12); if (dp < 16) somMob(m, 0, 0.6f); }
    }
    if (!I.hostil || !temAlvo) {} else if (m.somT -= dt, m.somT <= 0) { m.somT = mRand(6, 14); if (dp < 16) somMob(m, 0, 0.6f); }

    // vira devagar na direcao desejada
    if (vivoAI) {
        float d = mWrap(alvoAng - m.ang);
        float passo = 280.0f * dt;
        if (d > passo) d = passo; else if (d < -passo) d = -passo;
        m.ang = mWrap(m.ang + d);
        if (fabsf(mWrap(alvoAng - m.ang)) > 70.0f) vel *= 0.2f;
    } else vel = 0;

    // cabeca olha para o jogador de perto
    float alvoCY = 0, alvoCX = 0;
    if (vivoAI && dp < 8.0f && !parado) {
        float a = atan2f(-dxp, dzp) * RAD2DEG;
        alvoCY = mWrap(a - m.ang);
        if (alvoCY > 50) alvoCY = 50; if (alvoCY < -50) alvoCY = -50;
        float dy = (pos[1] + ALTURA_OLHOS) - (m.p[1] + I.alt * 0.8f);
        alvoCX = -atan2f(dy, dp + 0.01f) * RAD2DEG;
        if (alvoCX > 35) alvoCX = 35; if (alvoCX < -35) alvoCX = -35;
    }
    float k = dt * 8.0f; if (k > 1) k = 1;
    m.cabY += (alvoCY - m.cabY) * k;
    m.cabX += (alvoCX - m.cabX) * k;

    // fisica
    bool agua = isLiquidId(bloco((int)floorf(m.p[0]), (int)floorf(m.p[1] + 0.2f), (int)floorf(m.p[2])));
    bool aguaCorpo = isLiquidId(bloco((int)floorf(m.p[0]), (int)floorf(m.p[1] + I.alt * 0.5f), (int)floorf(m.p[2])));
    if (agua) {
        vel *= 0.6f;
        m.vy -= 8.0f * dt;
        if (m.vy < -2.0f) m.vy = -2.0f;
        if (aguaCorpo && m.vy < 1.5f) m.vy += 22.0f * dt;
    } else {
        m.vy -= 28.0f * dt;
        if (m.vy < -40.0f) m.vy = -40.0f;
        if (m.tipo == M_GALINHA && m.vy < -1.3f) m.vy = -1.3f;   // galinha plana
    }
    float ox = m.p[0], oz = m.p[2];
    float fa = m.ang * DEG2RAD;
    float mx = -sinf(fa) * vel + m.kx, mz = cosf(fa) * vel + m.kz;
    bool bateu = moverM(m, 0, mx * dt);
    if (moverM(m, 2, mz * dt)) bateu = true;
    if (bateu && m.tipo == M_RASTEJADOR && vel > 0 && m.morte <= 0 && !agua) { if (m.vy < 3.2f) m.vy = 3.2f; }   // sobe paredes
    else if (bateu && m.noChao && vel > 0 && m.morte <= 0) m.vy = 8.3f;   // pula degraus
    else if (bateu && agua && vel > 0) m.vy = 3.0f;
    float ek = 1.0f - 8.0f * dt; if (ek < 0) ek = 0;
    m.kx *= ek; m.kz *= ek;
    if (moverM(m, 1, m.vy * dt)) { m.noChao = m.vy < 0; m.vy = 0; }
    else m.noChao = false;
    if (m.p[1] < -10) { m.vivo = false; return; }

    // animacao das pernas
    float sp = sqrtf((m.p[0] - ox) * (m.p[0] - ox) + (m.p[2] - oz) * (m.p[2] - oz)) / dt;
    float alvoWS = sp * 0.2f; if (alvoWS > 1.0f) alvoWS = 1.0f;
    float kw = dt * 8.0f; if (kw > 1) kw = 1;
    m.ws += (alvoWS - m.ws) * kw;
    m.wp += m.ws * 20.0f * dt;
    if (m.tipo == M_GALINHA) m.flap += dt * (m.noChao ? 0.0f : 28.0f);
    (void)idx;
}

static int escolheHostil() {
    float r = mRand();
    return r < 0.35f ? M_ZUMBI : r < 0.55f ? M_CREEPER : r < 0.80f ? M_ARQUEIRO : M_RASTEJADOR;
}

static void mobsAtualizar(float dt) {
    flechasAtualizar(dt);
    for (int i = 0; i < MAXMOB; i++) if (g_mob[i].vivo) mobUm(g_mob[i], i, dt);

    // jogador: tempos, recuo, regeneracao
    if (jogInv > 0) jogInv -= dt;
    if (flashJog > 0) flashJog -= dt;
    if (msgMorte > 0) {
        msgMorte -= dt;
        if (msgMorte <= 0 && vidaJog <= 0) {
            for (int i = 0; i < MAXMOB; i++) if (g_mob[i].vivo && MI[g_mob[i].tipo].hostil) g_mob[i].vivo = false;
            jogadorReviver();
        }
    }
    if (modoAtual == 0 && vidaJog > 0 && vidaJog < 20) {
        regenJog += dt;
        if (regenJog >= 4.0f) { regenJog = 0; vidaJog += 1; if (vidaJog > 20) vidaJog = 20; }
    }

    // novos mobs
    bool hostis = modoAtual == 0 && dificuldade() > 0 && vidaJog > 0 && luzDia() < 0.6f;   // so de noite
    int maxH = dificuldade() == 1 ? 2 : dificuldade() == 2 ? 3 : 4;
    g_tSpawnH -= dt; g_tSpawnA -= dt;
    if (g_tSpawnH <= 0) {
        g_tSpawnH = mRand(8, 14);
        if (hostis && contaMobs(true) < maxH) {
            for (int tent = 0; tent < 12; tent++) {
                float a = mRand(0, 6.2832f), d = mRand(12, 22);
                if (criarMob(escolheHostil(), pos[0] + cosf(a) * d, pos[2] + sinf(a) * d) >= 0) break;
            }
        }
    }
    if (g_tSpawnA <= 0) {
        g_tSpawnA = 25;
        if (contaMobs(false) < 7) {
            for (int tent = 0; tent < 12; tent++) {
                float a = mRand(0, 6.2832f), d = mRand(18, 40);
                if (criarMob(rand() % 4, pos[0] + cosf(a) * d, pos[2] + sinf(a) * d) >= 0) break;
            }
        }
    }
    // some quem esta longe demais ou nao tem mais razao de existir
    for (int i = 0; i < MAXMOB; i++) {
        Mob& m = g_mob[i];
        if (!m.vivo || !MI[m.tipo].hostil) continue;
        float dx = m.p[0] - pos[0], dz = m.p[2] - pos[2];
        if (dx * dx + dz * dz > 48 * 48 || modoAtual != 0 || dificuldade() == 0 || (luzDia() > 0.85f && dx * dx + dz * dz > 18 * 18)) m.vivo = false;
    }
}

// ---------------------------------------------------------------- modelos (caixas com pernas, do projeto de PSP)
struct MV { float x, y, z, nx, ny, nz, u, v; };
enum { R_CABECA, R_CORPO_PLANO, R_CORPO, R_PERNA_A, R_PERNA_B, R_ASA_A, R_ASA_B, R_BRACO_A, R_BRACO_B, R_BRACOJ_A, R_BRACOJ_B, R_ARA };
struct Parte { int papel; float px, py, pz; std::vector<MV> v; };
struct Modelo { std::vector<Parte> partes; int tex; };
static Modelo g_modelo[M_NTIPOS];
static Modelo g_modeloLa, g_modeloJog;
static bool g_modelosOk = false;

static void caixa(Parte& P, float x0, float y0, float z0, float x1, float y1, float z1,
                  int tx, int ty, int w, int h, int d, bool mirror, float grow) {
    const float W = 64, H = 32;
    x0 -= grow; y0 -= grow; z0 -= grow; x1 += grow; y1 += grow; z1 += grow;
    int face = 0;
    static const float NN[6][3] = { { 0, -1, 0 }, { -1, 0, 0 }, { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, -1 }, { 0, 0, 1 } };
    #define POLY(ax,ay,az, bx,by,bz, cx,cy,cz, dx,dy,dz, U0,V0,U1,V1) { \
        float u0 = (U0), v0 = (V0), u1 = (U1), v1 = (V1); \
        if (mirror) { float t_ = u0; u0 = u1; u1 = t_; } \
        const float* n_ = NN[face]; \
        MV a = { ax, ay, az, n_[0], n_[1], n_[2], u0, v0 }; \
        MV b = { bx, by, bz, n_[0], n_[1], n_[2], u1, v0 }; \
        MV c = { cx, cy, cz, n_[0], n_[1], n_[2], u1, v1 }; \
        MV e = { dx, dy, dz, n_[0], n_[1], n_[2], u0, v1 }; \
        P.v.push_back(a); P.v.push_back(b); P.v.push_back(c); \
        P.v.push_back(c); P.v.push_back(e); P.v.push_back(a); face++; }
    float lu0 = (tx + d) / W, lu1 = tx / W, ru0 = (tx + 2 * d + w) / W, ru1 = (tx + d + w) / W;
    if (mirror) { float a = lu0, b = lu1; lu0 = ru0; lu1 = ru1; ru0 = a; ru1 = b; }
    POLY(x1,y0,z1, x0,y0,z1, x0,y0,z0, x1,y0,z0, (tx + d + w) / W, ty / H, (tx + d) / W, (ty + d) / H)
    POLY(x0,y0,z0, x0,y0,z1, x0,y1,z1, x0,y1,z0, lu0, (ty + d) / H, lu1, (ty + d + h) / H)
    POLY(x1,y0,z1, x1,y0,z0, x1,y1,z0, x1,y1,z1, ru0, (ty + d) / H, ru1, (ty + d + h) / H)
    POLY(x1,y1,z0, x0,y1,z0, x0,y1,z1, x1,y1,z1, (tx + d + 2 * w) / W, (ty + d) / H, (tx + d + w) / W, ty / H)
    POLY(x1,y0,z0, x0,y0,z0, x0,y1,z0, x1,y1,z0, (tx + d + w) / W, (ty + d) / H, (tx + d) / W, (ty + d + h) / H)
    POLY(x0,y0,z1, x1,y0,z1, x1,y1,z1, x0,y1,z1, (tx + 2 * d + 2 * w) / W, (ty + d) / H, (tx + 2 * d + w) / W, (ty + d + h) / H)
    #undef POLY
}

static void parte(Modelo& M, int papel, float px, float py, float pz,
                  float x0, float y0, float z0, float x1, float y1, float z1,
                  int tx, int ty, int w, int h, int d, bool mirror = false, float grow = 0) {
    Parte P; P.papel = papel; P.px = px; P.py = py; P.pz = pz;
    caixa(P, x0, y0, z0, x1, y1, z1, tx, ty, w, h, d, mirror, grow);
    M.partes.push_back(P);
}

// gira (z depois y) e desloca os vertices de uma parte ja montada (usado nas patas do rastejador)
static void rotParte(Parte& P, float rz, float ry, float tx, float ty, float tz) {
    float cz = cosf(rz), sz = sinf(rz), cy = cosf(ry), sy = sinf(ry);
    for (size_t i = 0; i < P.v.size(); i++) {
        MV& v = P.v[i];
        float x = v.x * cz - v.y * sz, y = v.x * sz + v.y * cz, z = v.z;
        v.x = x * cy + z * sy + tx; v.y = y + ty; v.z = -x * sy + z * cy + tz;
        float nx = v.nx * cz - v.ny * sz, ny = v.nx * sz + v.ny * cz, nz = v.nz;
        v.nx = nx * cy + nz * sy; v.ny = ny; v.nz = -nx * sy + nz * cy;
    }
}

static void mobsModelos() {
    if (g_modelosOk) return;
    g_modelosOk = true;
    Modelo* M;
    // porco
    M = &g_modelo[M_PORCO]; M->tex = 0;
    parte(*M, R_CABECA, 0, 12, -6, -4, -4, -8, 4, 4, 0, 0, 0, 8, 8, 8);
    parte(*M, R_CABECA, 0, 12, -6, -2, 0, -9, 2, 3, -8, 16, 16, 4, 3, 1);
    parte(*M, R_CORPO_PLANO, 0, 11, 2, -5, -10, -7, 5, 6, 1, 28, 8, 10, 16, 8);
    parte(*M, R_PERNA_A, -3, 18, 7, -2, 0, -2, 2, 6, 2, 0, 16, 4, 6, 4);
    parte(*M, R_PERNA_B, 3, 18, 7, -2, 0, -2, 2, 6, 2, 0, 16, 4, 6, 4);
    parte(*M, R_PERNA_B, -3, 18, -5, -2, 0, -2, 2, 6, 2, 0, 16, 4, 6, 4);
    parte(*M, R_PERNA_A, 3, 18, -5, -2, 0, -2, 2, 6, 2, 0, 16, 4, 6, 4);
    // vaca
    M = &g_modelo[M_VACA]; M->tex = 1;
    parte(*M, R_CABECA, 0, 4, -8, -4, -4, -6, 4, 4, 0, 0, 0, 8, 8, 6);
    parte(*M, R_CABECA, 0, 4, -8, -5, -5, -4, -4, -2, -3, 22, 0, 1, 3, 1);
    parte(*M, R_CABECA, 0, 4, -8, 4, -5, -4, 5, -2, -3, 22, 0, 1, 3, 1);
    parte(*M, R_CORPO_PLANO, 0, 5, 2, -6, -10, -7, 6, 8, 3, 18, 4, 12, 18, 10);
    parte(*M, R_CORPO_PLANO, 0, 5, 2, -2, 2, -8, 2, 8, -7, 52, 0, 4, 6, 1);
    parte(*M, R_PERNA_A, -4, 12, 7, -2, 0, -2, 2, 12, 2, 0, 16, 4, 12, 4);
    parte(*M, R_PERNA_B, 4, 12, 7, -2, 0, -2, 2, 12, 2, 0, 16, 4, 12, 4);
    parte(*M, R_PERNA_B, -4, 12, -6, -2, 0, -2, 2, 12, 2, 0, 16, 4, 12, 4);
    parte(*M, R_PERNA_A, 4, 12, -6, -2, 0, -2, 2, 12, 2, 0, 16, 4, 12, 4);
    // ovelha (pele) e la
    M = &g_modelo[M_OVELHA]; M->tex = 2;
    parte(*M, R_CABECA, 0, 6, -8, -3, -4, -6, 3, 2, 2, 0, 0, 6, 6, 8);
    parte(*M, R_CORPO_PLANO, 0, 5, 2, -4, -10, -7, 4, 6, -1, 28, 8, 8, 16, 6);
    parte(*M, R_PERNA_A, -3, 12, 7, -2, 0, -2, 2, 12, 2, 0, 16, 4, 12, 4);
    parte(*M, R_PERNA_B, 3, 12, 7, -2, 0, -2, 2, 12, 2, 0, 16, 4, 12, 4);
    parte(*M, R_PERNA_B, -3, 12, -5, -2, 0, -2, 2, 12, 2, 0, 16, 4, 12, 4);
    parte(*M, R_PERNA_A, 3, 12, -5, -2, 0, -2, 2, 12, 2, 0, 16, 4, 12, 4);
    M = &g_modeloLa; M->tex = 3;
    parte(*M, R_CABECA, 0, 6, -8, -3, -4, -4, 3, 2, 2, 0, 0, 6, 6, 6, false, 0.6f);
    parte(*M, R_CORPO_PLANO, 0, 5, 2, -4, -10, -7, 4, 6, -1, 28, 8, 8, 16, 6, false, 1.75f);
    parte(*M, R_PERNA_A, -3, 12, 7, -2, 0, -2, 2, 6, 2, 0, 16, 4, 6, 4, false, 0.5f);
    parte(*M, R_PERNA_B, 3, 12, 7, -2, 0, -2, 2, 6, 2, 0, 16, 4, 6, 4, false, 0.5f);
    parte(*M, R_PERNA_B, -3, 12, -5, -2, 0, -2, 2, 6, 2, 0, 16, 4, 6, 4, false, 0.5f);
    parte(*M, R_PERNA_A, 3, 12, -5, -2, 0, -2, 2, 6, 2, 0, 16, 4, 6, 4, false, 0.5f);
    // galinha
    M = &g_modelo[M_GALINHA]; M->tex = 4;
    parte(*M, R_CABECA, 0, 15, -4, -2, -6, -2, 2, 0, 1, 0, 0, 4, 6, 3);
    parte(*M, R_CABECA, 0, 15, -4, -2, -4, -4, 2, -2, -2, 14, 0, 4, 2, 2);
    parte(*M, R_CABECA, 0, 15, -4, -1, -2, -3, 1, 0, -1, 14, 4, 2, 2, 2);
    parte(*M, R_CORPO_PLANO, 0, 16, 0, -3, -4, -3, 3, 4, 3, 0, 9, 6, 8, 6);
    parte(*M, R_PERNA_A, -2, 19, 1, -1, 0, -3, 2, 5, 0, 26, 0, 3, 5, 3);
    parte(*M, R_PERNA_B, 1, 19, 1, -1, 0, -3, 2, 5, 0, 26, 0, 3, 5, 3);
    parte(*M, R_ASA_A, -4, 13, 0, 0, 0, -3, 1, 4, 3, 24, 13, 1, 4, 6);
    parte(*M, R_ASA_B, 4, 13, 0, -1, 0, -3, 0, 4, 3, 24, 13, 1, 4, 6);
    // zumbi
    M = &g_modelo[M_ZUMBI]; M->tex = 5;
    parte(*M, R_CABECA, 0, 0, 0, -4, -8, -4, 4, 0, 4, 0, 0, 8, 8, 8);
    parte(*M, R_CORPO, 0, 0, 0, -4, 0, -2, 4, 12, 2, 16, 16, 8, 12, 4);
    parte(*M, R_BRACO_A, -5, 2, 0, -3, -2, -2, 1, 10, 2, 40, 16, 4, 12, 4);
    parte(*M, R_BRACO_B, 5, 2, 0, -1, -2, -2, 3, 10, 2, 40, 16, 4, 12, 4, true);
    parte(*M, R_PERNA_A, -2, 12, 0, -2, 0, -2, 2, 12, 2, 0, 16, 4, 12, 4);
    parte(*M, R_PERNA_B, 2, 12, 0, -2, 0, -2, 2, 12, 2, 0, 16, 4, 12, 4, true);
    // jogador (mesmas caixas do zumbi, bracos pendurados; a textura e a skin escolhida)
    M = &g_modeloJog; M->tex = -1;
    parte(*M, R_CABECA, 0, 0, 0, -4, -8, -4, 4, 0, 4, 0, 0, 8, 8, 8);
    parte(*M, R_CORPO, 0, 0, 0, -4, 0, -2, 4, 12, 2, 16, 16, 8, 12, 4);
    parte(*M, R_BRACOJ_A, -5, 2, 0, -3, -2, -2, 1, 10, 2, 40, 16, 4, 12, 4);
    parte(*M, R_BRACOJ_B, 5, 2, 0, -1, -2, -2, 3, 10, 2, 40, 16, 4, 12, 4, true);
    parte(*M, R_PERNA_A, -2, 12, 0, -2, 0, -2, 2, 12, 2, 0, 16, 4, 12, 4);
    parte(*M, R_PERNA_B, 2, 12, 0, -2, 0, -2, 2, 12, 2, 0, 16, 4, 12, 4, true);
    // arqueiro de ossos (desenho proprio: cranio largo, costelas finas, aljava nas costas)
    M = &g_modelo[M_ARQUEIRO]; M->tex = 7;
    parte(*M, R_CABECA, 0, 0, 0, -5, -8, -4, 5, 0, 4, 0, 0, 10, 8, 8);
    parte(*M, R_CORPO, 0, 0, 0, -4, 1, -1.5f, 4, 8, 1.5f, 36, 0, 8, 7, 3);
    parte(*M, R_CORPO, 0, 0, 0, -1, 8, -1, 1, 10, 1, 0, 16, 2, 2, 2);
    parte(*M, R_CORPO, 0, 0, 0, -3, 10, -1.5f, 3, 13, 1.5f, 8, 16, 6, 3, 3);
    parte(*M, R_CORPO, 0, 0, 0, -1.5f, 0, 1.5f, 1.5f, 8, 3.5f, 42, 16, 3, 8, 2);
    parte(*M, R_BRACO_A, -6, 2, 0, -1, -1, -1, 1, 12, 1, 26, 16, 2, 13, 2);
    parte(*M, R_BRACO_B, 6, 2, 0, -1, -1, -1, 1, 12, 1, 26, 16, 2, 13, 2, true);
    parte(*M, R_PERNA_A, -2, 13, 0, -1, 0, -1, 1, 11, 1, 34, 16, 2, 11, 2);
    parte(*M, R_PERNA_B, 2, 13, 0, -1, 0, -1, 1, 11, 1, 34, 16, 2, 11, 2, true);
    // rastejador (desenho proprio: 6 patas dobradas, abdomen listrado, 4 olhos)
    M = &g_modelo[M_RASTEJADOR]; M->tex = 8;
    parte(*M, R_CABECA, 0, 18, -6.5f, -3, -2.5f, -3, 3, 2.5f, 3, 0, 0, 6, 5, 6);
    parte(*M, R_CORPO, 0, 18, -1, -3, -2.5f, -2.5f, 3, 2.5f, 2.5f, 24, 0, 6, 5, 5);
    parte(*M, R_CORPO, 0, 18, 8, -4, -4, -6, 4, 4, 6, 0, 12, 8, 8, 12);
    static const float fan[3] = { -0.55f, 0.0f, 0.55f }, zp[3] = { -3.0f, -1.0f, 1.0f };
    for (int lado = 0; lado < 2; lado++)
        for (int i = 0; i < 3; i++) {
            float sg = lado == 0 ? -1.0f : 1.0f, yaw = fan[i] * -sg;
            // segmento de cima: sobe para fora; segmento de baixo: desce ate o chao
            float a1 = 0.8f * -sg, a2 = -1.35f * -sg;
            float jx = sg * 10.0f * cosf(0.8f), jy = -10.0f * sinf(0.8f);
            Parte up, lo;
            for (int sgm = 0; sgm < 2; sgm++) {
                Parte P; P.papel = R_ARA; P.px = sg * 3.0f; P.py = 21.0f; P.pz = zp[i];
                if (sg < 0) caixa(P, -10, -1, -1, 0, 1, 1, 40, 12, 10, 2, 2, false, 0);
                else        caixa(P, 0, -1, -1, 10, 1, 1, 40, 12, 10, 2, 2, true, 0);
                if (sgm == 0) rotParte(P, a1, 0, 0, 0, 0);
                else { rotParte(P, a2, 0, 0, 0, 0); rotParte(P, 0, 0, jx, jy, 0); }
                rotParte(P, 0, yaw, 0, 0, 0);
                M->partes.push_back(P);
            }
        }
    // creeper
    M = &g_modelo[M_CREEPER]; M->tex = 6;
    parte(*M, R_CABECA, 0, 6, 0, -4, -8, -4, 4, 0, 4, 0, 0, 8, 8, 8);
    parte(*M, R_CORPO, 0, 6, 0, -4, 0, -2, 4, 12, 2, 16, 16, 8, 12, 4);
    parte(*M, R_PERNA_A, -2, 18, 4, -2, 0, -2, 2, 6, 2, 0, 16, 4, 6, 4);
    parte(*M, R_PERNA_B, 2, 18, 4, -2, 0, -2, 2, 6, 2, 0, 16, 4, 6, 4);
    parte(*M, R_PERNA_B, -2, 18, -4, -2, 0, -2, 2, 6, 2, 0, 16, 4, 6, 4);
    parte(*M, R_PERNA_A, 2, 18, -4, -2, 0, -2, 2, 6, 2, 0, 16, 4, 6, 4);
}

// ---------------------------------------------------------------- desenho
static Tx g_mtx[9];   // 0 porco, 1 vaca, 2 ovelha, 3 la, 4 galinha, 5 zumbi, 6 creeper, 7 arqueiro, 8 rastejador

// texturas das duas criaturas novas, pintadas pelo proprio codigo (64x32)
static void pxSet(unsigned char* b, int x, int y, int r, int g, int bl) {
    if (x < 0 || y < 0 || x >= 64 || y >= 32) return;
    unsigned char* p = b + (y * 64 + x) * 4;
    p[0] = (unsigned char)r; p[1] = (unsigned char)g; p[2] = (unsigned char)bl; p[3] = 255;
}
static void pxRet(unsigned char* b, int x0, int y0, int w, int h, int r, int g, int bl) {
    for (int y = y0; y < y0 + h; y++) for (int x = x0; x < x0 + w; x++) pxSet(b, x, y, r, g, bl);
}
// pinta as 6 faces de uma caixa (mesma organizacao do caixa()): cima, baixo, lados, frente, costas
static void pintaCaixa(unsigned char* b, int tx, int ty, int w, int h, int d, int r, int g, int bl, unsigned seed) {
    int R[6][5] = { { tx + d, ty, w, d, 115 }, { tx + d + w, ty, w, d, 65 }, { tx, ty + d, d, h, 88 },
                    { tx + d, ty + d, w, h, 100 }, { tx + d + w, ty + d, d, h, 88 }, { tx + 2 * d + w, ty + d, w, h, 80 } };
    for (int k = 0; k < 6; k++)
        for (int y = R[k][1]; y < R[k][1] + R[k][3]; y++)
            for (int x = R[k][0]; x < R[k][0] + R[k][2]; x++) {
                seed = seed * 1664525u + 1013904223u;
                int n = (int)((seed >> 24) & 15) - 7;
                int sh = R[k][4];
                pxSet(b, x, y, r * sh / 100 + n, g * sh / 100 + n, bl * sh / 100 + n);
            }
}
static void pintaCriaturas(unsigned char* sk, unsigned char* sp) {
    memset(sk, 0, 64 * 32 * 4); memset(sp, 0, 64 * 32 * 4);
    // arqueiro: osso marfim
    pintaCaixa(sk, 0, 0, 10, 8, 8, 214, 206, 178, 11);     // cranio
    pintaCaixa(sk, 36, 0, 8, 7, 3, 200, 192, 166, 12);     // costelas
    pintaCaixa(sk, 0, 16, 2, 2, 2, 190, 182, 156, 13);     // coluna
    pintaCaixa(sk, 8, 16, 6, 3, 3, 196, 188, 162, 14);     // bacia
    pintaCaixa(sk, 26, 16, 2, 13, 2, 206, 198, 170, 15);   // braco
    pintaCaixa(sk, 34, 16, 2, 11, 2, 206, 198, 170, 16);   // perna
    pintaCaixa(sk, 42, 16, 3, 8, 2, 112, 72, 42, 17);      // aljava
    // rosto (frente do cranio: x 8..18, y 8..16)
    pxRet(sk, 9, 10, 3, 2, 22, 22, 34); pxRet(sk, 15, 10, 3, 2, 22, 22, 34);
    pxSet(sk, 10, 11, 90, 255, 230); pxSet(sk, 16, 11, 90, 255, 230);
    pxRet(sk, 12, 12, 2, 2, 40, 36, 44);
    for (int x = 9; x < 17; x++) pxSet(sk, x, 15, (x & 1) ? 230 : 70, (x & 1) ? 224 : 64, (x & 1) ? 200 : 60);
    // costelas: frestas escuras (frente x 39..47, y 3..10)
    for (int y = 4; y < 10; y += 2) pxRet(sk, 39, y, 8, 1, 60, 54, 48);
    for (int y = 4; y < 10; y += 2) pxRet(sk, 39 + 3 + 8, y, 8, 1, 60, 54, 48);   // costas
    // juntas dos bracos/pernas
    for (int x = 0; x < 8; x++) { pxSet(sk, 26 + x, 25, 120, 112, 96); pxSet(sk, 34 + x, 24, 120, 112, 96); }
    // rastejador: casca escura azul-esverdeada com listras laranja
    pintaCaixa(sp, 0, 0, 6, 5, 6, 40, 58, 66, 21);         // cabeca
    pintaCaixa(sp, 24, 0, 6, 5, 5, 46, 66, 74, 22);        // torax
    pintaCaixa(sp, 0, 12, 8, 8, 12, 34, 50, 58, 23);       // abdomen
    pintaCaixa(sp, 40, 12, 10, 2, 2, 52, 72, 80, 24);      // pata
    pxSet(sp, 7, 7, 255, 160, 30); pxSet(sp, 10, 7, 255, 160, 30); pxSet(sp, 8, 9, 255, 120, 20); pxSet(sp, 9, 9, 255, 120, 20);
    for (int y = 12; y < 24; y++) { pxSet(sp, 15, y, 235, 120, 30); pxSet(sp, 16, y, 235, 120, 30); }   // faixa no topo
    for (int y = 12 + 12; y < 12 + 12 + 8; y += 3) pxRet(sp, 12, y, 8, 1, 235, 120, 30);        // listras dos lados e costas
    for (int x = 40 + 2; x < 40 + 2 + 10; x += 5) pxRet(sp, x, 14, 1, 2, 235, 120, 30);
}

static void mobsRecursos() {
    static const char* N[7] = { "mob/pig.png", "mob/cow.png", "mob/sheep.png", "mob/sheep_fur.png",
                                "mob/chicken.png", "mob/zombie.png", "mob/creeper.png" };
    for (int i = 0; i < 7; i++) {
        txLoad(g_mtx[i], N[i]);
        if (g_mtx[i].id) {
            glBindTexture(GL_TEXTURE_2D, g_mtx[i].id);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        }
    }
    {   // texturas proprias do arqueiro e do rastejador
        static unsigned char sk[64 * 32 * 4], sp[64 * 32 * 4];
        pintaCriaturas(sk, sp);
        for (int i = 0; i < 2; i++) {
            unsigned id = 0;
            glGenTextures(1, &id);
            glBindTexture(GL_TEXTURE_2D, id);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 64, 32, 0, GL_RGBA, GL_UNSIGNED_BYTE, i == 0 ? sk : sp);
            g_mtx[7 + i].id = id; g_mtx[7 + i].w = 64; g_mtx[7 + i].h = 32;
        }
    }
    mobsModelos();
}

static void desenhaModelo(const Modelo& M, const Mob& m, float pend, float hx, float hy, float bob, bool zumbi) {
    glBindTexture(GL_TEXTURE_2D, M.tex < 0 ? U.skin.id : g_mtx[M.tex].id);
    for (size_t i = 0; i < M.partes.size(); i++) {
        const Parte& P = M.partes[i];
        float rx = 0, ry = 0, rz = 0;
        switch (P.papel) {
            case R_CABECA: rx = hx; ry = hy; break;
            case R_CORPO_PLANO: rx = 90.0f * DEG2RAD; break;
            case R_PERNA_A: rx = pend; break;
            case R_PERNA_B: rx = -pend; break;
            case R_ASA_A: rz = bob; break;
            case R_ASA_B: rz = -bob; break;
            case R_ARA: ry = cosf(m.wp * 1.3f + P.pz * 2.0f + (P.px > 0 ? 1.57f : 0.0f)) * 0.5f * m.ws; break;
            case R_BRACOJ_A: rx = -pend * 0.7f; break;
            case R_BRACOJ_B: rx = pend * 0.7f; break;
            case R_BRACO_A: case R_BRACO_B: {
                float s = P.papel == R_BRACO_A ? 1.0f : -1.0f;
                rx = -1.5708f - s * sinf(m.idade * 4.0f) * 0.05f;
                rz = s * (cosf(m.idade * 5.4f) * 0.05f + 0.05f);
                break; }
        }
        (void)zumbi;
        glPushMatrix();
        glTranslatef(P.px, P.py, P.pz);
        if (rz != 0) glRotatef(rz * RAD2DEG, 0, 0, 1);
        if (ry != 0) glRotatef(ry * RAD2DEG, 0, 1, 0);
        if (rx != 0) glRotatef(rx * RAD2DEG, 1, 0, 0);
        glVertexPointer(3, GL_FLOAT, sizeof(MV), &P.v[0].x);
        glNormalPointer(GL_FLOAT, sizeof(MV), &P.v[0].nx);
        glTexCoordPointer(2, GL_FLOAT, sizeof(MV), &P.v[0].u);
        glDrawArrays(GL_TRIANGLES, 0, (GLsizei)P.v.size());
        glPopMatrix();
    }
}

static void mobsDesenhar() {
    flechasDesenhar();
    bool algum = false;
    for (int i = 0; i < MAXMOB; i++) if (g_mob[i].vivo) { algum = true; break; }
    if (!algum || !g_mtx[0].id) return;

    static const float amb[4] = { 0.42f, 0.42f, 0.42f, 1 }, zero[4] = { 0, 0, 0, 1 };
    static const float dif[4] = { 0.62f, 0.62f, 0.62f, 1 }, luz[4] = { 0.3f, 1.0f, 0.5f, 0 };
    glDisable(GL_CULL_FACE);
    glEnable(GL_TEXTURE_2D);
    glEnable(GL_ALPHA_TEST);
    glAlphaFunc(GL_GREATER, 0.5f);
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    glEnable(GL_NORMALIZE);
    glEnable(GL_COLOR_MATERIAL);
    glLightModelfv(GL_LIGHT_MODEL_AMBIENT, amb);
    glLightfv(GL_LIGHT0, GL_AMBIENT, zero);
    glLightfv(GL_LIGHT0, GL_DIFFUSE, dif);
    glLightfv(GL_LIGHT0, GL_POSITION, luz);       // direcao fixa no mundo (matriz atual = camera)
    glDisableClientState(GL_COLOR_ARRAY);
    glEnableClientState(GL_NORMAL_ARRAY);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);

    float yr = yaw * PI / 180.0f, fx = sinf(yr), fz = -cosf(yr);
    for (int i = 0; i < MAXMOB; i++) {
        const Mob& m = g_mob[i];
        if (!m.vivo) continue;
        float dx = m.p[0] - pos[0], dz = m.p[2] - pos[2];
        if (dx * dx + dz * dz > 50 * 50) continue;
        if (!g_tp && pitch < 55 && pitch > -55 && dx * fx + dz * fz < -2.5f) continue;

        const Modelo& M = g_modelo[m.tipo];
        float pend = cosf(m.wp * 0.6662f) * 1.4f * m.ws;
        float hx = m.cabX * DEG2RAD, hy = m.cabY * DEG2RAD;
        float bob = 0;
        if (m.tipo == M_GALINHA) bob = (sinf(m.flap) + 1.0f) * (m.noChao ? 0.0f : 1.0f);

        float sxz = 1.0f / 16.0f, sy = 1.0f / 16.0f;
        bool piscar = false;
        if (m.tipo == M_CREEPER && m.fuse > 0) {
            float gs = m.fuse / 1.5f; if (gs > 1) gs = 1;
            float wob = 1.0f + sinf(gs * 100.0f) * gs * 0.01f;
            float g = gs * gs; g = g * g;
            sxz *= (1.0f + g * 0.4f) * wob;
            sy *= (1.0f + g * 0.1f) / wob;
            piscar = ((int)(gs * 10.0f)) & 1;
        }

        glPushMatrix();
        glTranslatef(m.p[0], m.p[1], m.p[2]);
        glRotatef(180.0f - m.ang, 0, 1, 0);
        if (m.morte > 0) {
            float fall = sqrtf(m.morte * 1.6f); if (fall > 1) fall = 1;
            glRotatef(fall * 90.0f, 0, 0, 1);
        }
        glScalef(-sxz, -sy, sxz);
        glTranslatef(0, -24.125f, 0);

        float cr = 1, cg = 1, cb = 1;
        if (m.hurt > 0 || m.morte > 0) { cg = 0.55f; cb = 0.55f; }
        if (piscar) glDisable(GL_LIGHTING);
        glColor4f(cr, cg, cb, 1);
        desenhaModelo(M, m, pend, hx, hy, bob, m.tipo == M_ZUMBI);
        if (m.tipo == M_OVELHA) {
            glColor4f(m.cor[0] * cr, m.cor[1] * cg, m.cor[2] * cb, 1);
            desenhaModelo(g_modeloLa, m, pend, hx, hy, 0, false);
        }
        if (piscar) glEnable(GL_LIGHTING);
        glPopMatrix();
    }

    glDisable(GL_LIGHTING);
    glDisable(GL_LIGHT0);
    glDisable(GL_NORMALIZE);
    glDisable(GL_COLOR_MATERIAL);
    glDisableClientState(GL_NORMAL_ARRAY);
    glEnableClientState(GL_COLOR_ARRAY);
    glColor4f(1, 1, 1, 1);
    glEnable(GL_CULL_FACE);
}

// o proprio jogador, visto de fora (opcao Third Person)
static void jogadorDesenhar() {
    if (!U.skin.id) return;
    mobsModelos();
    static const float amb[4] = { 0.42f, 0.42f, 0.42f, 1 }, zero[4] = { 0, 0, 0, 1 };
    static const float dif[4] = { 0.62f, 0.62f, 0.62f, 1 }, luz[4] = { 0.3f, 1.0f, 0.5f, 0 };
    glBindTexture(GL_TEXTURE_2D, U.skin.id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_TEXTURE_2D);
    glEnable(GL_ALPHA_TEST);
    glAlphaFunc(GL_GREATER, 0.5f);
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    glEnable(GL_NORMALIZE);
    glEnable(GL_COLOR_MATERIAL);
    glLightModelfv(GL_LIGHT_MODEL_AMBIENT, amb);
    glLightfv(GL_LIGHT0, GL_AMBIENT, zero);
    glLightfv(GL_LIGHT0, GL_DIFFUSE, dif);
    glLightfv(GL_LIGHT0, GL_POSITION, luz);
    glDisableClientState(GL_COLOR_ARRAY);
    glEnableClientState(GL_NORMAL_ARRAY);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);

    float pend = optAnimaPers() ? cosf(g_jwp * 0.6662f) * 1.4f * g_jws : 0.0f;
    float hx = -pitch * DEG2RAD;
    Mob dummy; memset(&dummy, 0, sizeof(dummy));
    float s = 1.0f / 16.0f;
    glPushMatrix();
    glTranslatef(pos[0], pos[1], pos[2]);
    glRotatef(yaw, 0, 1, 0);
    glScalef(-s, -s, s);
    glTranslatef(0, -24.125f, 0);
    if (flashJog > 0) glColor4f(1, 0.55f, 0.55f, 1); else glColor4f(1, 1, 1, 1);
    desenhaModelo(g_modeloJog, dummy, pend, hx, 0, 0, false);
    glPopMatrix();

    glDisable(GL_LIGHTING);
    glDisable(GL_LIGHT0);
    glDisable(GL_NORMALIZE);
    glDisable(GL_COLOR_MATERIAL);
    glDisableClientState(GL_NORMAL_ARRAY);
    glEnableClientState(GL_COLOR_ARRAY);
    glColor4f(1, 1, 1, 1);
    glEnable(GL_CULL_FACE);
}

#endif
