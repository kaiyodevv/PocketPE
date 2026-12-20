// menus.h - menus no estilo do Minecraft PE (versao PSP): titulo, mundos, criar mundo,
// opcoes e pausa. Usa as imagens originais do projeto de PSP (dentro do APK, pasta assets).
// Todas as medidas abaixo estao em "unidades V" (a tela virtual 240x180), igual ao PSP (240x136),
// e cada unidade V vale 2 pixels do "desenho" de 480x360, que e reduzido para a tela real.
#ifndef MENUS_H
#define MENUS_H

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <vector>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#include "stb_image.h"

// ---------------------------------------------------------------- cores (ABGR como no PSP)
#define C_WHITE   0xFFFFFFFFu
#define C_TXT     0xFFE0E0E0u
#define C_HOVER   0xFFA0FFFFu
#define C_DISABLE 0xFF707070u

// ---------------------------------------------------------------- imagens
struct Tx { unsigned id; int w, h; unsigned char* pix; };

#ifdef MENU_SOFT
static const char* g_root = ".";
static unsigned char g_fb[480 * 360 * 4];
static bool readAsset(const char* nome, std::vector<unsigned char>& out) {
    char p[600]; snprintf(p, sizeof(p), "%s/%s", g_root, nome);
    FILE* f = fopen(p, "rb"); if (!f) return false;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    out.resize(n); size_t r = fread(&out[0], 1, n, f); fclose(f); return r == (size_t)n;
}
#else
static AAssetManager* g_am = 0;
static bool readAsset(const char* nome, std::vector<unsigned char>& out) {
    if (!g_am) return false;
    AAsset* a = AAssetManager_open(g_am, nome, AASSET_MODE_BUFFER);
    if (!a) return false;
    off_t n = AAsset_getLength(a);
    out.resize(n);
    int r = AAsset_read(a, &out[0], n);
    AAsset_close(a);
    return r == (int)n;
}
#endif

static bool txLoad(Tx& t, const char* nome, bool repete = false, bool guarda = false) {
    memset(&t, 0, sizeof(t));
    std::vector<unsigned char> raw;
    if (!readAsset(nome, raw) || raw.empty()) return false;
    int w, h, n;
    unsigned char* p = stbi_load_from_memory(&raw[0], (int)raw.size(), &w, &h, &n, 4);
    if (!p) return false;
    t.w = w; t.h = h;
#ifndef MENU_SOFT
    glGenTextures(1, &t.id);
    glBindTexture(GL_TEXTURE_2D, t.id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, repete ? GL_REPEAT : GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, repete ? GL_REPEAT : GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, p);
#else
    (void)repete; guarda = true;
#endif
    if (guarda) t.pix = p; else stbi_image_free(p);
    return true;
}

// ---------------------------------------------------------------- estado geral
enum { SC_TITLE, SC_WORLDS, SC_CREATE, SC_OPTIONS, SC_GAME, SC_PAUSE };

struct WInfo { int id; char nome[32]; int modo; long semente; long quando; };

struct UI {
    Tx gui, touch, title, font, dirt, defw, skin, pano[6];
    bool temGui, temFont, temPano;
    unsigned char cw[256];
    // tela
    float W, H, esc, ox, oy, visW, visH;     // pixels reais -> desenho
    // entrada (em unidades V)
    bool down, dragged, tap, tapDragged;
    float px, py, sx, sy, tx, ty, ddx, ddy, swipe;
    // telas
    int scr, optFrom;
    float t;
    // titulo
    char splash[80];
    // mundos
    int wsel; float wscroll; bool confirmaDel;
    // criar
    char cNome[32], cSemente[20];
    int cModo; bool cAvancado; int cFoco; bool cCaves, cVeg;
    // opcoes
    int cat; float optScroll;
    // pausa / jogo
    bool paraJogo;
    float spin;
};
static UI U;

static WInfo g_w[40];
static int g_nw = 0;
static char g_dir[500] = "";

// ---- diagnostico de travamentos: guarda "em que passo estava" e mostra no titulo na proxima vez
#include <signal.h>
#include <malloc.h>
#include <sys/ucontext.h>
static char g_diagTexto[100] = "", g_diagTexto2[100] = "";
static unsigned long g_diagFn[5];   // enderecos de funcoes para localizar o PC do erro
static volatile int g_passo = 0;
static bool g_diagAtivo = false;
static int g_diagQuadros = 0;
static char g_diagArq[560] = "";
static int diagHeapKB() { struct mallinfo mi = mallinfo(); return (int)(mi.uordblks / 1024); }
static void diagMarca(int p) {
    g_passo = p;
    if (g_diagAtivo && g_diagArq[0]) { FILE* f = fopen(g_diagArq, "w"); if (f) { fprintf(f, "%d 0 0 0", p); fclose(f); } }
}
static void diagSinal(int s, siginfo_t* si, void* ctx) {
    unsigned long pc = 0, lr = 0;
#if defined(__arm__)
    if (ctx) { ucontext_t* uc = (ucontext_t*)ctx; pc = uc->uc_mcontext.arm_pc; lr = uc->uc_mcontext.arm_lr; }
#endif
    FILE* f = fopen(g_diagArq, "w");
    if (f) {
        fprintf(f, "%d %d %lx %lx %lx %lx %lx %lx %lx %lx", (int)g_passo, s, si ? (unsigned long)si->si_addr : 0UL, pc, lr,
                g_diagFn[0], g_diagFn[1], g_diagFn[2], g_diagFn[3], g_diagFn[4]);
        fclose(f);
    }
    signal(s, SIG_DFL);
    raise(s);
}
static void diagFim() { g_diagAtivo = false; if (g_diagArq[0]) remove(g_diagArq); }
static void diagIniciar() {
    snprintf(g_diagArq, sizeof(g_diagArq), "%s/diag.txt", g_dir);
    FILE* f = fopen(g_diagArq, "r");
    if (f) {
        int p = 0, s = 0; unsigned long ad = 0, pc = 0, lr = 0, fn[5] = { 0, 0, 0, 0, 0 };
        if (fscanf(f, "%d %d %lx %lx %lx %lx %lx %lx %lx %lx", &p, &s, &ad, &pc, &lr, &fn[0], &fn[1], &fn[2], &fn[3], &fn[4]) >= 2) {
            snprintf(g_diagTexto, sizeof(g_diagTexto), "Crash step %d sig %d addr %lx", p, s, ad);
            snprintf(g_diagTexto2, sizeof(g_diagTexto2), "d %lx %lx %lx %lx %lx lr %lx", pc - fn[0], pc - fn[1], pc - fn[2], pc - fn[3], pc - fn[4], lr - fn[4]);
        }
        fclose(f);
        remove(g_diagArq);
    }
    struct sigaction sa; memset(&sa, 0, sizeof(sa));
    sa.sa_sigaction = diagSinal; sa.sa_flags = SA_SIGINFO | SA_RESETHAND;
    sigaction(SIGSEGV, &sa, 0); sigaction(SIGABRT, &sa, 0); sigaction(SIGBUS, &sa, 0);
    sigaction(SIGFPE, &sa, 0); sigaction(SIGILL, &sa, 0);
}
static const char* NOME_JOGADOR = "Kaiozinn_";

struct Hooks {
    void (*jogar)(const WInfo& w, bool novo);
    void (*sairParaTitulo)();
    void (*teclado)(bool mostrar);
    void (*fechar)();
};
static Hooks HK = { 0, 0, 0, 0 };

static const float VW = 240.0f, VH = 180.0f;

// ---------------------------------------------------------------- desenho basico (pixels do desenho 480x360)
static void gPonto(unsigned c, unsigned char* r, unsigned char* g, unsigned char* b, unsigned char* a) {
    *r = c & 255; *g = (c >> 8) & 255; *b = (c >> 16) & 255; *a = c >> 24;
}

