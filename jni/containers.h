// containers.h - bau e fornalha: dados, fundicao, salvar/carregar no mundo.
// Incluido pelo main.cpp depois do survival.h.
#ifndef CONTAINERS_H
#define CONTAINERS_H

#define BAU_SLOTS 27
#define MAXCONT 128
#define TEMPO_FUNDIR 10.0f

struct Cont {
    bool vivo;
    int tipo;                 // 1 = bau, 2 = fornalha
    int x, y, z;
    int frente;               // face (0 +z, 1 +x, 2 -z, 3 -x) virada para o jogador
    Pilha s[BAU_SLOTS];       // bau: 27 espacos. fornalha: 0 = entrada, 1 = combustivel, 2 = resultado
    float queima, queimaMax, prog;
};
static Cont g_cont[MAXCONT];
static int g_contSel = -1;    // container aberto na tela (-1 = nenhum)

static bool ehBau(unsigned char id) { return id == BLOCK_CHEST; }
static bool ehForn(unsigned char id) { return id == BLOCK_FURNACE || id == BLOCK_FURNACE_LIT; }
static bool ehContBloco(unsigned char id) { return ehBau(id) || ehForn(id); }

static void contLimpar() { memset(g_cont, 0, sizeof(g_cont)); g_contSel = -1; }

static int contAchar(int x, int y, int z) {
    for (int i = 0; i < MAXCONT; i++)
        if (g_cont[i].vivo && g_cont[i].x == x && g_cont[i].y == y && g_cont[i].z == z) return i;
    return -1;
}
// cria (ou zera) o registro de um bau/fornalha que acabou de ser colocado. -1 = sem espaco
static int contCriar(int x, int y, int z, int tipo, int frente) {
    int i = contAchar(x, y, z);
    if (i < 0) for (int k = 0; k < MAXCONT; k++) if (!g_cont[k].vivo) { i = k; break; }
    if (i < 0) return -1;
    memset(&g_cont[i], 0, sizeof(Cont));
    g_cont[i].vivo = true; g_cont[i].tipo = tipo;
    g_cont[i].x = x; g_cont[i].y = y; g_cont[i].z = z; g_cont[i].frente = frente & 3;
    return i;
}
// registro do bloco; cria um vazio se o bloco existe mas nao tem registro (mundo antigo)
static int contGarantir(int x, int y, int z) {
    if (!dentroXZ(x, z) || y < 0 || y >= WORLD_H) return -1;
    unsigned char id = mundo.blocos[x][z][y];
    if (!ehContBloco(id)) return -1;
    int i = contAchar(x, y, z);
    if (i >= 0) return i;
    return contCriar(x, y, z, ehBau(id) ? 1 : 2, 0);
}
static int contFrente(int x, int y, int z) {
    int i = contAchar(x, y, z);
    return i >= 0 ? g_cont[i].frente : 0;
}
// face que olha para o jogador (usada ao colocar)
static int frenteParaJogador(int bx, int bz) {
    float dx = pos[0] - (bx + 0.5f), dz = pos[2] - (bz + 0.5f);
    if (fabsf(dx) > fabsf(dz)) return dx > 0 ? 1 : 3;
    return dz > 0 ? 0 : 2;
}

// bloco quebrado: os itens guardados caem no chao
static void contQuebrar(int x, int y, int z) {
    int i = contAchar(x, y, z);
    if (i < 0) return;
    Cont& c = g_cont[i];
    if (dentroXZ(x, z) && y >= 0 && y < WORLD_H && mundo.blocos[x][z][y] == BLOCK_FURNACE_LIT) tochaMenos(x, y, z);   // apaga a luz dela
    int n = c.tipo == 1 ? BAU_SLOTS : 3;
    for (int k = 0; k < n; k++)
        if (c.s[k].n > 0 && c.s[k].id > 0) soltar(c.s[k].id, c.s[k].n, x + 0.5f, y + 0.5f, z + 0.5f, 1.2f);
    c.vivo = false;
    if (g_contSel == i) g_contSel = -1;
}

