// audio.h - sons do jogo (pacote sounds.bin do projeto de PSP) tocados com OpenSL ES.
// O pacote tem sons mono de 8 bits a 22050 Hz. Um mixer proprio soma ate 16 sons ao mesmo tempo.
#ifndef AUDIO_H
#define AUDIO_H

#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <vector>

#ifndef SOM_SEM_OPENSL
#include <SLES/OpenSLES.h>
#include <SLES/OpenSLES_Android.h>
#endif

enum { CAT_MASTER, CAT_MUSICA, CAT_BLOCOS, CAT_HOSTIL, CAT_AMIGO, CAT_JOGADOR, CAT_AMBIENTE, CAT_UI };

struct SomEntrada { char nome[24]; uint32_t offset, frames; };
struct SomVoz {
    const signed char* d;
    uint32_t n, frame, frac, passo;
    int vol;                       // 0..256
    volatile int tocando;
};

static const int SOM_VOZES = 16, SOM_BUF = 512;
static std::vector<unsigned char> g_somDados;
static const SomEntrada* g_somIdx = 0;
static int g_somN = 0;
static const signed char* g_somPcm = 0;
static uint32_t g_somTaxa = 22050;
static SomVoz g_vozes[SOM_VOZES];
static int g_somPct[8] = { 100, 100, 100, 100, 100, 100, 100, 100 };   // volumes das opcoes (%)
static bool g_somOk = false;

// musica de fundo: buffer circular de 16 bits mono (22050 Hz) enchido pela thread do musica.h
#define MUS_RING 32768
static short* g_musRing = 0;
static volatile uint32_t g_musW = 0, g_musR = 0;
static volatile int g_musVol = 0;       // 0..256
static volatile int g_musFlush = 0;

// carrega o pacote (ja lido da pasta assets)
static bool somCarregarPacote(const unsigned char* p, size_t tam) {
    if (tam < 16) return false;
    uint32_t h[4]; memcpy(h, p, 16);
    if (h[0] != 0x4753434DU || h[1] == 0 || h[1] > 4096 || h[3] == 0) return false;
    size_t idx = 16 + (size_t)h[1] * sizeof(SomEntrada);
    if (idx + h[2] > tam) return false;
    g_somIdx = (const SomEntrada*)(p + 16);
    g_somN = (int)h[1];
    g_somPcm = (const signed char*)(p + idx);
    g_somTaxa = h[3];
    for (int i = 0; i < g_somN; i++)
        if ((size_t)g_somIdx[i].offset + g_somIdx[i].frames > h[2]) return false;
    return true;
}

// soma as vozes ativas em 'saida' (n amostras de 16 bits mono)
static void somMisturar(short* saida, int n) {
    static int acc[SOM_BUF * 4];
    if (n > SOM_BUF * 4) n = SOM_BUF * 4;
    memset(acc, 0, sizeof(int) * n);
    for (int v = 0; v < SOM_VOZES; v++) {
        SomVoz& s = g_vozes[v];
        if (!s.tocando) continue;
        uint32_t frame = s.frame, frac = s.frac;
        int i = 0;
        for (; i < n; i++) {
            if (frame >= s.n) { s.tocando = 0; break; }
            int a = s.d[frame] << 8;
            int b = (frame + 1 < s.n) ? (s.d[frame + 1] << 8) : a;
            int amostra = a + (((b - a) * (int)(frac >> 8)) >> 8);
            acc[i] += (amostra * s.vol) >> 8;
            frac += s.passo;
            frame += frac >> 16;
            frac &= 0xFFFF;
        }
        s.frame = frame; s.frac = frac;
    }
    if (g_musRing) {
        if (g_musFlush) { g_musR = g_musW; g_musFlush = 0; }
        uint32_t r = g_musR, w = g_musW;
        __sync_synchronize();
        int vol = g_musVol;
        for (int i = 0; i < n && r != w; i++, r++) acc[i] += (g_musRing[r & (MUS_RING - 1)] * vol) >> 8;
        g_musR = r;
    }
    for (int i = 0; i < n; i++) {
        int x = acc[i];
        saida[i] = (short)(x > 32767 ? 32767 : x < -32768 ? -32768 : x);
    }
}

// toca um som pelo nome (escolhe uma das variacoes ao acaso). volume 0..1, pitch 1 = normal
static void somTocar(const char* nome, float volume, float pitch, int cat) {
    if (!g_somOk || g_somN == 0) return;
    int ach[16], na = 0;
    for (int i = 0; i < g_somN && na < 16; i++) if (strcmp(g_somIdx[i].nome, nome) == 0) ach[na++] = i;
    if (!na) return;
    const SomEntrada& e = g_somIdx[ach[rand() % na]];
    float v = 0.6f * volume * (g_somPct[CAT_MASTER] / 100.0f) * (g_somPct[cat] / 100.0f);
    if (v <= 0.001f) return;
    if (v > 1.5f) v = 1.5f;
    for (int i = 0; i < SOM_VOZES; i++) {
        SomVoz& s = g_vozes[i];
        if (s.tocando) continue;
        s.d = g_somPcm + e.offset; s.n = e.frames; s.frame = 0; s.frac = 0;
        s.passo = (uint32_t)(pitch * 65536.0f);
        s.vol = (int)(v * 256.0f);
        s.tocando = 1;           // por ultimo: o mixer so le depois disso
        return;
    }
}