#ifdef MENU_SOFT
static void gPix(int x, int y, unsigned char r, unsigned char g, unsigned char b, unsigned char a) {
    if (x < 0 || y < 0 || x >= 480 || y >= 360 || a == 0) return;
    unsigned char* d = &g_fb[(y * 480 + x) * 4];
    d[0] = (r * a + d[0] * (255 - a)) / 255;
    d[1] = (g * a + d[1] * (255 - a)) / 255;
    d[2] = (b * a + d[2] * (255 - a)) / 255;
    d[3] = 255;
}
static void gQuad(const Tx* t, float dx, float dy, float dw, float dh,
                  float sx, float sy, float sw, float sh, unsigned c) {
    unsigned char cr, cg, cb, ca; gPonto(c, &cr, &cg, &cb, &ca);
    int x0 = (int)floorf(dx + 0.5f), y0 = (int)floorf(dy + 0.5f);
    int x1 = (int)floorf(dx + dw + 0.5f), y1 = (int)floorf(dy + dh + 0.5f);
    for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) {
        if (!t) { gPix(x, y, cr, cg, cb, ca); continue; }
        float u = sx + (x + 0.5f - dx) / dw * sw, v = sy + (y + 0.5f - dy) / dh * sh;
        int iu = (int)floorf(u), iv = (int)floorf(v);
        iu = ((iu % t->w) + t->w) % t->w; iv = ((iv % t->h) + t->h) % t->h;
        const unsigned char* p = &t->pix[(iv * t->w + iu) * 4];
        gPix(x, y, p[0] * cr / 255, p[1] * cg / 255, p[2] * cb / 255, p[3] * ca / 255);
    }
}
static void gGrad(float dx, float dy, float dw, float dh, unsigned cima, unsigned baixo) {
    unsigned char a[4], b[4]; gPonto(cima, a, a + 1, a + 2, a + 3); gPonto(baixo, b, b + 1, b + 2, b + 3);
    int y0 = (int)dy, y1 = (int)(dy + dh);
    for (int y = y0; y < y1; y++) {
        float k = (y - y0 + 0.5f) / (y1 - y0);
        for (int x = (int)dx; x < (int)(dx + dw); x++)
            gPix(x, y, a[0] + (b[0] - a[0]) * k, a[1] + (b[1] - a[1]) * k, a[2] + (b[2] - a[2]) * k,
                 a[3] + (b[3] - a[3]) * k);
    }
}
static void gRecorte(float, float, float, float) {}
static void gRecorteOff() {}
static void gGira(float, float, float, float) {}
static void gGiraFim() {}
#else
static void gQuad(const Tx* t, float dx, float dy, float dw, float dh,
                  float sx, float sy, float sw, float sh, unsigned c) {
    float v[8] = { dx, dy, dx + dw, dy, dx, dy + dh, dx + dw, dy + dh };
    glColor4ub(c & 255, (c >> 8) & 255, (c >> 16) & 255, c >> 24);
    glVertexPointer(2, GL_FLOAT, 0, v);
    if (t) {
        float u0 = sx / t->w, u1 = (sx + sw) / t->w, v0 = sy / t->h, v1 = (sy + sh) / t->h;
        float uv[8] = { u0, v0, u1, v0, u0, v1, u1, v1 };
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, t->id);
        glEnableClientState(GL_TEXTURE_COORD_ARRAY);
        glTexCoordPointer(2, GL_FLOAT, 0, uv);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
        glDisableClientState(GL_TEXTURE_COORD_ARRAY);
        glDisable(GL_TEXTURE_2D);
    } else {
        glDisable(GL_TEXTURE_2D);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    }
}
static void gGrad(float dx, float dy, float dw, float dh, unsigned cima, unsigned baixo) {
    float v[8] = { dx, dy, dx + dw, dy, dx, dy + dh, dx + dw, dy + dh };
    unsigned char c[16];
    for (int i = 0; i < 4; i++) {
        unsigned k = i < 2 ? cima : baixo;
        c[i * 4] = k & 255; c[i * 4 + 1] = (k >> 8) & 255; c[i * 4 + 2] = (k >> 16) & 255; c[i * 4 + 3] = k >> 24;
    }
    glDisable(GL_TEXTURE_2D);
    glEnableClientState(GL_COLOR_ARRAY);
    glVertexPointer(2, GL_FLOAT, 0, v);
    glColorPointer(4, GL_UNSIGNED_BYTE, 0, c);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glDisableClientState(GL_COLOR_ARRAY);
}
// recorte (scissor) em pixels do desenho
static void gRecorte(float x, float y, float w, float h) {
    float X = (x + U.ox) * U.esc, Y = (y + U.oy) * U.esc;
    glEnable(GL_SCISSOR_TEST);
    glScissor((int)X, (int)(U.H - (Y + h * U.esc)), (int)(w * U.esc), (int)(h * U.esc));
}
static void gRecorteOff() { glDisable(GL_SCISSOR_TEST); }
static void gGira(float x, float y, float graus, float esc) {
    glPushMatrix();
    glTranslatef(x, y, 0);
    glRotatef(graus, 0, 0, 1);
    glScalef(esc, esc, 1);
}
static void gGiraFim() { glPopMatrix(); }
#endif

// ---------------------------------------------------------------- texto
// tamanho em pixels do desenho por pixel da fonte. 2 = escala normal do PSP (1 unidade V)
static float txtLarg(const char* s) {            // em pixels da fonte
    float w = 0;
    for (const unsigned char* p = (const unsigned char*)s; *p; p++) w += U.cw[*p];
    return w;
}
static void txtRaw(float x, float y, const char* s, unsigned cor, float esc) {
    if (!U.temFont) return;
    float cx = x;
    for (const unsigned char* p = (const unsigned char*)s; *p; p++) {
        int ch = *p;
        if (ch != ' ')
            gQuad(&U.font, floorf(cx + 0.5f), floorf(y + 0.5f), 8 * esc, 8 * esc,
                  (float)((ch % 16) * 8), (float)((ch / 16) * 8), 8, 8, cor);
        cx += U.cw[ch] * esc;
    }
}
static void txtRawSombra(float x, float y, const char* s, unsigned cor, float esc) {
    unsigned som = ((cor & 0x00FCFCFCu) >> 2) | (cor & 0xFF000000u);
    float off = floorf(esc); if (off < 1) off = 1;
    txtRaw(x + off, y + off, s, som, esc);
    txtRaw(x, y, s, cor, esc);
}
// versoes em unidades V: esc = unidades V por pixel da fonte (1 = normal)
static float tw(const char* s, float esc = 1) { return txtLarg(s) * esc; }
static void txt(float x, float y, const char* s, unsigned cor, float esc = 1) {
    txtRawSombra(x * 2, y * 2, s, cor, esc * 2);
}
static void txtSem(float x, float y, const char* s, unsigned cor, float esc = 1) {
    txtRaw(x * 2, y * 2, s, cor, esc * 2);
}
static void txtCentro(float cx, float y, const char* s, unsigned cor, float esc = 1) {
    txt(cx - tw(s, esc) / 2, y, s, cor, esc);
}
static void txtCorta(float x, float y, const char* s, unsigned cor, float esc, float maxW) {
    char b[96]; int n = 0; float w = 0;
    for (const unsigned char* p = (const unsigned char*)s; *p && n < 94; p++) {
        w += U.cw[*p] * esc;
        if (w > maxW) break;
        b[n++] = (char)*p;
    }
    b[n] = 0;
    txt(x, y, b, cor, esc);
}
// texto com quebra de linha
static void txtQuebra(float x, float y, const char* s, unsigned cor, float esc, float larg) {
    char linha[96]; int n = 0; float w = 0; float yy = y;
    const char* p = s;
    while (*p) {
        const char* q = p; while (*q && *q != ' ') q++;
        char pal[48]; int m = (int)(q - p); if (m > 46) m = 46; memcpy(pal, p, m); pal[m] = 0;
        float pw = tw(pal, esc), sp = tw(" ", esc);
        if (n > 0 && w + sp + pw > larg) { linha[n] = 0; txt(x, yy, linha, cor, esc); yy += 10 * esc; n = 0; w = 0; }
        if (n > 0) { linha[n++] = ' '; w += sp; }
        memcpy(linha + n, pal, m); n += m; w += pw;
        p = *q ? q + 1 : q;
    }
    if (n > 0) { linha[n] = 0; txt(x, yy, linha, cor, esc); }
}