// ------------------------------------------------------------- pilhas
// poe a pilha p em um vetor de espacos; devolve quantos NAO couberam
static int pilhaAdd(Pilha* a, int cnt, const Pilha& p) {
    int n = p.n, mx = pilhaMax(p.id);
    for (int i = 0; i < cnt && n > 0; i++)
        if (a[i].n > 0 && a[i].id == p.id && a[i].n < mx) {
            int c = mx - a[i].n; if (c > n) c = n;
            a[i].n += c; n -= c;
        }
    for (int i = 0; i < cnt && n > 0; i++)
        if (a[i].n <= 0) {
            int c = n > mx ? mx : n;
            a[i].id = p.id; a[i].n = c; a[i].dano = p.dano; n -= c;
        }
    return n;
}
static void pilhaLimpa(Pilha& p) { p.id = 0; p.n = 0; p.dano = 0; }

// ------------------------------------------------------------- fundicao
// o que o item vira na fornalha (0 = nao funde)
static int fundirResultado(int id) {
    switch (id) {
        case BLOCK_ORE_IRON: return ITEM_LINGOTE;
        case BLOCK_ORE_GOLD: return ITEM_OURO;
        case ITEM_BIFE_C: return ITEM_BIFE;
        case ITEM_FRANGO_C: return ITEM_FRANGO;
        case ITEM_PORCO_C: return ITEM_PORCO;
        case BLOCK_SAND: return BLOCK_GLASS;
        case BLOCK_COBBLESTONE: return BLOCK_STONE;
        case BLOCK_LOG: return ITEM_CARVAO;
        default: return 0;
    }
}
// segundos de fogo que o combustivel da (0 = nao queima)
static float combustivelTempo(int id) {
    switch (id) {
        case ITEM_CARVAO: return 80.0f;
        case BLOCK_COAL_BLOCK: return 720.0f;
        case BLOCK_LOG: return 15.0f;
        case BLOCK_PLANKS: case BLOCK_CRAFTING_TABLE: case BLOCK_CHEST: return 7.5f;
        case ITEM_GRAVETO: return 5.0f;
        default: return 0.0f;
    }
}

static bool fornPodeFundir(const Cont& c) {
    if (c.s[0].n <= 0) return false;
    int r = fundirResultado(c.s[0].id);
    if (!r) return false;
    const Pilha& o = c.s[2];
    return o.n <= 0 || (o.id == r && o.n < pilhaMax(r));
}

static void fornAtualizar(float dt) {
    if (dt > 0.5f) dt = 0.5f;
    for (int i = 0; i < MAXCONT; i++) {
        Cont& c = g_cont[i];
        if (!c.vivo || c.tipo != 2) continue;
        if (!dentroXZ(c.x, c.z) || c.y < 0 || c.y >= WORLD_H) { c.vivo = false; continue; }
        unsigned char bid = mundo.blocos[c.x][c.z][c.y];
        if (!ehForn(bid)) { c.vivo = false; if (g_contSel == i) g_contSel = -1; continue; }
        bool pode = fornPodeFundir(c);
        if (c.queima > 0) { c.queima -= dt; if (c.queima < 0) c.queima = 0; }
        if (c.queima <= 0 && pode && c.s[1].n > 0) {
            float t = combustivelTempo(c.s[1].id);
            if (t > 0) {
                c.queima = c.queimaMax = t;
                if (--c.s[1].n <= 0) pilhaLimpa(c.s[1]);
            }
        }
        if (c.queima > 0 && pode) {
            c.prog += dt;
            if (c.prog >= TEMPO_FUNDIR) {
                c.prog = 0;
                int r = fundirResultado(c.s[0].id);
                if (c.s[2].n <= 0) { c.s[2].id = r; c.s[2].n = 1; c.s[2].dano = 0; }
                else c.s[2].n++;
                if (--c.s[0].n <= 0) pilhaLimpa(c.s[0]);
            }
        } else if (c.prog > 0) {
            c.prog -= 2.0f * dt; if (c.prog < 0) c.prog = 0;
        }
        bool acesa = c.queima > 0;
        if (acesa != (bid == BLOCK_FURNACE_LIT)) {
            mundo.blocos[c.x][c.z][c.y] = acesa ? BLOCK_FURNACE_LIT : BLOCK_FURNACE;
            if (acesa) tochaMais(c.x, c.y, c.z); else tochaMenos(c.x, c.y, c.z);   // fornalha acesa e uma fonte de luz
            editado(c.x, c.z, c.y);
        }
    }
}

