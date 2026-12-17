// Etapa 5: mundo criado pelo gerador do projeto de PSP. Cada quadradinho = 5 quadros por segundo.
#include <EGL/egl.h>
#include <GLES/gl.h>
#include <android_native_app_glue.h>
#include <stdlib.h>
#include <time.h>
#include "mundo.h"
#include "world/level/levelgen/mcpegen.h"

#define MAX_VERTICES 200000
#define Y_MIN 52      // nao desenha o que fica muito abaixo do mar

struct Vertice {
    float x, y, z, u, v;
    unsigned char cor[4];
};

static Vertice malha[MAX_VERTICES];
static int total = 0;
static World mundo;
static bool pronto = false;

struct Tela {
    EGLDisplay display;
    EGLSurface surface;
    EGLContext context;
    GLuint atlas;
    int quadros, fps;
    double inicio;
    float giro, inclinacao;   // angulos da camera
    float dedoX, dedoY;       // ultima posicao do dedo
};

//=== MUNDO
static void gerarMundo(long semente) {
    worldGenInit(semente, 0);
    for (int x = 0; x < CHUNKS; x++)
        for (int z = 0; z < CHUNKS; z++) chunkGenerateTerrain(&mundo, x, z);
    for (int x = 0; x < CHUNKS; x++)
        for (int z = 0; z < CHUNKS; z++)
            for (int fase = 0; !chunkPostProcessPhase(&mundo, x, z, fase); fase++) {}
    worldGenFree();
}

// Blocos que nao sao desenhados como cubo nesta etapa
static bool vazio(unsigned char id) {
    return id == BLOCK_AIR || id == BLOCK_FLOWER || id == BLOCK_ROSE || id == BLOCK_TALLGRASS ||
           id == BLOCK_MUSHROOM_BROWN || id == BLOCK_MUSHROOM_RED || id == BLOCK_REEDS ||
           id == BLOCK_TOPSNOW;
}

#define TILES 16
enum { T_GRAMA, T_LADO, T_TERRA, T_PEDRA, T_AREIA, T_AGUA, T_TRONCO, T_FOLHA,
       T_CASCALHO, T_NEVE, T_GELO, T_ROCHA, T_MINERIO, T_CACTO, T_ARENITO, T_LAVA };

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

// face: 0 frente, 1 direita, 2 tras, 3 esquerda, 4 topo
static void addFace(int face, int tile, float x, float y, float z) {
    static const float c[5][4][3] = {
        { {0,0,1}, {1,0,1}, {0,1,1}, {1,1,1} },
        { {1,0,1}, {1,0,0}, {1,1,1}, {1,1,0} },
        { {1,0,0}, {0,0,0}, {1,1,0}, {0,1,0} },
        { {0,0,0}, {0,0,1}, {0,1,0}, {0,1,1} },
        { {0,1,1}, {1,1,1}, {0,1,0}, {1,1,0} } };
    static const float uv[4][2] = { {0,1}, {1,1}, {0,0}, {1,0} };
    static const int ordem[6] = { 0, 1, 2, 2, 1, 3 };
    static const int luz[5] = { 205, 155, 205, 155, 255 };
    if (total + 6 > MAX_VERTICES) return;
    for (int i = 0; i < 6; i++) {
        int k = ordem[i];
        Vertice* p = &malha[total++];
        p->x = x + c[face][k][0] - WORLD_W / 2;
        p->y = y + c[face][k][1] - 66;
        p->z = z + c[face][k][2] - WORLD_D / 2;
        p->u = (tile + 0.01f + uv[k][0] * 0.98f) / TILES;
        p->v = uv[k][1];
        p->cor[0] = p->cor[1] = p->cor[2] = luz[face];
        p->cor[3] = 255;
    }
}

// Monta a malha uma vez so, apenas com as faces visiveis
static void montarTerreno() {
    static const int dx[5] = { 0, 1, 0, -1, 0 };
    static const int dy[5] = { 0, 0, 0, 0, 1 };
    static const int dz[5] = { 1, 0, -1, 0, 0 };
    total = 0;
    for (int x = 0; x < WORLD_W; x++)
        for (int z = 0; z < WORLD_D; z++)
            for (int y = Y_MIN; y < WORLD_H; y++) {
                unsigned char id = worldBlock(&mundo, x, y, z);
                if (vazio(id)) continue;
                bool nevado = worldBlock(&mundo, x, y + 1, z) == BLOCK_TOPSNOW;
                for (int f = 0; f < 5; f++)
                    if (vazio(worldBlock(&mundo, x + dx[f], y + dy[f], z + dz[f])))
                        addFace(f, textura(id, f, nevado), x, y, z);
            }
}
//=== FIM