// ---------------------------------------------------------------- retangulos / sprites em V
static void rect(float x, float y, float w, float h, unsigned c) { gQuad(0, x * 2, y * 2, w * 2, h * 2, 0, 0, 0, 0, c); }
static void spr(const Tx* t, float x, float y, float w, float h, float sx, float sy, float sw, float sh, unsigned c = C_WHITE) {
    gQuad(t, x * 2, y * 2, w * 2, h * 2, sx, sy, sw, sh, c);
}
static void moldura1(float x, float y, float w, float h, unsigned c) {   // borda de 1 V
    rect(x, y, w, 1, c); rect(x, y + h - 1, w, 1, c); rect(x, y, 1, h, c); rect(x + w - 1, y, 1, h, c);
}
// 9-patch do gui.png. origem sx,sy tamanho sw,sh canto "corner"; destino em V com canto dc (V)
static void nove(float sx, float sy, float sw, float sh, float corner, float gx, float gy, float gw, float gh, float dc) {
    if (!U.temGui) { rect(gx, gy, gw, gh, 0xFF444444u); return; }
    float X0 = floorf(gx * 2 + 0.5f), Y0 = floorf(gy * 2 + 0.5f);
    float X1 = floorf((gx + gw) * 2 + 0.5f), Y1 = floorf((gy + gh) * 2 + 0.5f);
    float d = floorf(dc * 2 + 0.5f), c = corner;
    float xs[4] = { X0, X0 + d, X1 - d, X1 }, ys[4] = { Y0, Y0 + d, Y1 - d, Y1 };
    float us[4] = { 0, c, sw - c, sw }, vs[4] = { 0, c, sh - c, sh };
    for (int j = 0; j < 3; j++) for (int i = 0; i < 3; i++) {
        float w = xs[i + 1] - xs[i], h = ys[j + 1] - ys[j];
        if (w <= 0 || h <= 0) continue;
        gQuad(&U.gui, xs[i], ys[j], w, h, sx + us[i], sy + vs[j], us[i + 1] - us[i], vs[j + 1] - vs[j], C_WHITE);
    }
}
static void botaoArte(float x, float y, float w, float h, bool apertado, float canto = 2) {
    nove(52 + (apertado ? 0 : 8), 79, 8, 8, 2, x, y, w, h, canto);
}

// ---------------------------------------------------------------- entrada
static bool dentroR(float px, float py, float x, float y, float w, float h) {
    return px >= x && py >= y && px < x + w && py < y + h;
}
static bool apertado(float x, float y, float w, float h) {
    return U.down && !U.dragged && dentroR(U.sx, U.sy, x, y, w, h) && dentroR(U.px, U.py, x, y, w, h);
}
static bool tocado(float x, float y, float w, float h) {
    if (U.tap && !U.tapDragged && dentroR(U.tx, U.ty, x, y, w, h)) { U.tap = false; somClique(); return true; }
    return false;
}
// evento de toque em pixels reais. acao: 0 baixo, 1 mexeu, 2 soltou
static void uiToque(int acao, float xr, float yr) {
    float x = (xr / U.esc - U.ox) / 2, y = (yr / U.esc - U.oy) / 2;
    if (acao == 0) {
        U.down = true; U.px = U.sx = x; U.py = U.sy = y; U.dragged = false; U.ddx = U.ddy = 0;
    } else if (acao == 1) {
        if (!U.down) return;
        U.ddx += x - U.px; U.ddy += y - U.py; U.px = x; U.py = y;
        if (fabsf(x - U.sx) > 5 || fabsf(y - U.sy) > 5) U.dragged = true;
    } else {
        if (!U.down) return;
        U.down = false; U.px = x; U.py = y;
        U.tap = true; U.tx = x; U.ty = y; U.tapDragged = U.dragged; U.swipe = x - U.sx;
    }
}

// ---------------------------------------------------------------- botoes e campos
static void botaoRotulo(float x, float y, float w, float h, const char* r, bool quente, bool ativo, float esc) {
    unsigned cor = !ativo ? C_DISABLE : quente ? C_HOVER : C_TXT;
    txt(x + (w - tw(r, esc)) / 2, y + h / 2 - 4 * esc, r, cor, esc);
}
static bool botao(float x, float y, float w, float h, const char* r, bool ativo = true, float esc = 1,
                  float canto = 2, bool marcado = false) {
    bool q = ativo && apertado(x, y, w, h);
    botaoArte(x, y, w, h, q || marcado, canto);
    botaoRotulo(x, y, w, h, r, q, ativo, esc);
    return ativo && tocado(x, y, w, h);
}

static const float BAR_H = 19.5f, BAR_PX = 0.75f, BAR_Y = -0.5f;
static float barBtnW(const char* r) { return (tw(r, 2) + 14) * BAR_PX; }   // PSP: texto escala 2 px
static void cabecalho(const char* titulo, float tx0, float tw0) {
    float h = BAR_H;
    spr(&U.gui, 0, BAR_Y, 2, h - 1, 46, 100, 2, 25);
    spr(&U.gui, 2, BAR_Y, VW - 4, h - 1, 20, 100, 8, 25);
    spr(&U.gui, VW - 2, BAR_Y, 2, h - 1, 50, 100, 2, 25);
    spr(&U.gui, 0, BAR_Y + h - 1, VW, 3, 36, 95, 8, 3);
    if (titulo) txtCentro(tx0 + tw0 / 2, BAR_Y + h / 2 - 4, titulo, C_TXT);
}
static bool botaoBarra(float x, const char* r, bool marcado = false) {
    float w = barBtnW(r), y = BAR_Y + (BAR_H - 13.5f) / 2, h = 13.5f;
    bool q = apertado(x, y, w, h);
    botaoArte(x, y, w, h, q || marcado, 2);
    botaoRotulo(x, y, w, h, r, q, true, 1);
    return tocado(x, y, w, h);
}
static void campo(float x, float y, float w, float h, const char* texto, const char* vazio, bool foco) {
    rect(x, y, w, h, 0xFF353737u);
    moldura1(x, y, w, h, foco ? 0xFFFFFFFFu : 0xFF606067u);
    bool v = !texto || !texto[0];
    const char* m = v ? vazio : texto;
    if (m && m[0]) txtCorta(x + 3, y + h / 2 - 4, m, v ? 0xFF808080u : C_WHITE, 1, w - 8);
    if (foco && ((int)(U.t * 2) & 1)) {
        float cx = x + 3 + (v ? 0 : tw(texto)); if (cx < x + w - 5) rect(cx, y + h / 2 - 4, 1, 8, C_WHITE);
    }
}
static void interruptor(float x, float y, bool lig) {
    spr(&U.gui, x, y, 28, 15, 0 + (lig ? 28 : 0), 24, 28, 15);
}