// ------------------------------------------------------------- toques na tela
// toque num espaco do inventario do jogador: manda a pilha toda para o container aberto
static void contDoInventario(int i) {
    if (g_contSel < 0 || !g_cont[g_contSel].vivo || i < 0 || i >= NSLOT) return;
    Cont& c = g_cont[g_contSel];
    Pilha& p = g_inv[i];
    if (p.n <= 0) return;
    if (c.tipo == 1) {
        int sobra = pilhaAdd(c.s, BAU_SLOTS, p);
        if (sobra <= 0) pilhaLimpa(p); else p.n = sobra;
    } else {
        int alvo = -1;
        if (fundirResultado(p.id)) alvo = 0;
        else if (combustivelTempo(p.id) > 0) alvo = 1;
        if (alvo < 0) return;
        Pilha& d = c.s[alvo];
        if (d.n > 0 && d.id != p.id) {          // outro item la: troca
            Pilha t = d; d = p; p = t;
        } else {
            int sobra = pilhaAdd(&d, 1, p);
            if (sobra <= 0) pilhaLimpa(p); else p.n = sobra;
        }
    }
}
// toque num espaco do container: manda a pilha para o inventario do jogador
static void contParaInventario(int k) {
    if (g_contSel < 0 || !g_cont[g_contSel].vivo) return;
    Cont& c = g_cont[g_contSel];
    int n = c.tipo == 1 ? BAU_SLOTS : 3;
    if (k < 0 || k >= n) return;
    Pilha& p = c.s[k];
    if (p.n <= 0) return;
    int sobra = pilhaAdd(g_inv, NSLOT, p);
    if (sobra <= 0) pilhaLimpa(p); else p.n = sobra;
}

// ------------------------------------------------------------- salvar / carregar
static bool contSalvar(FILE* f) {
    int n = 0;
    for (int i = 0; i < MAXCONT; i++) if (g_cont[i].vivo) n++;
    if (fwrite("CON1", 1, 4, f) != 4 || fwrite(&n, sizeof(n), 1, f) != 1) return false;
    for (int i = 0; i < MAXCONT; i++) {
        const Cont& c = g_cont[i];
        if (!c.vivo) continue;
        int h[5] = { c.tipo, c.x, c.y, c.z, c.frente };
        float fl[3] = { c.queima, c.queimaMax, c.prog };
        int v[BAU_SLOTS * 2];
        for (int k = 0; k < BAU_SLOTS; k++) { v[k * 2] = c.s[k].id; v[k * 2 + 1] = c.s[k].n | (c.s[k].dano << 8); }
        if (fwrite(h, sizeof(h), 1, f) != 1 || fwrite(fl, sizeof(fl), 1, f) != 1 || fwrite(v, sizeof(v), 1, f) != 1) return false;
    }
    return true;
}
static void contCarregar(FILE* f) {
    char mg[4];
    int n = 0;
    if (fread(mg, 1, 4, f) != 4 || memcmp(mg, "CON1", 4) != 0 || fread(&n, sizeof(n), 1, f) != 1) return;
    if (n < 0 || n > MAXCONT) return;
    for (int i = 0; i < n; i++) {
        int h[5]; float fl[3]; int v[BAU_SLOTS * 2];
        if (fread(h, sizeof(h), 1, f) != 1 || fread(fl, sizeof(fl), 1, f) != 1 || fread(v, sizeof(v), 1, f) != 1) return;
        int tipo = h[0], x = h[1], y = h[2], z = h[3];
        if (tipo < 1 || tipo > 2 || !dentroXZ(x, z) || y < 0 || y >= WORLD_H) continue;
        unsigned char bid = mundo.blocos[x][z][y];
        if (tipo == 1 ? !ehBau(bid) : !ehForn(bid)) continue;
        int idx = contCriar(x, y, z, tipo, h[4]);
        if (idx < 0) return;
        Cont& c = g_cont[idx];
        c.queima = fl[0] > 0 && fl[0] < 1000 ? fl[0] : 0;
        c.queimaMax = fl[1] > 0 && fl[1] < 1000 ? fl[1] : 0;
        c.prog = fl[2] > 0 && fl[2] < TEMPO_FUNDIR ? fl[2] : 0;
        for (int k = 0; k < BAU_SLOTS; k++) {
            int id = v[k * 2], q = v[k * 2 + 1] & 255, dn = (v[k * 2 + 1] >> 8) & 0xFFFFFF;
            if (id > 0 && id < ITEM_FIM && q > 0 && q <= pilhaMax(id)) {
                c.s[k].id = id; c.s[k].n = q;
                c.s[k].dano = (ehFerr(id) && dn < DURAB[ferrMat(id)]) ? dn : 0;
            }
        }
    }
}

#endif
