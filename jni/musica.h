// musica.h - musica de fundo. As faixas (OGG mono 22050 Hz, geradas no build a partir do music.bin do PSP)
// ficam em assets/music/. Uma thread decodifica a faixa e enche um buffer circular que o mixer do audio.h le.
#ifndef MUSICA_H
#define MUSICA_H

#include <pthread.h>
#include <unistd.h>
#include <sys/resource.h>

extern "C" {
typedef struct stb_vorbis stb_vorbis;
stb_vorbis* stb_vorbis_open_memory(const unsigned char* data, int len, int* error, const void* alloc);
int stb_vorbis_get_samples_short_interleaved(stb_vorbis* f, int channels, short* buffer, int num_shorts);
void stb_vorbis_close(stb_vorbis* f);
}

static const int MUS_N = 22;
static const char* const MUS_NOMES[MUS_N] = {
    "calm1", "calm2", "calm3", "hal1", "hal2", "hal3", "hal4", "nuance1", "nuance2",
    "creative1", "creative2", "creative3", "creative4", "creative5", "creative6",
    "menu1", "menu2", "menu3", "menu4", "piano1", "piano2", "piano3" };

static pthread_t g_musThread;
static bool g_musThreadOk = false;
static volatile int g_musPedido = -1;     // faixa pedida (-1 = nenhuma)
static volatile int g_musTocandoF = 0;    // a thread esta decodificando uma faixa
static volatile int g_musParar = 0;

static void musGravar(const short* d, int n) {
    int i = 0;
    while (i < n && !g_musParar) {
        uint32_t livre = MUS_RING - (g_musW - g_musR);
        if (livre < 256) { usleep(20000); continue; }
        int c = n - i; if ((uint32_t)c > livre) c = (int)livre;
        for (int k = 0; k < c; k++) g_musRing[(g_musW + k) & (MUS_RING - 1)] = d[i + k];
        __sync_synchronize();
        g_musW += c;
        i += c;
    }
}

static void* musThread(void*) {
    setpriority(PRIO_PROCESS, 0, 10);       // so esta thread: o jogo tem prioridade
    for (;;) {
        int p = g_musPedido;
        if (p < 0) { usleep(40000); continue; }
        g_musTocandoF = 1;
        g_musPedido = -1;
        std::vector<unsigned char> dados;
        char nome[48];
        snprintf(nome, sizeof(nome), "music/%s.ogg", MUS_NOMES[p]);
        if (readAsset(nome, dados) && !dados.empty()) {
            int err = 0;
            stb_vorbis* v = stb_vorbis_open_memory(&dados[0], (int)dados.size(), &err, 0);
            if (v) {
                static short blk[2048];
                while (!g_musParar) {
                    int n = stb_vorbis_get_samples_short_interleaved(v, 1, blk, 2048);
                    if (n <= 0) break;
                    musGravar(blk, n);
                }
                stb_vorbis_close(v);
            }
        }
        g_musTocandoF = 0;
    }
    return 0;
}

// chamada todo quadro. noJogo = true quando o mundo esta aberto (jogando ou no menu de pausa)
static void musicaAtualizar(float dt, bool noJogo) {
    static float espera = -1;
    static int ultima = -1;
    static unsigned heard = 0;
    bool quer = noJogo && g_somOk && g_somPct[CAT_MUSICA] > 0 && g_somPct[CAT_MASTER] > 0;
    g_musVol = (int)(256 * 0.7f * (g_somPct[CAT_MUSICA] / 100.0f) * (g_somPct[CAT_MASTER] / 100.0f));
    if (!quer) {
        if (g_musTocandoF || g_musPedido >= 0) { g_musParar = 1; g_musFlush = 1; }
        espera = -1;
        return;
    }
    if (g_musTocandoF || g_musPedido >= 0) { espera = -1; return; }
    if (g_musParar) { g_musParar = 0; }
    if (espera < 0) espera = (ultima < 0) ? 10.0f + (rand() % 200) * 0.1f : 20.0f + (rand() % 1300) * 0.1f;
    espera -= dt;
    if (espera > 0) return;
    espera = -1;
    if (!g_musThreadOk) {
        g_musRing = (short*)calloc(MUS_RING, sizeof(short));
        if (!g_musRing) return;
        if (pthread_create(&g_musThread, 0, musThread, 0) != 0) return;
        g_musThreadOk = true;
    }
    unsigned todas = (1u << MUS_N) - 1;
    if ((heard & todas) == todas) heard = 0;
    int livres = 0;
    for (int i = 0; i < MUS_N; i++) if (!(heard & (1u << i)) && i != ultima) livres++;
    if (livres <= 0) { heard = 0; return; }
    int k = rand() % livres, esc = 0;
    for (int i = 0; i < MUS_N; i++) {
        if ((heard & (1u << i)) || i == ultima) continue;
        if (k-- == 0) { esc = i; break; }
    }
    heard |= 1u << esc; ultima = esc;
    g_musParar = 0;
    g_musPedido = esc;
}

#endif
