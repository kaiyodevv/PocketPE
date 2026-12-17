// Etapa 1: abre a tela com OpenGL ES 1.1. Verde = funcionando; tocar muda a cor.
#include <EGL/egl.h>
#include <GLES/gl.h>
#include <android_native_app_glue.h>

struct Tela {
    EGLDisplay display;
    EGLSurface surface;
    EGLContext context;
    bool tocando;
};

static void iniciar(android_app* app, Tela* t) {
    const EGLint attrs[] = { EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
        EGL_RED_SIZE, 5, EGL_GREEN_SIZE, 6, EGL_BLUE_SIZE, 5,
        EGL_DEPTH_SIZE, 16, EGL_NONE };
    EGLConfig config;
    EGLint n, format;
    t->display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    eglInitialize(t->display, 0, 0);
    eglChooseConfig(t->display, attrs, &config, 1, &n);
    eglGetConfigAttrib(t->display, config, EGL_NATIVE_VISUAL_ID, &format);
    ANativeWindow_setBuffersGeometry(app->window, 0, 0, format);
    t->surface = eglCreateWindowSurface(t->display, config, app->window, 0);
    t->context = eglCreateContext(t->display, config, 0, 0);
    eglMakeCurrent(t->display, t->surface, t->surface, t->context);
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
    int acao = AMotionEvent_getAction(ev) & AMOTION_EVENT_ACTION_MASK;
    ((Tela*)app->userData)->tocando =
        acao != AMOTION_EVENT_ACTION_UP && acao != AMOTION_EVENT_ACTION_CANCEL;
    return 1;
}

void android_main(android_app* app) {
    app_dummy();
    Tela t = { EGL_NO_DISPLAY, EGL_NO_SURFACE, EGL_NO_CONTEXT, false };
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
        if (t.display != EGL_NO_DISPLAY) {
            if (t.tocando) glClearColor(0.5f, 0.3f, 0.1f, 1.0f);
            else           glClearColor(0.2f, 0.7f, 0.2f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT);
            eglSwapBuffers(t.display, t.surface);
        }
    }
}