// ---------------------------------------------------------------- opcoes (valores iguais aos do PSP)
struct Linha {
    const char* rot; const char* grupo; char tipo;     // c escolha, b liga/desliga, p porcentagem, o botao
    const char* val[5]; int n; int pmin, pstep; int padrao;
};
#define OFFON { "Off", "On" }
static const Linha L_GAME[] = {
    { "Difficulty", "Game", 'c', { "Peaceful", "Easy", "Normal", "Hard" }, 4, 0, 0, 2 },
    { "Third Person", 0, 'c', { "Off", "Behind", "In Front" }, 3, 0, 0, 0 },
    { "Auto Save", 0, 'c', { "Off", "5 min", "15 min", "20 min", "30 min" }, 5, 0, 0, 2 },
    { "Change Skin", 0, 'o', { "Open" }, 1, 0, 0, 0 },
    { "Bar On Top", "Interface", 'b', OFFON, 2, 0, 0, 0 },
    { "Show FPS", 0, 'b', OFFON, 2, 0, 0, 0 },
    { "Show Coordinates", 0, 'b', OFFON, 2, 0, 0, 0 },
    { "Block Outline", 0, 'b', OFFON, 2, 0, 0, 1 },
    { "Hide GUI", 0, 'b', OFFON, 2, 0, 0, 0 },
    { "Animated Character", 0, 'b', OFFON, 2, 0, 0, 0 },
    { "Interface Opacity", 0, 'p', { 0 }, 11, 0, 10, 8 },
    { "GUI Size", 0, 'c', { "Normal", "Large", "Larger", "Huge" }, 4, 0, 0, 1 },
};
static const Linha L_CTRL[] = {
    { "Sensitivity", "Input", 'p', { 0 }, 21, 0, 10, 10 },
    { "Auto Jump", 0, 'b', OFFON, 2, 0, 0, 1 },
    { "Classic Item Pick", 0, 'b', OFFON, 2, 0, 0, 1 },
    { "Crosshair", 0, 'c', { "Cross", "Circle" }, 2, 0, 0, 0 },
    { "Jump Button", 0, 'c', { "Center", "Right" }, 2, 0, 0, 0 },
};
static const Linha L_GFX[] = {
    { "View Distance", "Graphics", 'c', { "Tiny", "Short", "Normal", "Far" }, 4, 0, 0, 2 },
    { "Clouds", 0, 'c', { "Off", "Fast", "Fancy" }, 3, 0, 0, 0 },
    { "Leaves", 0, 'c', { "Off", "Fast", "Fancy" }, 3, 0, 0, 0 },
    { "View Bobbing", 0, 'b', OFFON, 2, 0, 0, 1 },
    { "Particles", 0, 'b', OFFON, 2, 0, 0, 1 },
    { "Smooth Lighting", 0, 'b', OFFON, 2, 0, 0, 0 },
    { "Brightness", 0, 'p', { 0 }, 11, 0, 10, 0 },
    { "30 FPS Cap", 0, 'b', OFFON, 2, 0, 0, 0 },
};
static const Linha L_AUDIO[] = {
    { "Master", "Audio", 'p', { 0 }, 11, 0, 10, 10 },
    { "Music", 0, 'p', { 0 }, 11, 0, 10, 10 },
    { "Blocks", 0, 'p', { 0 }, 11, 0, 10, 10 },
    { "Hostile Mobs", 0, 'p', { 0 }, 11, 0, 10, 10 },
    { "Friendly Mobs", 0, 'p', { 0 }, 11, 0, 10, 10 },
    { "Players", 0, 'p', { 0 }, 11, 0, 10, 10 },
    { "Ambient", 0, 'p', { 0 }, 11, 0, 10, 10 },
    { "UI", 0, 'p', { 0 }, 11, 0, 10, 10 },
};
static const Linha* CATL[4] = { L_GAME, L_CTRL, L_GFX, L_AUDIO };
static const int CATN[4] = { (int)(sizeof(L_GAME) / sizeof(Linha)), (int)(sizeof(L_CTRL) / sizeof(Linha)),
                             (int)(sizeof(L_GFX) / sizeof(Linha)), (int)(sizeof(L_AUDIO) / sizeof(Linha)) };
static const char* CATNOME[4] = { "Game", "Controls", "Graphics", "Audio" };
static int g_opt[4][16];

static void optPadrao() {
    for (int c = 0; c < 4; c++) for (int i = 0; i < CATN[c]; i++) g_opt[c][i] = CATL[c][i].padrao;
}
static void somAtualizaVolumes() { for (int i = 0; i < 8; i++) g_somPct[i] = g_opt[3][i] * 10; }
static void optSalvar() {
    somAtualizaVolumes();
    char p[600]; snprintf(p, sizeof(p), "%s/options.dat", g_dir);
    FILE* f = fopen(p, "wb"); if (!f) return;
    unsigned char b[1 + 64];
    b[0] = 'P';
    for (int c = 0; c < 4; c++) for (int i = 0; i < 16; i++) b[1 + c * 16 + i] = (unsigned char)g_opt[c][i];
    fwrite(b, 1, sizeof(b), f); fclose(f);
}
static void optCarregar() {
    optPadrao();
    char p[600]; snprintf(p, sizeof(p), "%s/options.dat", g_dir);
    FILE* f = fopen(p, "rb"); if (!f) return;
    unsigned char b[1 + 64];
    if (fread(b, 1, sizeof(b), f) == sizeof(b) && b[0] == 'P')
        for (int c = 0; c < 4; c++) for (int i = 0; i < CATN[c]; i++) {
            int v = b[1 + c * 16 + i];
            if (v < CATL[c][i].n) g_opt[c][i] = v;
        }
    fclose(f);
    somAtualizaVolumes();
}
// valores usados pelo jogo
static int   optSens()      { return g_opt[1][0] * 10; }                 // 0..200 (%)
static bool  optMostraFps() { return g_opt[0][5] != 0; }
static bool  optMostraXYZ() { return g_opt[0][6] != 0; }
static bool  optContorno()  { return g_opt[0][7] != 0; }
static bool  optSemHud()    { return g_opt[0][8] != 0; }
static float optOpac()      { return g_opt[0][10] / 10.0f; }
static float optHudTam()    { static const float k[4] = { 1.0f, 1.15f, 1.3f, 1.5f }; return k[g_opt[0][11] & 3]; }
static bool  optCirculo()   { return g_opt[1][3] != 0; }
static bool  optPuloDireita() { return g_opt[1][4] != 0; }
static bool  optBarraTopo() { return g_opt[0][4] != 0; }
static int   optTerceira()  { return g_opt[0][1]; }                      // 0 off, 1 atras, 2 na frente
static bool  optAnimaPers() { return g_opt[0][9] != 0; }
static bool  optAutoPulo()  { return g_opt[1][1] != 0; }
static bool  optItemClassico() { return g_opt[1][2] != 0; }
static int   optNuvens()    { return g_opt[2][1]; }                      // 0 off, 1 rapida, 2 bonita
static bool  optBalanco()   { return g_opt[2][3] != 0; }
static bool  optParticulas(){ return g_opt[2][4] != 0; }
static bool  optSuave()     { return g_opt[2][5] != 0; }
static int   optDist()      { return g_opt[2][0]; }                      // 0 tiny .. 3 far
static float optBrilho()    { return g_opt[2][6] / 10.0f; }
static bool  optFps30()     { return g_opt[2][7] != 0; }
static int   optAutoSave()  { static const int s[5] = { 0, 300, 900, 1200, 1800 }; return s[g_opt[0][2]]; }

// ---------------------------------------------------------------- lista de mundos
static void listaSalvar() {
    char p[600]; snprintf(p, sizeof(p), "%s/worlds.txt", g_dir);
    FILE* f = fopen(p, "w"); if (!f) return;
    for (int i = 0; i < g_nw; i++)
        fprintf(f, "%d|%s|%d|%ld|%ld\n", g_w[i].id, g_w[i].nome, g_w[i].modo, g_w[i].semente, g_w[i].quando);
    fclose(f);
}
static void caminhoMundo(int id, char* out, size_t n) { snprintf(out, n, "%s/w_%d.dat", g_dir, id); }
static void listaCarregar() {
    g_nw = 0;
    char p[600]; snprintf(p, sizeof(p), "%s/worlds.txt", g_dir);
    FILE* f = fopen(p, "r");
    if (f) {
        char l[200];
        while (g_nw < 40 && fgets(l, sizeof(l), f)) {
            WInfo w; memset(&w, 0, sizeof(w));
            char nome[64] = "";
            if (sscanf(l, "%d|%31[^|]|%d|%ld|%ld", &w.id, nome, &w.modo, &w.semente, &w.quando) >= 4) {
                strncpy(w.nome, nome, 31);
                g_w[g_nw++] = w;
            }
        }
        fclose(f);
    } else {
        // mundo salvo na etapa anterior vira "My World"
        char antigo[600]; snprintf(antigo, sizeof(antigo), "%s/mundo.dat", g_dir);
        FILE* a = fopen(antigo, "rb");
        if (a) {
            fclose(a);
            char novo[600]; caminhoMundo(1, novo, sizeof(novo));
            rename(antigo, novo);
            WInfo w; memset(&w, 0, sizeof(w));
            w.id = 1; strcpy(w.nome, "My World"); w.modo = 0; w.quando = (long)time(0);
            g_w[g_nw++] = w;
            listaSalvar();
        }
    }
}
static void listaApagar(int i) {
    char p[600]; caminhoMundo(g_w[i].id, p, sizeof(p)); remove(p);
    for (int k = i; k < g_nw - 1; k++) g_w[k] = g_w[k + 1];
    g_nw--;
    listaSalvar();
}
static int proximoId() { int m = 0; for (int i = 0; i < g_nw; i++) if (g_w[i].id > m) m = g_w[i].id; return m + 1; }

