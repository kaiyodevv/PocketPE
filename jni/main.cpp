// Etapa 6: andar, pular, quebrar e colocar blocos.
// Esquerda da tela: joystick (toque e arraste). Direita: arraste para olhar.
// Botoes: verde = pular, vermelho = quebrar, azul = colocar, quadrado de cima = trocar bloco.
#include <EGL/egl.h>
#include <GLES/gl.h>
#include <android_native_app_glue.h>
#include <stdlib.h>
#include <time.h>
#include <math.h>
#include <vector>
#include "mundo.h"
#include "world/level/levelgen/mcpegen.h"

#define TILES 16
#define PI 3.14159265f

enum { T_GRAMA, T_LADO, T_TERRA, T_PEDRA, T_AREIA, T_AGUA, T_TRONCO, T_FOLHA,
       T_CASCALHO, T_NEVE, T_GELO, T_ROCHA, T_MINERIO, T_CACTO, T_ARENITO, T_LAVA };

struct Vertice {
    float x, y, z, u, v;
    unsigned char cor[4];
};

static World mundo;
static bool pronto = false;
static std::vector<Vertice> malha[CHUNKS][CHUNKS];

//=== LOGICA (sem OpenGL)
static void gerarMundo(long semente) {
    worldGenInit(semente, 0);
    for (int x = 0; x < CHUNKS; x++)
        for (int z = 0; z < CHUNKS; z++) chunkGenerateTerrain(&mundo, x, z);
    for (int x = 0; x < CHUNKS; x++)
        for (int z = 0; z < CHUNKS; z++)
            for (int fase = 0; !chunkPostProcessPhase(&mundo, x, z, fase); fase++) {}
    worldGenFree();
}

// Blocos que nao sao cubos: nao desenha, nao colide, nao da para mirar
static bool vazio(unsigned char id) {
    return id == BLOCK_AIR || id == BLOCK_FLOWER || id == BLOCK_ROSE || id == BLOCK_TALLGRASS ||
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

static int textura(unsigned char id, int face, bool nevado) {
    if (nevado && face == 4) return T_NEVE;
    switch (id) {
        case BLOCK_GRASS: return face == 4 ? T_GRAMA : T_LADO;
        case BLOCK_DIRT: return T_TERRA;
        case BLOCK_SAND: return T_AREIA;
        case BLOCK_SANDSTONE: return T_ARENITO;
        case BLOCK_WATER: case BLOCK_CALM_WATER: return T_AGUA;
        case BLOCK_LAVA: case BLOCK_CALM_LAVA: return T_LAVA;
        case BLOCK_LOG: return T_TRONCO;
        case BLOCK_LEAVES: return T_FOLHA;
        case BLOCK_GRAVEL: case BLOCK_CLAY: return T_CASCALHO;
        case BLOCK_ICE: return T_GELO;
        case BLOCK_BEDROCK: return T_ROCHA;
        case BLOCK_CACTUS: case BLOCK_PUMPKIN: return T_CACTO;
        case BLOCK_ORE_COAL: case BLOCK_ORE_IRON: case BLOCK_ORE_GOLD: case BLOCK_ORE_DIAMOND:
        case BLOCK_ORE_REDSTONE: case BLOCK_ORE_LAPIS: return T_MINERIO;
        default: return T_PEDRA;
    }
}

// face: 0 frente(+z), 1 direita(+x), 2 tras(-z), 3 esquerda(-x), 4 topo, 5 base
static void addFace(std::vector<Vertice>& m, int face, int tile, float x, float y, float z) {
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
    for (int i = 0; i < 6; i++) {
        int k = ordem[i];
        Vertice p;
        p.x = x + c[face][k][0];
        p.y = y + c[face][k][1];
        p.z = z + c[face][k][2];
        p.u = (tile + 0.01f + uv[k][0] * 0.98f) / TILES;
        p.v = uv[k][1];
        p.cor[0] = p.cor[1] = p.cor[2] = luz[face];
        p.cor[3] = 255;
        m.push_back(p);
    }
}

// Refaz a malha de um pedaco 16x16 do mundo
static void construirChunk(int cx, int cz) {
    static const int dx[6] = { 0, 1, 0, -1, 0, 0 };
    static const int dy[6] = { 0, 0, 0, 0, 1, -1 };
    static const int dz[6] = { 1, 0, -1, 0, 0, 0 };
    std::vector<Vertice>& m = malha[cx][cz];
    m.clear();
    for (int lx = 0; lx < 16; lx++)
        for (int lz = 0; lz < 16; lz++) {
            int x = cx * 16 + lx, z = cz * 16 + lz;
            int topo = WORLD_H - 1;
            while (topo > 0 && mundo.blocos[x][z][topo] == BLOCK_AIR) topo--;
            for (int y = 0; y <= topo; y++) {
                unsigned char id = mundo.blocos[x][z][y];
                if (vazio(id)) continue;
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
                    if (vis) addFace(m, f, textura(id, f, nevado), (float)x, (float)y, (float)z);
                }
            }
        }
}

