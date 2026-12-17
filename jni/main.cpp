// Etapa 3: arraste o dedo para girar a camera em volta de um chao de blocos.
#include <EGL/egl.h>
#include <GLES/gl.h>
#include <android_native_app_glue.h>
#include <stdlib.h>

struct Tela {
    EGLDisplay display;
    EGLSurface surface;
    EGLContext context;
    GLuint topo, lado, terra;
    float giro, inclinacao;   // angulos da camera
    float dedoX, dedoY;       // ultima posicao do dedo
};

// Cria uma textura 16x16. tipo: 0 = grama, 1 = lado, 2 = terra
static GLuint criarTextura(int tipo) {
    static unsigned char p[16 * 16 * 3];
    for (int y = 0; y < 16; y++) {
        for (int x = 0; x < 16; x++) {
            bool grama = tipo == 0 || (tipo == 1 && y < 3 + (x * 7) % 3);
            int v = rand() % 36 - 18;
            unsigned char* c = &p[(y * 16 + x) * 3];
            c[0] = (grama ? 95 : 134) + v;
            c[1] = (grama ? 159 : 96) + v;
            c[2] = (grama ? 53 : 67) + v;
        }
    }
    GLuint id;
    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, 16, 16, 0, GL_RGB, GL_UNSIGNED_BYTE, p);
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

    glViewport(0, 0, largura, altura);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    float a = (float)largura / altura;
    glFrustumf(-0.5f * a, 0.5f * a, -0.5f, 0.5f, 1.0f, 30.0f);
    glMatrixMode(GL_MODELVIEW);

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_TEXTURE_2D);
    t->topo = criarTextura(0);
    t->lado = criarTextura(1);
    t->terra = criarTextura(2);
}

static void desenharBloco(Tela* t, float x, float y, float z) {
    // 6 faces, 4 cantos cada: frente, direita, tras, esquerda, topo, base
    static const GLfloat v[] = {
        -.5f,-.5f, .5f,   .5f,-.5f, .5f,  -.5f, .5f, .5f,   .5f, .5f, .5f,
         .5f,-.5f, .5f,   .5f,-.5f,-.5f,   .5f, .5f, .5f,   .5f, .5f,-.5f,
         .5f,-.5f,-.5f,  -.5f,-.5f,-.5f,   .5f, .5f,-.5f,  -.5f, .5f,-.5f,
        -.5f,-.5f,-.5f,  -.5f,-.5f, .5f,  -.5f, .5f,-.5f,  -.5f, .5f, .5f,
        -.5f, .5f, .5f,   .5f, .5f, .5f,  -.5f, .5f,-.5f,   .5f, .5f,-.5f,
        -.5f,-.5f,-.5f,   .5f,-.5f,-.5f,  -.5f,-.5f, .5f,   .5f,-.5f, .5f };
    static const GLfloat uv[] = { 0,1, 1,1, 0,0, 1,0 };
    static const float luz[] = { 0.8f, 0.6f, 0.8f, 0.6f, 1.0f, 0.5f };

    glPushMatrix();
    glTranslatef(x, y, z);
    glTexCoordPointer(2, GL_FLOAT, 0, uv);
    for (int f = 0; f < 6; f++) {
        glBindTexture(GL_TEXTURE_2D, f == 4 ? t->topo : f == 5 ? t->terra : t->lado);
        glColor4f(luz[f], luz[f], luz[f], 1.0f);
        glVertexPointer(3, GL_FLOAT, 0, v + f * 12);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    }
    glPopMatrix();
}

static void desenhar(Tela* t) {
    glClearColor(0.5f, 0.7f, 1.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glLoadIdentity();
    glTranslatef(0, 0, -7.0f);
    glRotatef(t->inclinacao, 1, 0, 0);
    glRotatef(t->giro, 0, 1, 0);

    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    for (int x = -2; x <= 2; x++)
        for (int z = -2; z <= 2; z++)
            desenharBloco(t, x, -1, z);   // chao 5x5
    desenharBloco(t, 0, 0, 0);            // bloco no meio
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
    Tela t = { EGL_NO_DISPLAY, EGL_NO_SURFACE, EGL_NO_CONTEXT, 0, 0, 0,
               30.0f, 30.0f, 0, 0 };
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
