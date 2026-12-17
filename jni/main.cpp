// Etapa 4: terreno 32x32. Cada quadradinho branco no canto = 5 quadros por segundo.
#include <EGL/egl.h>
#include <GLES/gl.h>
#include <android_native_app_glue.h>
#include <stdlib.h>
#include <time.h>

#define TAM 32
#define MAX_VERTICES 40000

struct Vertice {
    float x, y, z, u, v;
    unsigned char cor[4];
};

static Vertice malha[MAX_VERTICES];
static int total = 0;
static int altura_[TAM][TAM];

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

// Gera as alturas com ruido suave
static void gerarAlturas() {
    float g[TAM / 8 + 1][TAM / 8 + 1];
    for (int i = 0; i <= TAM / 8; i++)
        for (int j = 0; j <= TAM / 8; j++) g[i][j] = (rand() % 1000) / 1000.0f;
    for (int x = 0; x < TAM; x++)
        for (int z = 0; z < TAM; z++) {
            int i = x / 8, j = z / 8;
            float fx = (x % 8) / 8.0f, fz = (z % 8) / 8.0f;
            fx = fx * fx * (3 - 2 * fx);
            fz = fz * fz * (3 - 2 * fz);
            float a = g[i][j] + (g[i + 1][j] - g[i][j]) * fx;
            float b = g[i][j + 1] + (g[i + 1][j + 1] - g[i][j + 1]) * fx;
            altura_[x][z] = 1 + (int)((a + (b - a) * fz) * 7);
        }
}

static int alturaEm(int x, int z) {
    return (x < 0 || z < 0 || x >= TAM || z >= TAM) ? 0 : altura_[x][z];
}

// face: 0 frente, 1 direita, 2 tras, 3 esquerda, 4 topo.  tile: 0 grama, 1 lado, 2 terra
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
        p->x = x + c[face][k][0] - TAM / 2;
        p->y = y + c[face][k][1] - 4;
        p->z = z + c[face][k][2] - TAM / 2;
        p->u = (tile + uv[k][0]) * 0.25f;
        p->v = uv[k][1];
        p->cor[0] = p->cor[1] = p->cor[2] = luz[face];
        p->cor[3] = 255;
    }
}

// Monta a malha uma vez so, apenas com as faces visiveis
static void montarTerreno() {
    static const int dx[4] = { 0, 1, 0, -1 };
    static const int dz[4] = { 1, 0, -1, 0 };
    gerarAlturas();
    total = 0;
    for (int x = 0; x < TAM; x++)
        for (int z = 0; z < TAM; z++) {
            int h = altura_[x][z];
            addFace(4, 0, x, h - 1, z);
            for (int f = 0; f < 4; f++)
                for (int y = alturaEm(x + dx[f], z + dz[f]); y < h; y++)
                    addFace(f, y == h - 1 ? 1 : 2, x, y, z);
        }
}

// Atlas 64x16: grama, lado e terra lado a lado numa textura so
static GLuint criarAtlas() {
    static unsigned char p[16 * 64 * 3];
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 48; x++) {
            int tipo = x / 16;
            bool grama = tipo == 0 || (tipo == 1 && y < 3 + (x * 7) % 3);
            int v = rand() % 36 - 18;
            unsigned char* c = &p[(y * 64 + x) * 3];
            c[0] = (grama ? 95 : 134) + v;
            c[1] = (grama ? 159 : 96) + v;
            c[2] = (grama ? 53 : 67) + v;
        }
    GLuint id;
    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, 64, 16, 0, GL_RGB, GL_UNSIGNED_BYTE, p);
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
    glFrustumf(-0.5f * a, 0.5f * a, -0.5f, 0.5f, 1.0f, 100.0f);
    glMatrixMode(GL_MODELVIEW);

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_TEXTURE_2D);
    glEnable(GL_CULL_FACE);
    t->atlas = criarAtlas();
    montarTerreno();
    t->quadros = 0;
    t->inicio = agora();
}

static void desenhar(Tela* t) {
    glClearColor(0.5f, 0.7f, 1.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glLoadIdentity();
    glTranslatef(0, 0, -30.0f);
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