static void construirTudo() {
    for (int cx = 0; cx < CHUNKS; cx++)
        for (int cz = 0; cz < CHUNKS; cz++) construirChunk(cx, cz);
}

// Depois de mudar um bloco, refaz o pedaco dele (e o vizinho, se estiver na borda)
static void editado(int x, int z) {
    int cx = x >> 4, cz = z >> 4;
    construirChunk(cx, cz);
    if ((x & 15) == 0 && cx > 0) construirChunk(cx - 1, cz);
    if ((x & 15) == 15 && cx < CHUNKS - 1) construirChunk(cx + 1, cz);
    if ((z & 15) == 0 && cz > 0) construirChunk(cx, cz - 1);
    if ((z & 15) == 15 && cz < CHUNKS - 1) construirChunk(cx, cz + 1);
}

// --- jogador
static const float ALTURA_OLHOS = 1.62f, LARG = 0.3f, ALTURA = 1.8f;
static float pos[3];            // pes do jogador: x, y, z
static float vy = 0, yaw = 0, pitch = 0;
static bool noChao = false;
static int tipo = 0;
static const unsigned char TIPOS[6] = { BLOCK_DIRT, BLOCK_STONE, BLOCK_SAND, BLOCK_LOG,
                                        BLOCK_LEAVES, BLOCK_GRAVEL };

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
    moverEixo(0, mx * dt);
    moverEixo(2, mz * dt);
    if (moverEixo(1, vy * dt)) { noChao = vy < 0; vy = 0; }
    else noChao = false;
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

// --- mirar, quebrar, colocar
struct Alvo { bool ok; int x, y, z; int ax, ay, az; };

static Alvo mirar() {
    Alvo r = { false, 0, 0, 0, 0, 0, 0 };
    float py = pos[1] + ALTURA_OLHOS;
    float yr = yaw * PI / 180.0f, pr = pitch * PI / 180.0f;
    float dx = sinf(yr) * cosf(pr), dy = sinf(pr), dz = -cosf(yr) * cosf(pr);
    int px = (int)floorf(pos[0]), pyi = (int)floorf(py), pz = (int)floorf(pos[2]);
    for (float t = 0; t < 5.0f; t += 0.03f) {
        int x = (int)floorf(pos[0] + dx * t), y = (int)floorf(py + dy * t), z = (int)floorf(pos[2] + dz * t);
        if (x == px && y == pyi && z == pz) continue;
        if (!dentroXZ(x, z) || y < 0 || y >= WORLD_H) break;
        unsigned char id = mundo.blocos[x][z][y];
        if (!vazio(id) && !isLiquidId(id)) {
            r.ok = true; r.x = x; r.y = y; r.z = z; r.ax = px; r.ay = pyi; r.az = pz;
            return r;
        }
        px = x; pyi = y; pz = z;
    }
    return r;
}