// sons dos blocos: nome do tipo de passo conforme o bloco
static const char* somNomeBloco(unsigned char id) {
    switch (id) {
        case BLOCK_GRASS: case BLOCK_LEAVES: case BLOCK_TALLGRASS: case BLOCK_FLOWER: case BLOCK_ROSE:
        case BLOCK_CACTUS: case BLOCK_REEDS: return "step.grass";
        case BLOCK_DIRT: case BLOCK_GRAVEL: case BLOCK_CLAY: return "step.gravel";
        case BLOCK_SAND: return "step.sand";
        case BLOCK_LOG: case BLOCK_PLANKS: case BLOCK_PUMPKIN: return "step.wood";
        case BLOCK_SNOW_BLOCK: case BLOCK_TOPSNOW: return "step.cloth";
        default: return "step.stone";
    }
}
static void somBloco(unsigned char id, float volume, float pitch, int cat) { somTocar(somNomeBloco(id), volume, pitch, cat); }
static void somClique() { somTocar("random.click", 0.8f, 1.0f, CAT_UI); }

// ---------------------------------------------------------------- OpenSL ES
#ifndef SOM_SEM_OPENSL
static SLObjectItf g_slEngineObj = 0, g_slMixObj = 0, g_slPlayerObj = 0;
static SLPlayItf g_slPlay = 0;
static SLAndroidSimpleBufferQueueItf g_slFila = 0;
static short g_slBuf[3][SOM_BUF];
static int g_slProx = 0;

static void somCallback(SLAndroidSimpleBufferQueueItf fila, void*) {
    short* b = g_slBuf[g_slProx];
    g_slProx = (g_slProx + 1) % 3;
    somMisturar(b, SOM_BUF);
    (*fila)->Enqueue(fila, b, SOM_BUF * sizeof(short));
}

static void somIniciar(const unsigned char* dados, size_t tam) {
    if (g_somOk) return;
    if (!somCarregarPacote(dados, tam)) return;
    SLEngineItf eng;
    if (slCreateEngine(&g_slEngineObj, 0, 0, 0, 0, 0) != SL_RESULT_SUCCESS) return;
    if ((*g_slEngineObj)->Realize(g_slEngineObj, SL_BOOLEAN_FALSE) != SL_RESULT_SUCCESS) return;
    if ((*g_slEngineObj)->GetInterface(g_slEngineObj, SL_IID_ENGINE, &eng) != SL_RESULT_SUCCESS) return;
    if ((*eng)->CreateOutputMix(eng, &g_slMixObj, 0, 0, 0) != SL_RESULT_SUCCESS) return;
    if ((*g_slMixObj)->Realize(g_slMixObj, SL_BOOLEAN_FALSE) != SL_RESULT_SUCCESS) return;

    SLDataLocator_AndroidSimpleBufferQueue fonteLoc = { SL_DATALOCATOR_ANDROIDSIMPLEBUFFERQUEUE, 3 };
    SLDataFormat_PCM fmt;
    fmt.formatType = SL_DATAFORMAT_PCM;
    fmt.numChannels = 1;
    fmt.samplesPerSec = SL_SAMPLINGRATE_22_05;
    fmt.bitsPerSample = SL_PCMSAMPLEFORMAT_FIXED_16;
    fmt.containerSize = SL_PCMSAMPLEFORMAT_FIXED_16;
    fmt.channelMask = SL_SPEAKER_FRONT_CENTER;
    fmt.endianness = SL_BYTEORDER_LITTLEENDIAN;
    SLDataSource fonte = { &fonteLoc, &fmt };
    SLDataLocator_OutputMix destLoc = { SL_DATALOCATOR_OUTPUTMIX, g_slMixObj };
    SLDataSink dest = { &destLoc, 0 };
    const SLInterfaceID ids[1] = { SL_IID_ANDROIDSIMPLEBUFFERQUEUE };
    const SLboolean req[1] = { SL_BOOLEAN_TRUE };
    if ((*eng)->CreateAudioPlayer(eng, &g_slPlayerObj, &fonte, &dest, 1, ids, req) != SL_RESULT_SUCCESS) return;
    if ((*g_slPlayerObj)->Realize(g_slPlayerObj, SL_BOOLEAN_FALSE) != SL_RESULT_SUCCESS) return;
    if ((*g_slPlayerObj)->GetInterface(g_slPlayerObj, SL_IID_PLAY, &g_slPlay) != SL_RESULT_SUCCESS) return;
    if ((*g_slPlayerObj)->GetInterface(g_slPlayerObj, SL_IID_ANDROIDSIMPLEBUFFERQUEUE, &g_slFila) != SL_RESULT_SUCCESS) return;
    (*g_slFila)->RegisterCallback(g_slFila, somCallback, 0);
    g_somOk = true;
    for (int i = 0; i < 3; i++) somCallback(g_slFila, 0);     // enche a fila
    (*g_slPlay)->SetPlayState(g_slPlay, SL_PLAYSTATE_PLAYING);
}
static void somPausa(bool pausa) {
    if (g_slPlay) (*g_slPlay)->SetPlayState(g_slPlay, pausa ? SL_PLAYSTATE_PAUSED : SL_PLAYSTATE_PLAYING);
}
#else
static void somIniciar(const unsigned char* dados, size_t tam) { if (somCarregarPacote(dados, tam)) g_somOk = true; }
static void somPausa(bool) {}
#endif

#endif