// ---------------------------------------------------------------- iniciar
static void uiTela(float W, float H) {
    U.W = W; U.H = H;
    U.esc = fminf(W / 480.0f, H / 360.0f);
    U.visW = W / U.esc; U.visH = H / U.esc;
    U.ox = (U.visW - 480) / 2; U.oy = (U.visH - 360) / 2;
}
static void escolheSplash() {
    strcpy(U.splash, "Cloud computing!");
    std::vector<unsigned char> raw;
    if (!readAsset("splashes.txt", raw) || raw.empty()) return;
    raw.push_back(0);
    std::vector<const char*> ls;
    char* p = (char*)&raw[0];
    while (*p) {
        char* e = p; while (*e && *e != '\n' && *e != '\r') e++;
        char fim = *e; *e = 0;
        if (p[0] && p[0] != '#' && strlen(p) < 60) ls.push_back(p);
        if (!fim) break;
        p = e + 1;
    }
    if (!ls.empty()) { srand((unsigned)time(0)); strcpy(U.splash, ls[rand() % ls.size()]); }
}
static void uiRecursos() {      // chamar sempre que o contexto OpenGL for (re)criado
    U.temGui = txLoad(U.gui, "gui/gui_game.png") & txLoad(U.touch, "gui/touchgui.png") & txLoad(U.title, "gui/title.png");
    txLoad(U.defw, "gui/default_world.png");
    txLoad(U.skin, "skins/char.png");
    txLoad(U.dirt, "gui/background.png", true);
    // fonte: largura de cada letra = ultima coluna com pixel + 2
    U.temFont = txLoad(U.font, "font/default8.png", false, true);
    if (U.temFont) {
        for (int i = 0; i < 256; i++) {
            int cx = (i % 16) * 8, cy = (i / 16) * 8, x = 7;
            for (; x >= 0; x--) {
                bool vazia = true;
                for (int y = 0; y < 8 && vazia; y++) if (U.font.pix[((cy + y) * U.font.w + cx + x) * 4 + 3]) vazia = false;
                if (!vazia) break;
            }
            if (i == ' ') x = 2;
            U.cw[i] = (unsigned char)(x + 2);
        }
#ifndef MENU_SOFT
        stbi_image_free(U.font.pix); U.font.pix = 0;
#endif
    }
    U.temPano = true;
    for (int i = 0; i < 6; i++) {
        char n[64]; snprintf(n, sizeof(n), "gui/background/panorama_%d.png", i);
        if (!txLoad(U.pano[i], n)) U.temPano = false;
    }
}
static void uiIniciar(const char* dir) {   // uma vez so, no comeco do programa
    memset(&U, 0, sizeof(U));
    strncpy(g_dir, dir, sizeof(g_dir) - 1);
    diagIniciar();
    escolheSplash();
    optCarregar();
    listaCarregar();
    U.scr = SC_TITLE; U.wsel = 0; U.cat = 0;
    strcpy(U.cNome, "My World"); U.cSemente[0] = 0; U.cCaves = U.cVeg = true;
}

// ---------------------------------------------------------------- fundo: panorama girando
static void uiComeco() {
#ifndef MENU_SOFT
    glDisable(GL_DEPTH_TEST); glDisable(GL_CULL_FACE); glDisable(GL_FOG); glDisable(GL_LIGHTING);
    glDisable(GL_SCISSOR_TEST); glDisable(GL_ALPHA_TEST); glDepthMask(GL_TRUE);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity();
    glOrthof(-U.ox * 2 * 0 - U.ox, U.visW - U.ox, U.visH - U.oy, -U.oy, -1, 1);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
    glEnableClientState(GL_VERTEX_ARRAY);
    glDisableClientState(GL_COLOR_ARRAY); glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
#endif
}
static void uiFim() {
#ifndef MENU_SOFT
    glMatrixMode(GL_PROJECTION); glPopMatrix();
    glMatrixMode(GL_MODELVIEW); glPopMatrix();
    glDisable(GL_BLEND); glDisable(GL_TEXTURE_2D);
#endif
}

static void panorama(float dt) {
    U.spin += dt * 30.0f;
#ifndef MENU_SOFT
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    if (U.temPano) {
        glDisable(GL_BLEND);
        glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity();
        float t = 0.05f * tanf(60.0f * 3.14159265f / 180.0f);
        glFrustumf(-t, t, -t, t, 0.05f, 10.0f);
        glMatrixMode(GL_MODELVIEW);
        float pitch = sinf(U.spin / 400.0f) + 20.0f, yaw = -U.spin * 0.1f;
        glColor4ub(255, 255, 255, 255);
        glEnable(GL_TEXTURE_2D);
        glEnableClientState(GL_TEXTURE_COORD_ARRAY);
        static const float v[12] = { -1, -1, 1, 1, -1, 1, -1, 1, 1, 1, 1, 1 };
        static const float uv[8] = { 0, 0, 1, 0, 0, 1, 1, 1 };
        for (int i = 0; i < 6; i++) {
            glLoadIdentity();
            glRotatef(180, 1, 0, 0);
            glRotatef(pitch, 1, 0, 0);
            glRotatef(yaw, 0, 1, 0);
            if (i == 1) glRotatef(90, 0, 1, 0);
            if (i == 2) glRotatef(180, 0, 1, 0);
            if (i == 3) glRotatef(-90, 0, 1, 0);
            if (i == 4) glRotatef(90, 1, 0, 0);
            if (i == 5) glRotatef(-90, 1, 0, 0);
            glBindTexture(GL_TEXTURE_2D, U.pano[i].id);
            glVertexPointer(3, GL_FLOAT, 0, v);
            glTexCoordPointer(2, GL_FLOAT, 0, uv);
            glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
        }
        glDisableClientState(GL_TEXTURE_COORD_ARRAY);
        glDisable(GL_TEXTURE_2D);
        glMatrixMode(GL_PROJECTION); glPopMatrix();
        glMatrixMode(GL_MODELVIEW); glLoadIdentity();
        glEnable(GL_BLEND);
    }
#else
    for (int i = 0; i < 480 * 360; i++) { g_fb[i * 4] = 60; g_fb[i * 4 + 1] = 90; g_fb[i * 4 + 2] = 130; g_fb[i * 4 + 3] = 255; }
#endif
}
// fundo das telas fora do jogo
static void fundo(float dt) {
    panorama(dt);
    gGrad(-U.ox, -U.oy, U.visW, U.visH, 0x59FFFFFFu, 0x59000000u);
}