static void quebrar() {
    Alvo a = mirar();
    if (!a.ok || mundo.blocos[a.x][a.z][a.y] == BLOCK_BEDROCK) return;
    mundo.blocos[a.x][a.z][a.y] = BLOCK_AIR;
    if (a.y + 1 < WORLD_H) {   // plantas e neve em cima caem junto
        unsigned char acima = mundo.blocos[a.x][a.z][a.y + 1];
        if (acima != BLOCK_AIR && vazio(acima)) mundo.blocos[a.x][a.z][a.y + 1] = BLOCK_AIR;
    }
    editado(a.x, a.z);
}

static void colocar() {
    Alvo a = mirar();
    if (!a.ok || !dentroXZ(a.ax, a.az) || a.ay < 0 || a.ay >= WORLD_H) return;
    unsigned char atual = mundo.blocos[a.ax][a.az][a.ay];
    if (!vazio(atual) && !isLiquidId(atual)) return;
    if (pos[0] - LARG < a.ax + 1 && pos[0] + LARG > a.ax &&
        pos[1] < a.ay + 1 && pos[1] + ALTURA > a.ay &&
        pos[2] - LARG < a.az + 1 && pos[2] + LARG > a.az) return;   // nao coloca dentro de voce
    mundo.blocos[a.ax][a.az][a.ay] = TIPOS[tipo];
    editado(a.ax, a.az);
}
//=== FIM LOGICA

struct Dedo { bool ativo; int papel; float x, y, x0, y0; };
// papel: 1 joystick, 2 olhar, 3 pular, 4 quebrar, 5 colocar, 6 trocar bloco

struct Tela {
    EGLDisplay display;
    EGLSurface surface;
    EGLContext context;
    GLuint atlas;
    int largura, altura;
    int quadros, fps;
    double inicio;
    Dedo dedos[10];
};

static double agora() {
    timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
}

// Texturas simples feitas por codigo, todas numa imagem 256x16
static GLuint criarAtlas() {
    static const unsigned char cor[TILES][3] = {
        {95,159,53}, {134,96,67}, {134,96,67}, {128,128,128}, {219,207,142}, {48,90,200},
        {104,82,50}, {52,112,36}, {136,126,126}, {240,245,250}, {150,185,240}, {70,70,70},
        {110,110,110}, {20,130,40}, {216,200,140}, {220,100,20} };
    static unsigned char p[16 * 256 * 3];
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 256; x++) {
            int t = x / 16;
            const unsigned char* base = cor[t];
            if (t == T_LADO && y < 3 + (x * 7) % 3) base = cor[T_GRAMA];
            int v = rand() % 30 - 15;
            if (t == T_TRONCO && x % 4 == 0) v -= 25;
            if (t == T_MINERIO && rand() % 6 == 0) v = -70;
            if (base[0] > 230) v = v / 3 - 5;
            unsigned char* c = &p[(y * 256 + x) * 3];
            for (int i = 0; i < 3; i++) {
                int n = base[i] + v;
                c[i] = n < 0 ? 0 : n > 255 ? 255 : n;
            }
        }
    GLuint id;
    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, 256, 16, 0, GL_RGB, GL_UNSIGNED_BYTE, p);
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

    if (!pronto) {
        glClearColor(0.3f, 0.3f, 0.3f, 1.0f);   // tela cinza enquanto o mundo e criado
        glClear(GL_COLOR_BUFFER_BIT);
        eglSwapBuffers(t->display, t->surface);
        gerarMundo((long)time(0));
        construirTudo();
        nascer();
        pronto = true;
    }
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