// Texturas simples feitas por codigo, todas numa imagem 256x16
static GLuint criarAtlas() {
    static const unsigned char cor[TILES][3] = {
        {95,159,53}, {134,96,67}, {134,96,67}, {128,128,128}, {219,207,142}, {48,90,200},
        {104,82,50}, {52,112,36}, {136,126,126}, {240,245,250}, {150,185,240}, {70,70,70},
        {110,110,110}, {20,130,40}, {216,200,140}, {220,100,20} };
    static unsigned char p[16 * 256 * 3];
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 256; x++) {
            int tipo = x / 16;
            const unsigned char* base = cor[tipo];
            if (tipo == T_LADO && y < 3 + (x * 7) % 3) base = cor[T_GRAMA];
            int v = rand() % 30 - 15;
            if (tipo == T_TRONCO && x % 4 == 0) v -= 25;
            if (tipo == T_MINERIO && rand() % 6 == 0) v = -70;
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

static double agora() {
    timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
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

    glViewport(0, 0, largura, altura);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    float a = (float)largura / altura;
    glFrustumf(-a, a, -1.0f, 1.0f, 2.0f, 200.0f);
    glMatrixMode(GL_MODELVIEW);

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_TEXTURE_2D);
    glEnable(GL_CULL_FACE);
    t->atlas = criarAtlas();
    if (!pronto) {
        // tela cinza enquanto o mundo e criado
        glClearColor(0.3f, 0.3f, 0.3f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        eglSwapBuffers(t->display, t->surface);
        gerarMundo((long)time(0));
        montarTerreno();
        pronto = true;
    }
    t->quadros = 0;
    t->inicio = agora();
}

static void desenhar(Tela* t) {
    glClearColor(0.5f, 0.7f, 1.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glLoadIdentity();
    glTranslatef(0, 0, -55.0f);
    glRotatef(t->inclinacao, 1, 0, 0);
    glRotatef(t->giro, 0, 1, 0);

    glBindTexture(GL_TEXTURE_2D, t->atlas);
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glEnableClientState(GL_COLOR_ARRAY);
    glVertexPointer(3, GL_FLOAT, sizeof(Vertice), &malha[0].x);
    glTexCoordPointer(2, GL_FLOAT, sizeof(Vertice), &malha[0].u);
    glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(Vertice), malha[0].cor);
    glDrawArrays(GL_TRIANGLES, 0, total);

    // contador de desempenho
    t->quadros++;
    double decorrido = agora() - t->inicio;
    if (decorrido >= 1.0) {
        t->fps = (int)(t->quadros / decorrido + 0.5);
        t->quadros = 0;
        t->inicio = agora();
    }
    glEnable(GL_SCISSOR_TEST);
    glClearColor(1, 1, 1, 1);
    for (int i = 0; i < t->fps / 5; i++) {
        glScissor(4 + i * 10, 4, 7, 7);
        glClear(GL_COLOR_BUFFER_BIT);
    }
    glDisable(GL_SCISSOR_TEST);
    eglSwapBuffers(t->display, t->surface);
}

static void encerrar(Tela* t) {
    if (t->display == EGL_NO_DISPLAY) return;
    eglMakeCurrent(t->display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    eglDestroyContext(t->display, t->context);
    eglDestroySurface(t->display, t->surface);
    eglTerminate(t->display);
    t->display = EGL_NO_DISPLAY;
}

static void comando(android_app* app, int32_t cmd) {
    Tela* t = (Tela*)app->userData;
    if (cmd == APP_CMD_INIT_WINDOW && app->window) iniciar(app, t);
    if (cmd == APP_CMD_TERM_WINDOW) encerrar(t);
}

static int32_t entrada(android_app* app, AInputEvent* ev) {
    if (AInputEvent_getType(ev) != AINPUT_EVENT_TYPE_MOTION) return 0;
    Tela* t = (Tela*)app->userData;
    int acao = AMotionEvent_getAction(ev) & AMOTION_EVENT_ACTION_MASK;
    float x = AMotionEvent_getX(ev, 0);
    float y = AMotionEvent_getY(ev, 0);
    if (acao == AMOTION_EVENT_ACTION_MOVE) {
        t->giro += (x - t->dedoX) * 0.6f;
        t->inclinacao += (y - t->dedoY) * 0.4f;
        if (t->inclinacao > 85.0f) t->inclinacao = 85.0f;
        if (t->inclinacao < 5.0f) t->inclinacao = 5.0f;
    }
    t->dedoX = x;
    t->dedoY = y;
    return 1;
}

void android_main(android_app* app) {
    app_dummy();
    Tela t = { EGL_NO_DISPLAY, EGL_NO_SURFACE, EGL_NO_CONTEXT, 0, 0, 0, 0,
               30.0f, 35.0f, 0, 0 };
    app->userData = &t;
    app->onAppCmd = comando;
    app->onInputEvent = entrada;

    for (;;) {
        int eventos;
        android_poll_source* fonte;
        while (ALooper_pollAll(t.display == EGL_NO_DISPLAY ? -1 : 0,
                               0, &eventos, (void**)&fonte) >= 0) {
            if (fonte) fonte->process(app, fonte);
            if (app->destroyRequested) { encerrar(&t); return; }
        }
        if (t.display != EGL_NO_DISPLAY) desenhar(&t);
    }
}