// ---------------------------------------------------------------- modelo 3D do jogador (pre-visualizacao)
#ifndef MENU_SOFT
static float g_sv[6 * 6 * 6 * 5];
static int g_sn;
static void sFace(const float* p0, const float* p1, const float* p2, const float* p3,
                  float u0, float v0, float u1, float v1, float mirU0, float mirU1) {
    // cantos: p0 sup-esq, p1 sup-dir, p2 inf-esq, p3 inf-dir; textura em pixels da skin 64x32
    float a = mirU0 >= 0 ? mirU0 + mirU1 - u0 : u0, b = mirU0 >= 0 ? mirU0 + mirU1 - u1 : u1;
    const float* P[4] = { p0, p1, p2, p3 };
    float U_[4] = { a, b, a, b }, V_[4] = { v0, v0, v1, v1 };
    static const int ord[6] = { 0, 1, 2, 1, 3, 2 };
    for (int k = 0; k < 6; k++) {
        int i = ord[k];
        float* o = &g_sv[g_sn * 5];
        o[0] = P[i][0]; o[1] = P[i][1]; o[2] = P[i][2]; o[3] = U_[i] / 64.0f; o[4] = V_[i] / 32.0f;
        g_sn++;
    }
}
static void sCaixa(float x, float y, float z, float w, float h, float d, float u, float v, bool esp) {
    float x0 = x, x1 = x + w, y0 = y, y1 = y + h, z0 = z, z1 = z + d;
    float m0 = esp ? u : -1, m1 = esp ? 2 * d + 2 * w : 0;
    float A[3] = { x0, y0, z1 }, B[3] = { x1, y0, z1 }, C[3] = { x0, y1, z1 }, D[3] = { x1, y1, z1 };
    sFace(A, B, C, D, u + d, v + d, u + d + w, v + d + h, m0, m1);                          // frente
    float E[3] = { x1, y0, z0 }, F[3] = { x0, y0, z0 }, G[3] = { x1, y1, z0 }, H[3] = { x0, y1, z0 };
    sFace(E, F, G, H, u + 2 * d + w, v + d, u + 2 * d + 2 * w, v + d + h, m0, m1);          // costas
    sFace(F, A, H, C, u, v + d, u + d, v + d + h, m0, m1);                                  // lado x0
    sFace(B, E, D, G, u + d + w, v + d, u + 2 * d + w, v + d + h, m0, m1);                  // lado x1
    sFace(F, E, A, B, u + d, v, u + d + w, v + d, m0, m1);                                  // topo
    sFace(C, D, H, G, u + d + w, v + d, u + d + 2 * w, v, m0, m1);                          // base
}
static void jogador3d(float cxV, float topoV, float hV, float graus) {
    if (!U.skin.id) return;
    g_sn = 0;
    sCaixa(-4, -8, -4, 8, 8, 8, 0, 0, false);
    sCaixa(-4, 0, -2, 8, 12, 4, 16, 16, false);
    sCaixa(-8, 0, -2, 4, 12, 4, 40, 16, false);
    sCaixa(4, 0, -2, 4, 12, 4, 40, 16, true);
    sCaixa(-4, 12, -2, 4, 12, 4, 0, 16, false);
    sCaixa(0, 12, -2, 4, 12, 4, 0, 16, true);
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity();
    glOrthof(-U.ox, U.visW - U.ox, U.visH - U.oy, -U.oy, -600, 600);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
    float e = hV * 2 / 32.0f;
    glTranslatef(cxV * 2, topoV * 2 + 8 * e, 0);
    glScalef(e, e, e);
    glRotatef(graus, 0, 1, 0);
    glClear(GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, U.skin.id);
    glColor4ub(255, 255, 255, 255);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glVertexPointer(3, GL_FLOAT, 5 * sizeof(float), g_sv);
    glTexCoordPointer(2, GL_FLOAT, 5 * sizeof(float), g_sv + 3);
    glDrawArrays(GL_TRIANGLES, 0, g_sn);
    glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_DEPTH_TEST);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION); glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
}
#else
static void jogador3d(float cxV, float topoV, float hV, float) {
    rect(cxV - 8, topoV, 16, 16, 0xFF8090C0u); rect(cxV - 8, topoV + 16, 16, 24, 0xFFB0A040u);
    rect(cxV - 8, topoV + 40, 16, hV - 40, 0xFF804020u);
}
#endif

// ---------------------------------------------------------------- tela de titulo
static void telaTitulo() {
    float oy = 18;
    // logo
    float lw = U.title.w / 2.0f, lh = U.title.h / 2.0f, lx = (VW - lw) / 2, ly = 6 + oy;
    spr(&U.title, lx, ly, lw, lh, 0, 0, (float)U.title.w, (float)U.title.h);
    // frase amarela girando
    {
        float len = txtLarg(U.splash);
        float fit = (VW * 0.3125f) / (len * 1.3f); if (fit > 1) fit = 1;
        float esc = (sinf(U.t * 3.14f * 2.3f) > 0 ? powf(sinf(U.t * 3.14f * 2.3f), 4) : powf(fabsf(sinf(U.t * 3.14f * 2.3f)), 4)) * 0.06f + 1.3f;
        float cx = (lx + lw) * 0.71f, cy = ly + lh - 15;
        float s = esc * fit;
        gGira(cx * 2, cy * 2, -20, s * 2);
        float w = len;
        txtRawSombra(-w / 2, 0, U.splash, 0xFF00FFFFu, 1);
        gGiraFim();
    }
    const float BW = 96, BH = 24, BX = (VW - BW) / 2, PLAY_Y = 58 + oy, SET_Y = PLAY_Y + BH + 5;
    if (botao(BX, PLAY_Y, BW, BH, "Play", true, 1, 2)) U.scr = SC_WORLDS, U.wsel = 0;
    if (botao(BX, SET_Y, BW, BH, "Settings", true, 1, 2)) { U.scr = SC_OPTIONS; U.optFrom = SC_TITLE; U.optScroll = 0; }
    // skin
    float scx = (BX + BW + VW) / 2, top = 44 + oy;
    {
        float w = tw(NOME_JOGADOR) / 2;
        rect(scx - w - 1, top - 10 - 1, w * 2 + 2, 10, 0x40000000u);
        txtSem(scx - w, top - 10, NOME_JOGADOR, C_WHITE);
    }
    jogador3d(scx, top, 58, 25.0f * sinf(U.t * 0.8f));
    botao(scx - 25, top + 58 + 2, 50, 16, "Skins", true, 1, 2);
    if (g_diagTexto[0]) { txt(2, VH - 29, g_diagTexto, 0xFF4040FFu); txt(2, VH - 19, g_diagTexto2, 0xFF4040FFu); }
    // copyright
    const char* c = "\xff" "Mojang AB";
    txt(VW - tw(c) - 2, VH - 9, c, C_WHITE);
}