// --- botoes na tela
static void retBotao(const Tela* t, int b, float* x, float* y, float* s) {
    *s = 0.19f * t->altura;
    float m = 0.025f * t->altura;
    switch (b) {
        case 0: *x = t->largura - *s - m;       *y = t->altura - *s - m; break;       // pular
        case 1: *x = t->largura - *s - m;       *y = t->altura - 2 * *s - 2 * m; break; // quebrar
        case 2: *x = t->largura - 2 * *s - 2 * m; *y = t->altura - *s - m; break;     // colocar
        default: *x = t->largura - *s - m;      *y = m; break;                        // trocar
    }
}

static int papelPara(const Tela* t, float x, float y) {
    for (int b = 0; b < 4; b++) {
        float bx, by, s;
        retBotao(t, b, &bx, &by, &s);
        if (x >= bx && x < bx + s && y >= by && y < by + s) return 3 + b;
    }
    return x < t->largura * 0.45f ? 1 : 2;
}

static bool segurando(const Tela* t, int papel) {
    for (int i = 0; i < 10; i++) if (t->dedos[i].ativo && t->dedos[i].papel == papel) return true;
    return false;
}

static void comando(android_app* app, int32_t cmd) {
    Tela* t = (Tela*)app->userData;
    if (cmd == APP_CMD_INIT_WINDOW && app->window) iniciar(app, t);
    if (cmd == APP_CMD_TERM_WINDOW) encerrar(t);
}

static int32_t entrada(android_app* app, AInputEvent* ev) {
    if (AInputEvent_getType(ev) != AINPUT_EVENT_TYPE_MOTION) return 0;
    Tela* t = (Tela*)app->userData;
    int32_t acaoCompleta = AMotionEvent_getAction(ev);
    int acao = acaoCompleta & AMOTION_EVENT_ACTION_MASK;
    int idx = (acaoCompleta & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK)
              >> AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT;

    if (acao == AMOTION_EVENT_ACTION_DOWN || acao == AMOTION_EVENT_ACTION_POINTER_DOWN) {
        int id = AMotionEvent_getPointerId(ev, idx);
        if (id >= 0 && id < 10) {
            float x = AMotionEvent_getX(ev, idx), y = AMotionEvent_getY(ev, idx);
            int papel = papelPara(t, x, y);
            if (papel == 1 && segurando(t, 1)) papel = 0;   // so um joystick
            Dedo& d = t->dedos[id];
            d.ativo = true; d.papel = papel; d.x = d.x0 = x; d.y = d.y0 = y;
            if (papel == 6) tipo = (tipo + 1) % 6;
        }
    } else if (acao == AMOTION_EVENT_ACTION_MOVE) {
        int n = AMotionEvent_getPointerCount(ev);
        for (int i = 0; i < n; i++) {
            int id = AMotionEvent_getPointerId(ev, i);
            if (id < 0 || id >= 10 || !t->dedos[id].ativo) continue;
            Dedo& d = t->dedos[id];
            float x = AMotionEvent_getX(ev, i), y = AMotionEvent_getY(ev, i);
            if (d.papel == 2) {
                yaw += (x - d.x) * 0.35f;
                pitch -= (y - d.y) * 0.35f;
                if (pitch > 89) pitch = 89;
                if (pitch < -89) pitch = -89;
            }
            d.x = x; d.y = y;
        }
    } else if (acao == AMOTION_EVENT_ACTION_UP || acao == AMOTION_EVENT_ACTION_POINTER_UP) {
        int id = AMotionEvent_getPointerId(ev, idx);
        if (id >= 0 && id < 10) t->dedos[id].ativo = false;
    } else if (acao == AMOTION_EVENT_ACTION_CANCEL) {
        for (int i = 0; i < 10; i++) t->dedos[i].ativo = false;
    }
    return 1;
}

// --- desenho 2D
static void desenhaV(GLenum modo, const float* v, int n, float r, float g, float b, float a) {
    glColor4f(r, g, b, a);
    glVertexPointer(2, GL_FLOAT, 0, v);
    glDrawArrays(modo, 0, n);
}
static void quad(float x, float y, float w, float h, float r, float g, float b, float a) {
    float v[8] = { x, y, x + w, y, x, y + h, x + w, y + h };
    desenhaV(GL_TRIANGLE_STRIP, v, 4, r, g, b, a);
}
static void disco(float cx, float cy, float R, float r, float g, float b, float a) {
    float v[36];
    v[0] = cx; v[1] = cy;
    for (int i = 0; i <= 16; i++) {
        v[2 + i * 2] = cx + cosf(i * PI / 8) * R;
        v[3 + i * 2] = cy + sinf(i * PI / 8) * R;
    }
    desenhaV(GL_TRIANGLE_FAN, v, 18, r, g, b, a);
}
static void linhas(const float* v, int n, float a) {
    glLineWidth(3);
    desenhaV(GL_LINES, v, n, 1, 1, 1, a);
}

static void desenharHud(Tela* t) {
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
    // mira
    quad(W / 2 - 7, H / 2 - 1, 14, 2, 1, 1, 1, 0.8f);
    quad(W / 2 - 1, H / 2 - 7, 2, 14, 1, 1, 1, 0.8f);
    // contador: cada quadradinho = 5 quadros por segundo
    for (int i = 0; i < t->fps / 5 && i < 20; i++) quad(4 + i * 8.0f, 4, 6, 6, 1, 1, 1, 0.9f);

    // joystick
    for (int i = 0; i < 10; i++) {
        const Dedo& d = t->dedos[i];
        if (!d.ativo || d.papel != 1) continue;
        float R = 0.2f * H, dx = d.x - d.x0, dy = d.y - d.y0;
        float len = sqrtf(dx * dx + dy * dy);
        if (len > R) { dx *= R / len; dy *= R / len; }
        disco(d.x0, d.y0, R, 1, 1, 1, 0.20f);
        disco(d.x0 + dx, d.y0 + dy, R * 0.4f, 1, 1, 1, 0.45f);
    }

    // botoes
    for (int b = 0; b < 4; b++) {
        float x, y, s;
        retBotao(t, b, &x, &y, &s);
        bool press = segurando(t, 3 + b);
        float al = press ? 0.85f : 0.5f;
        float cx = x + s / 2, cy = y + s / 2, q = s * 0.25f;
        if (b == 0) {
            quad(x, y, s, s, 0.2f, 0.7f, 0.3f, al);
            float v[6] = { cx, cy - q, cx - q, cy + q, cx + q, cy + q };
            desenhaV(GL_TRIANGLES, v, 3, 1, 1, 1, 0.95f);
        } else if (b == 1) {
            quad(x, y, s, s, 0.8f, 0.2f, 0.2f, al);
            float v[8] = { cx - q, cy - q, cx + q, cy + q, cx + q, cy - q, cx - q, cy + q };
            linhas(v, 4, 0.95f);
        } else if (b == 2) {
            quad(x, y, s, s, 0.2f, 0.4f, 0.85f, al);
            float v[8] = { cx - q, cy, cx + q, cy, cx, cy - q, cx, cy + q };
            linhas(v, 4, 0.95f);
        } else {
            quad(x - 2, y - 2, s + 4, s + 4, 1, 1, 1, 0.8f);
            int tile = textura(TIPOS[tipo], 4, false);
            float u0 = (float)tile / TILES, u1 = u0 + 1.0f / TILES;
            float v[8] = { x, y, x + s, y, x, y + s, x + s, y + s };
            float uv[8] = { u0, 0, u1, 0, u0, 1, u1, 1 };
            glEnable(GL_TEXTURE_2D);
            glEnableClientState(GL_TEXTURE_COORD_ARRAY);
            glBindTexture(GL_TEXTURE_2D, t->atlas);
            glColor4f(1, 1, 1, 1);
            glVertexPointer(2, GL_FLOAT, 0, v);
            glTexCoordPointer(2, GL_FLOAT, 0, uv);
            glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
            glDisableClientState(GL_TEXTURE_COORD_ARRAY);
            glDisable(GL_TEXTURE_2D);
        }
    }

    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glDisable(GL_BLEND);
}