// ---------------------------------------------------------------- mundos
static void dataTexto(long t, char* o, size_t n) {
    time_t tt = (time_t)t; struct tm* m = localtime(&tt);
    if (!m || t == 0) { snprintf(o, n, "-"); return; }
    strftime(o, n, "%Y-%m-%d %H:%M", m);
}
static void telaMundos(float dt) {
    const float esc = 0.88f, itemW = 120 * esc;
    int n = g_nw + 1;
    if (U.wsel >= n) U.wsel = n - 1;
    if (U.wsel < 0) U.wsel = 0;
    float alvo = U.wsel * itemW;
    U.wscroll += (alvo - U.wscroll) * (1 - powf(0.7f, dt * 60));
    if (fabsf(U.wscroll - alvo) < 0.5f) U.wscroll = alvo;
    float rowY = 36 + 14;

    // deslizar o dedo para o lado troca de mundo
    if (U.tap && U.tapDragged && fabsf(U.swipe) > 25 && fabsf(U.ty - U.sy) < 40 && !U.confirmaDel) {
        if (U.swipe < 0 && U.wsel < n - 1) U.wsel++;
        if (U.swipe > 0 && U.wsel > 0) U.wsel--;
        U.tap = false;
    }
    for (int i = 0; i < n; i++) {
        float cx = VW / 2 + i * itemW - U.wscroll, x = cx - itemW / 2;
        float dist = fabsf(cx - VW / 2);
        float a0 = 1.1f - dist * 0.0055f; if (a0 > 1) a0 = 1; if (a0 < 0.2f) a0 = 0.2f;
        unsigned al = (unsigned)(255 * a0);
        unsigned branco = (al << 24) | 0xFFFFFFu, cinza = (al << 24) | 0xA0A0A0u;
        bool sel = (i == U.wsel);
        bool quente = sel && apertado(x, rowY - 16 * esc, itemW, 108 * esc);
        unsigned titulo = (al << 24) | (quente ? 0xA0FFFFu : 0xFFFFFFu);
        if (sel) {
            float y0 = rowY - 16 * esc, y1 = rowY + 92 * esc;
            unsigned borda = (al << 24) | (quente ? 0xFFFFFFu : 0x808080u);
            moldura1(x - 1, y0, itemW + 2, y1 - y0, borda);
            rect(x, y0 + 1, itemW, y1 - y0 - 2, (((al * 0xC8) / 255) << 24) | 0x2D2D2Du);
        }
        if (i < g_nw) {
            float iw = 64 * esc, ih = 45 * esc, ix = cx - iw / 2, iy = rowY - 8 * esc;
            float aspect = iw / ih, sw = (float)U.defw.w, sh = (float)U.defw.h, sx = 0, sy = 0;
            if (sw > sh * aspect) { float w = sh * aspect; sx = (sw - w) / 2; sw = w; }
            else { float h = sw / aspect; sy = (sh - h) / 2; sh = h; }
            spr(&U.defw, ix, iy, iw, ih, sx, sy, sw, sh, branco);
            float xt = cx - 55 * esc, maxw = 110 * esc, y = rowY + 33.5f;
            char data[40], pasta[24]; dataTexto(g_w[i].quando, data, sizeof(data));
            snprintf(pasta, sizeof(pasta), "World%d", g_w[i].id);
            txtCorta(xt, y, g_w[i].nome, titulo, 1, maxw);
            y += 8 + 1 + 1.5f; txtCorta(xt, y, data, cinza, 1, maxw);
            y += 8 + 1 + 1; txtCorta(xt, y, pasta, cinza, 1, maxw);
            y += 8 + 1 + 1; txt(xt, y, g_w[i].modo == 1 ? "Creative" : "Survival", cinza, 1);
        } else {
            float ic = 54, ix = cx - ic / 2, iy = rowY + 4 * esc;
            spr(&U.touch, ix, iy, ic, ic, 168, quente ? 86.0f : 32.0f, 54, 54, branco);
            txt(cx - tw("Create new") / 2, iy + ic + 2, "Create new", titulo, 1);
        }
        // toque no item
        if (tocado(x, rowY - 16 * esc, itemW, 108 * esc)) {
            if (!sel) U.wsel = i;
            else if (i < g_nw) { if (HK.jogar) HK.jogar(g_w[i], false); return; }
            else { U.scr = SC_CREATE; U.cAvancado = false; U.cModo = 0; strcpy(U.cNome, "My World"); U.cSemente[0] = 0; U.cFoco = 0; return; }
        }
    }
    // botao apagar
    if (U.wsel < g_nw) {
        float bx = (VW - 26) / 2, by = VH - 27;
        bool q = apertado(bx, by, 26, 26);
        spr(&U.touch, bx + (q ? 2 : 0), by + (q ? 2 : 0), q ? 22 : 26, q ? 22 : 26, q ? 158.0f : 132.0f, 0, 26, 26);
        if (tocado(bx, by, 26, 26)) U.confirmaDel = true;
    }
    // cabecalho
    float lb = 4 * BAR_PX + barBtnW("Back"), rb = VW - 4 * BAR_PX - barBtnW("Create new");
    cabecalho("Select world", lb, rb - lb);
    if (botaoBarra(4 * BAR_PX, "Back")) U.scr = SC_TITLE;
    if (botaoBarra(VW - barBtnW("Create new") - 4 * BAR_PX, "Create new")) {
        U.scr = SC_CREATE; U.cAvancado = false; U.cModo = 0; strcpy(U.cNome, "My World"); U.cSemente[0] = 0; U.cFoco = 0;
    }
    if (U.confirmaDel) {
        rect(0, 0, VW, VH, 0x99000000u);
        nove(30, 100, 14, 14, 3, 40, 60, 160, 66, 3);
        txtCentro(VW / 2, 68, "Delete this world?", C_WHITE);
        if (U.wsel < g_nw) txtCorta(VW / 2 - 70, 82, g_w[U.wsel].nome, 0xFFB0B0B0u, 1, 140);
        if (botao(50, 100, 66, 18, "Delete")) { listaApagar(U.wsel); U.confirmaDel = false; if (U.wsel > g_nw) U.wsel = g_nw; }
        if (botao(124, 100, 66, 18, "Cancel")) U.confirmaDel = false;
    }
}

// ---------------------------------------------------------------- criar mundo
static long hashSemente(const char* s) {
    bool num = s[0] != 0;
    for (const char* p = s; *p; p++) if (!((*p >= '0' && *p <= '9') || (p == s && *p == '-'))) num = false;
    if (num) return atol(s);
    long h = 0; for (const char* p = s; *p; p++) h = h * 31 + *p;
    return h;
}
static void criarMundo() {
    if (g_nw >= 40) return;
    WInfo w; memset(&w, 0, sizeof(w));
    w.id = proximoId();
    strncpy(w.nome, U.cNome[0] ? U.cNome : "New world", 31);
    w.modo = U.cModo;
    w.semente = U.cSemente[0] ? hashSemente(U.cSemente) : (long)time(0);
    w.quando = (long)time(0);
    g_w[g_nw++] = w;
    listaSalvar();
    U.cFoco = 0; if (HK.teclado) HK.teclado(false);
    if (HK.jogar) HK.jogar(w, true);
}
static void telaCriar() {
    float lb = 4 * BAR_PX + barBtnW("Back"), rb = VW - 4 * BAR_PX - barBtnW("Advanced");
    cabecalho("Create a World", lb, rb - lb);
    if (botaoBarra(4 * BAR_PX, "Back")) { U.scr = SC_WORLDS; U.cFoco = 0; if (HK.teclado) HK.teclado(false); return; }
    {
        float w = barBtnW("Advanced"), x = VW - w - 4 * BAR_PX, y = BAR_Y + (BAR_H - 13.5f) / 2;
        bool q = apertado(x, y, w, 13.5f);
        botaoArte(x, y, w, 13.5f, q || U.cAvancado, 2);
        botaoRotulo(x, y, w, 13.5f, "Advanced", q, true, 1);
        if (tocado(x, y, w, 13.5f)) U.cAvancado = !U.cAvancado;
    }
    nove(30, 100, 14, 14, 3, 6, 22, VW - 12, VH - 26, 3);
    float lx = 14, cw = 100, rx = 124;
    bool tocouCampo = false;
    txt(lx, 27, "Name", C_TXT);
    campo(lx, 37, cw, 14, U.cNome, "New world", U.cFoco == 1);
    if (tocado(lx, 37, cw, 14)) { U.cFoco = 1; tocouCampo = true; if (HK.teclado) HK.teclado(true); }
    txt(lx, 57, "Game Mode", C_TXT);
    if (botao(lx, 67, 48, 14, "Survival", true, 1, 2, U.cModo == 0)) U.cModo = 0;
    if (botao(lx + 52, 67, 48, 14, "Creative", true, 1, 2, U.cModo == 1)) U.cModo = 1;
    if (!U.cAvancado) {
        txtQuebra(rx, 28, U.cModo == 1 ? "Easily destroy and place blocks. No damage, flying and other cool stuff."
                                       : "Limited resources, you'll need tools. You may get hurt. Watch out for Monsters.",
                  C_WHITE, 1, VW - rx - 12);
    } else {
        txt(rx, 27, "Seed", C_TXT);
        campo(rx, 37, 100, 14, U.cSemente, "", U.cFoco == 2);
        if (tocado(rx, 37, 100, 14)) { U.cFoco = 2; tocouCampo = true; if (HK.teclado) HK.teclado(true); }
        const char* nomes[2] = { "Generate Caves", "Extra Vegetation" };
        bool* val[2] = { &U.cCaves, &U.cVeg };
        for (int i = 0; i < 2; i++) {
            float y = 58 + i * 20;
            txt(rx, y + 3.5f, nomes[i], C_TXT);
            float ix = rx + 98 - 28 + 4; (void)ix;
            interruptor(VW - 14 - 28, y, *val[i]);
            if (tocado(rx, y, VW - rx - 8, 16)) *val[i] = !*val[i];
        }
    }
    if (botao(VW / 2 - 55, 150, 110, 18, "Create World!")) { criarMundo(); return; }
    // tocar fora dos campos tira o teclado
    if (U.tap && !tocouCampo && !U.tapDragged) { U.cFoco = 0; if (HK.teclado) HK.teclado(false); }
}