static void desenhar(Tela* t) {
    float olhoY = pos[1] + ALTURA_OLHOS;
    bool sub = isLiquidId(bloco((int)floorf(pos[0]), (int)floorf(olhoY), (int)floorf(pos[2])));
    float ceu[4] = { 0.5f, 0.7f, 1.0f, 1.0f };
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
    } else glDisable(GL_FOG);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glRotatef(-pitch, 1, 0, 0);
    glRotatef(yaw, 0, 1, 0);
    glTranslatef(-pos[0], -olhoY, -pos[2]);

    glEnable(GL_DEPTH_TEST);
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
            if (pitch < 50 && pitch > -50 && ddx * fx + ddz * fz < -12) continue;
            glVertexPointer(3, GL_FLOAT, sizeof(Vertice), &m[0].x);
            glTexCoordPointer(2, GL_FLOAT, sizeof(Vertice), &m[0].u);
            glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(Vertice), m[0].cor);
            glDrawArrays(GL_TRIANGLES, 0, (GLsizei)m.size());
        }

    // contorno do bloco mirado
    Alvo a = mirar();
    if (a.ok) {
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

    desenharHud(t);

    t->quadros++;
    double decorrido = agora() - t->inicio;
    if (decorrido >= 1.0) {
        t->fps = (int)(t->quadros / decorrido + 0.5);
        t->quadros = 0;
        t->inicio = agora();
    }
    eglSwapBuffers(t->display, t->surface);
}

void android_main(android_app* app) {
    app_dummy();
    static Tela t;
    t.display = EGL_NO_DISPLAY; t.surface = EGL_NO_SURFACE; t.context = EGL_NO_CONTEXT;
    t.atlas = 0; t.largura = t.altura = 1; t.quadros = t.fps = 0; t.inicio = 0;
    for (int i = 0; i < 10; i++) t.dedos[i].ativo = false;
    app->userData = &t;
    app->onAppCmd = comando;
    app->onInputEvent = entrada;

    double ultimo = agora();
    float tempoAcao = 0;
    for (;;) {
        int eventos;
        android_poll_source* fonte;
        while (ALooper_pollAll(t.display == EGL_NO_DISPLAY ? -1 : 0,
                               0, &eventos, (void**)&fonte) >= 0) {
            if (fonte) fonte->process(app, fonte);
            if (app->destroyRequested) { encerrar(&t); return; }
        }
        if (t.display == EGL_NO_DISPLAY || !pronto) continue;

        double n = agora();
        float dt = (float)(n - ultimo);
        ultimo = n;
        if (dt > 0.05f) dt = 0.05f;
        if (dt < 0.0005f) dt = 0.0005f;

        // joystick
        float jx = 0, jy = 0;
        for (int i = 0; i < 10; i++) {
            const Dedo& d = t.dedos[i];
            if (!d.ativo || d.papel != 1) continue;
            float R = 0.2f * t.altura;
            jx = (d.x - d.x0) / R;
            jy = -(d.y - d.y0) / R;
            float len = sqrtf(jx * jx + jy * jy);
            if (len > 1) { jx /= len; jy /= len; len = 1; }
            if (len < 0.15f) jx = jy = 0;
        }
        fisica(dt, jx, jy, segurando(&t, 3));

        // quebrar / colocar: age ao tocar e repete enquanto segura
        bool q = segurando(&t, 4), c = segurando(&t, 5);
        if (q || c) {
            tempoAcao -= dt;
            if (tempoAcao <= 0) {
                if (q) quebrar(); else colocar();
                tempoAcao = 0.3f;
            }
        } else tempoAcao = 0;

        desenhar(&t);
    }
}