// ---------------------------------------------------------------- opcoes
static const float L_H = 16, HDR_H = 9;
static float alturaLista(int c) {
    float h = 0; for (int i = 0; i < CATN[c]; i++) h += L_H + (CATL[c][i].grupo ? HDR_H : 0); return h;
}
static void telaOpcoes() {
    // barra lateral
    rect(0, 0, 36, VH, 0xFF828795u);
    float lb = 4 * BAR_PX + barBtnW("Back");
    cabecalho("Options", lb, VW - lb);
    if (botaoBarra(4 * BAR_PX, "Back")) { optSalvar(); U.scr = U.optFrom; return; }
    // categorias
    float paneY0 = BAR_H + 3, paneH = VH - paneY0 - 2;
    float catY0 = floorf(paneY0 + (paneH - 107) / 2);
    static const float uv[4][2] = { { 24, 0 }, { 0, 0 }, { 24, 24 }, { 0, 24 } };
    for (int i = 0; i < 4; i++) {
        float y = catY0 + i * 27;
        bool ativo = U.cat == i;
        botaoArte(4, y, 26, 26, ativo || apertado(4, y, 26, 26), 2);
        spr(&U.gui, 4 + 1, y + 1 + (i == 3 ? 1 : 0), 24, 24, 90 + uv[i][0], 50 + uv[i][1], 24, 24);
        if (tocado(4, y, 26, 26)) { U.cat = i; U.optScroll = 0; }
    }
    int c = U.cat, n = CATN[c];
    float itemsX = 26 + 20, itemsW = VW - itemsX - 6;
    float total = alturaLista(c), maxS = total - paneH; if (maxS < 0) maxS = 0;
    // arrastar na vertical rola a lista (a menos que o dedo tenha comecado num controle deslizante)
    bool naLista = U.down && dentroR(U.sx, U.sy, itemsX, paneY0, itemsW + 6, paneH);
    static bool arrastaSlider = false;
    if (!U.down) arrastaSlider = false;
    if (naLista && U.dragged && !arrastaSlider) { U.optScroll -= U.ddy; }
    U.ddy = 0; U.ddx = 0;
    if (U.optScroll < 0) U.optScroll = 0;
    if (U.optScroll > maxS) U.optScroll = maxS;
    gRecorte((itemsX - 2) * 2, paneY0 * 2, (VW - itemsX + 2) * 2, paneH * 2);
    float y = paneY0 - U.optScroll;
    for (int i = 0; i < n; i++) {
        const Linha& r = CATL[c][i];
        if (r.grupo) { if (y + HDR_H > paneY0 - 12 && y < paneY0 + paneH) txt(itemsX + 2, y + 2, r.grupo, C_WHITE); y += HDR_H; }
        if (y + L_H > paneY0 - 2 && y < paneY0 + paneH + 2) {
            int& v = g_opt[c][i];
            bool quente = apertado(itemsX, y, itemsW, L_H);
            unsigned corRot = quente ? C_WHITE : 0xFFBBBBBBu;
            char buf[16]; const char* vt = 0;
            bool bol = r.tipo == 'b';
            if (r.tipo == 'p') { snprintf(buf, sizeof(buf), "%d%%", r.pmin + v * r.pstep); vt = buf; }
            else if (r.tipo == 'c' || r.tipo == 'o') vt = r.val[v < r.n ? v : 0];
            float btnW = r.tipo == 'o' ? tw("Open") + 10 : 0;
            float wx = itemsX + itemsW - (r.tipo == 'o' ? btnW : bol ? 28 : 60) - 6;
            float vw = vt ? tw(vt) : 0;
            float labMax = (wx - itemsX) - (vt ? vw + 8 : 4);
            txtCorta(itemsX, y + (L_H - 8) / 2, r.rot, corRot, 1, labMax < 8 ? 8 : labMax);
            if (r.tipo == 'o') {
                botaoArte(wx, y + 1, btnW, L_H - 2, quente, 2);
                botaoRotulo(wx, y + 1, btnW, L_H - 2, "Open", quente, true, 1);
                txt(wx - 4 - vw, y + (L_H - 8) / 2, vt, corRot, 1);
            } else if (bol) {
                interruptor(wx, y + (L_H - 15) / 2, v == 1);
                if (tocado(itemsX, y, itemsW, L_H)) { v ^= 1; optSalvar(); }
            } else {
                float sy0 = y, trackX = wx + 5, bar = 50, cy = floorf(sy0 + L_H / 2);
                rect(trackX, cy - 1.5f, bar, 3, 0xFF706C70u);
                if (r.tipo != 'p' && r.n > 2) {
                    float step = bar / (r.n - 1), tx = trackX - 1;
                    for (int k = 0; k < r.n; k++, tx += step) rect(floorf(tx), cy - 3.5f, 4, 7, 0xFF908590u);
                }
                // dedo comecou no controle: acompanha o dedo
                if (U.down && dentroR(U.sx, U.sy, wx - 4, y, 68, L_H)) {
                    arrastaSlider = true;
                    float k = (U.px - trackX) / bar; if (k < 0) k = 0; if (k > 1) k = 1;
                    v = (int)(k * (r.n - 1) + 0.5f);
                }
                if (U.tap && dentroR(U.tx, U.ty, wx - 4, y, 68, L_H)) {
                    float k = (U.tx - trackX) / bar; if (k < 0) k = 0; if (k > 1) k = 1;
                    v = (int)(k * (r.n - 1) + 0.5f);
                    U.tap = false; optSalvar();
                }
                float prog = r.n > 1 ? (float)v / (r.n - 1) : 0;
                spr(&U.gui, floorf(trackX + bar * prog - 4.5f), cy - 7, 9, 14, 70, 79, 9, 14);
                if (vt) txt(wx - 4 - vw, y + (L_H - 8) / 2, vt, corRot, 1);
            }
        }
        y += L_H;
    }
    gRecorteOff();
    // barra de rolagem
    if (total > paneH) {
        float bh = paneH * paneH / total, by = paneY0 + (paneH - bh) * (maxS > 0 ? U.optScroll / maxS : 0);
        rect(VW - 3, by, 2, bh, 0xFFBBBBBBu);
    }
}

// ---------------------------------------------------------------- pausa (por cima do jogo)
static void telaPausa() {
    rect(-U.ox / 2, -U.oy / 2, U.visW / 2, U.visH / 2, 0x7F000000u);
    const float BW = 96, BH = 20, BX = (VW - BW) / 2, Y0 = 56;
    txtCentro(VW / 2, Y0 - 14, "Game menu", C_WHITE);
    if (botao(BX, Y0, BW, BH, "Back to Game")) { U.scr = SC_GAME; return; }
    if (botao(BX, Y0 + 25, BW, BH, "Options")) { U.scr = SC_OPTIONS; U.optFrom = SC_PAUSE; U.optScroll = 0; return; }
    if (botao(BX, Y0 + 50, BW, BH, "Quit to Title")) { if (HK.sairParaTitulo) HK.sairParaTitulo(); U.scr = SC_TITLE; return; }
}

// ---------------------------------------------------------------- quadro e entrada de teclado
static void uiQuadro(float dt) {
    U.t += dt;
    uiComeco();
    if (U.scr == SC_PAUSE) {
        telaPausa();
    } else if (U.scr == SC_OPTIONS && U.optFrom == SC_PAUSE) {
        rect(-U.ox / 2, -U.oy / 2, U.visW / 2, U.visH / 2, 0xFF303030u);   // opcoes por cima de fundo escuro
        telaOpcoes();
    } else if (U.scr != SC_GAME) {
        fundo(dt);
        switch (U.scr) {
            case SC_TITLE:   telaTitulo(); break;
            case SC_WORLDS:  telaMundos(dt); break;
            case SC_CREATE:  telaCriar(); break;
            case SC_OPTIONS: telaOpcoes(); break;
        }
    }
    uiFim();
    U.tap = false;
}
// letra digitada. maiuscula: o shift estava ligado
static void uiTecla(char ch) {
    char* b = 0; size_t max = 0;
    if (U.scr == SC_CREATE && U.cFoco == 1) { b = U.cNome; max = 30; }
    if (U.scr == SC_CREATE && U.cFoco == 2) { b = U.cSemente; max = 18; }
    if (!b) return;
    size_t n = strlen(b);
    if (ch == 8) { if (n) b[n - 1] = 0; return; }
    if (n >= max) return;
    if (U.cFoco == 2 && !((ch >= '0' && ch <= '9') || ch == '-')) { if (!((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z'))) return; }
    b[n] = ch; b[n + 1] = 0;
}
// tecla "voltar" do Android. devolve true se o menu tratou
static bool uiVoltar() {
    switch (U.scr) {
        case SC_WORLDS: U.scr = SC_TITLE; return true;
        case SC_CREATE:
            if (U.cFoco) { U.cFoco = 0; if (HK.teclado) HK.teclado(false); return true; }
            U.scr = SC_WORLDS; return true;
        case SC_OPTIONS: optSalvar(); U.scr = U.optFrom; return true;
        case SC_PAUSE: U.scr = SC_GAME; return true;
        default: return false;
    }
}

#endif
