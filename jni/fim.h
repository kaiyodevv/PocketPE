static void desenhar(Tela* t, bool comHud) {
    double qa = agora();
    float olhoY = pos[1] + ALTURA_OLHOS;
    bool sub = isLiquidId(bloco((int)floorf(pos[0]), (int)floorf(olhoY), (int)floorf(pos[2])));
    float ceu[4]; corCeu(ceu);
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
    } else {   // neblina de distancia: esconde os pedacos do mapa que aparecem ao longe
        static const float limF[4] = { 24, 40, 64, 120 };
        float fim = limF[optDist()];
        glEnable(GL_FOG);
        glFogf(GL_FOG_MODE, GL_LINEAR);
        glFogf(GL_FOG_START, fim * 0.55f);
        glFogf(GL_FOG_END, fim);
        glFogfv(GL_FOG_COLOR, ceu);
    }

    {   // campo de visao: abre um pouco ao correr
        float asp0 = (float)t->largura / (t->altura > 0 ? t->altura : 1), kf = 1.0f + 0.14f * g_fovAmt;
        glMatrixMode(GL_PROJECTION);
        glLoadIdentity();
        glFrustumf(-0.1f * asp0 * kf, 0.1f * asp0 * kf, -0.1f * kf, 0.1f * kf, 0.2f, 150.0f);
    }
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    diagMarca(20);
    g_tp = optTerceira();
    float cam[3] = { pos[0], olhoY, pos[2] }, camYaw = yaw, camPitch = pitch;
    if (g_tp) {   // camera atras (1) ou na frente (2); para antes de entrar em um bloco
        float yr0 = yaw * PI / 180.0f, pr0 = pitch * PI / 180.0f, sg = g_tp == 1 ? -1.0f : 1.0f;
        float dd[3] = { sinf(yr0) * cosf(pr0) * sg, sinf(pr0) * sg, -cosf(yr0) * cosf(pr0) * sg };
        float dist = 0;
        for (float d = 0.1f; d <= 3.5f; d += 0.1f) {
            if (solido((int)floorf(pos[0] + dd[0] * d), (int)floorf(olhoY + dd[1] * d), (int)floorf(pos[2] + dd[2] * d))) break;
            dist = d;
        }
        if (dist > 0.3f) dist -= 0.2f;
        for (int i = 0; i < 3; i++) cam[i] += dd[i] * dist;
        if (g_tp == 2) { camYaw = yaw + 180.0f; camPitch = -pitch; }
    } else if (optBalanco() && g_bobAmt > 0.0005f) {   // mesma formula do Minecraft: balanco, sobe/desce e inclinacao
        float A = -g_bobFase, b = g_bobAmt;
        glTranslatef(sinf(A) * b * 0.5f, -fabsf(cosf(A) * b), 0);
        glRotatef(sinf(A) * b * 3.0f, 0, 0, 1);
        glRotatef(fabsf(cosf(A - 0.2f) * b) * 5.0f, 1, 0, 0);
    }
    glRotatef(-camPitch, 1, 0, 0);
    glRotatef(camYaw, 0, 1, 0);
    if (!sub) ceuDesenhar();
    glTranslatef(-cam[0], -cam[1], -cam[2]);

    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glEnable(GL_ALPHA_TEST);
    glAlphaFunc(GL_GREATER, 0.5f);
    glEnable(GL_CULL_FACE);
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, t->atlas);
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glEnableClientState(GL_COLOR_ARRAY);

    float yr = yaw * PI / 180.0f;
    float fx = sinf(yr), fz = -cosf(yr);
    {   // campo de visao desta imagem (usado para pular o que esta fora da tela)
        float asp = (float)t->largura / (t->altura > 0 ? t->altura : 1);
        frustumPreparar(cam, camYaw, camPitch, asp, 1.0f + 0.14f * g_fovAmt);
        static const float lim[4] = { 24, 40, 64, 120 };
        g_distMax = sub ? 20.0f : lim[optDist()] + 8.0f;
    }
    int nDesenhos = 0;
    for (int passo = 0; passo < 2; passo++) {   // passo 1 = rede de seguranca: se o corte tirou tudo, desenha sem cortar
    if (passo == 1) { if (nDesenhos > 0) break; g_resgates++; }
    bool corta = passo == 0;
    for (int cx = 0; cx < CHUNKS; cx++)
        for (int cz = 0; cz < CHUNKS; cz++) {
            std::vector<Vertice>& m = malha[cx][cz];
            if (m.empty()) continue;
            float ddx = cx * 16 + 8 - pos[0], ddz = cz * 16 + 8 - pos[2];
            if (sqrtf(ddx * ddx + ddz * ddz) > g_distMax + 4) continue;
            float bx = cx * 16.0f, bz = cz * 16.0f;
            if (corta && !caixaVisivel(bx, 0, bz, bx + 16, WORLD_H, bz + 16)) continue;
            glVertexPointer(3, GL_FLOAT, sizeof(Vertice), &m[0].x);
            glTexCoordPointer(2, GL_FLOAT, sizeof(Vertice), &m[0].u);
            glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(Vertice), m[0].cor);
            int ini = -1;   // junta faixas de altura vizinhas visiveis em uma chamada so
            for (int sec = 0; sec <= NSEC; sec++) {
                bool ve = false;
                if (sec < NSEC) {
                    int a = sec ? g_secFim[cx][cz][sec - 1] : 0, b = g_secFim[cx][cz][sec];
                    ve = b > a && (!corta || caixaVisivel(bx, sec * 16.0f, bz, bx + 16, sec * 16.0f + 16, bz + 16));
                }
                if (ve && ini < 0) ini = sec ? g_secFim[cx][cz][sec - 1] : 0;
                if (!ve && ini >= 0) {
                    int fim = g_secFim[cx][cz][sec - 1];
                    if (fim > ini) { glDrawArrays(GL_TRIANGLES, ini, (GLsizei)(fim - ini)); nDesenhos++; }
                    ini = -1;
                }
            }
        }
    }

    { GLenum er = glGetError(); if (er) g_glErr = er; }
    tmedia(g_msT, qa); qa = agora();
    // itens soltos e criaturas
    diagMarca(21);
    dropsDesenhar(t->atlas);
    diagMarca(22);
    mobsDesenhar();
    diagMarca(23);
    tmedia(g_msM, qa); qa = agora();
    if (g_tp && comHud) jogadorDesenhar();
    glBindTexture(GL_TEXTURE_2D, t->atlas);
    particulasDesenhar();
    diagMarca(24);

    // agua: translucida, desenhada depois do resto
    glDisable(GL_ALPHA_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    for (int cx = 0; cx < CHUNKS; cx++)
        for (int cz = 0; cz < CHUNKS; cz++) {
            std::vector<Vertice>& m = malhaAgua[cx][cz];
            if (m.empty()) continue;
            float ddx = cx * 16 + 8 - pos[0], ddz = cz * 16 + 8 - pos[2];
            if (ddx * ddx + ddz * ddz > (g_distMax + 12) * (g_distMax + 12)) continue;
            if (!caixaVisivel(cx * 16.0f, 0, cz * 16.0f, cx * 16.0f + 16, WORLD_H, cz * 16.0f + 16)) continue;
            glVertexPointer(3, GL_FLOAT, sizeof(Vertice), &m[0].x);
            glTexCoordPointer(2, GL_FLOAT, sizeof(Vertice), &m[0].u);
            glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(Vertice), m[0].cor);
            glDrawArrays(GL_TRIANGLES, 0, (GLsizei)m.size());
        }
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    diagMarca(25);
    if (!sub) nuvensDesenhar();
    noiteDesenhar();
    if (!g_tochas.empty() && !sub) {   // luz das tochas: soma o brilho quente por cima (escuro dos lugares fechados e da noite)
        glDisable(GL_FOG);
        glEnable(GL_ALPHA_TEST);
        glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE);
        glDepthMask(GL_FALSE);
        glBindTexture(GL_TEXTURE_2D, t->atlas);
        for (int cx = 0; cx < CHUNKS; cx++)
            for (int cz = 0; cz < CHUNKS; cz++) {
                float ddx = cx * 16 + 8 - pos[0], ddz = cz * 16 + 8 - pos[2];
                if (ddx * ddx + ddz * ddz > 70.0f * 70.0f || ddx * ddx + ddz * ddz > (g_distMax + 12) * (g_distMax + 12)) continue;
                if (!caixaVisivel(cx * 16.0f, 0, cz * 16.0f, cx * 16.0f + 16, WORLD_H, cz * 16.0f + 16)) continue;
                for (int qual = 0; qual < 2; qual++) {
                    if (qual == 1 && luzDia() >= 0.7f) break;   // ao ar livre so de noite
                    std::vector<Vertice>& m = qual == 0 ? malhaLuz[cx][cz] : malhaLuzS[cx][cz];
                    if (m.empty()) continue;
                    glVertexPointer(3, GL_FLOAT, sizeof(Vertice), &m[0].x);
                    glTexCoordPointer(2, GL_FLOAT, sizeof(Vertice), &m[0].u);
                    glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(Vertice), m[0].cor);
                    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)m.size());
                }
            }
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
        glDisable(GL_ALPHA_TEST);
        glEnable(GL_FOG);
    }
    diagMarca(26);
    tmedia(g_msO, qa); qa = agora();

    // rachaduras no bloco que esta sendo quebrado
    if (g_mProg > 0.03f && g_mx >= 0 && sobrevivencia() && comHud) {
        int est = (int)(g_mProg * 10.0f); if (est > 9) est = 9;
        float u0 = est / 16.0f + 0.002f, u1 = (est + 1) / 16.0f - 0.002f, v0 = 15.0f / 16 + 0.002f, v1 = 1.0f - 0.002f;
        float e = 0.004f, x0 = g_mx - e, y0 = g_my - e, z0 = g_mz - e, x1 = g_mx + 1 + e, y1 = g_my + 1 + e, z1 = g_mz + 1 + e;
        const float P[6][4][3] = {
            { { x0,y0,z1 }, { x1,y0,z1 }, { x0,y1,z1 }, { x1,y1,z1 } },
            { { x1,y0,z1 }, { x1,y0,z0 }, { x1,y1,z1 }, { x1,y1,z0 } },
            { { x1,y0,z0 }, { x0,y0,z0 }, { x1,y1,z0 }, { x0,y1,z0 } },
            { { x0,y0,z0 }, { x0,y0,z1 }, { x0,y1,z0 }, { x0,y1,z1 } },
            { { x0,y1,z1 }, { x1,y1,z1 }, { x0,y1,z0 }, { x1,y1,z0 } },
            { { x0,y0,z0 }, { x1,y0,z0 }, { x0,y0,z1 }, { x1,y0,z1 } } };
        const float uv[8] = { u0, v1, u1, v1, u0, v0, u1, v0 };
        glDisableClientState(GL_COLOR_ARRAY);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);
        glDisable(GL_ALPHA_TEST);
        glDisable(GL_CULL_FACE);
        glColor4f(1, 1, 1, 0.9f);
        glTexCoordPointer(2, GL_FLOAT, 0, uv);
        for (int f = 0; f < 6; f++) {
            glVertexPointer(3, GL_FLOAT, 0, P[f]);
            glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
        }
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
        glEnable(GL_ALPHA_TEST);
        glEnable(GL_CULL_FACE);
        glEnableClientState(GL_COLOR_ARRAY);
        glColor4f(1, 1, 1, 1);
    }

    // contorno do bloco mirado
    Alvo a = mirar();
    if (a.ok && !t->inventario && optContorno() && comHud) {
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

    diagMarca(27);
    if (comHud) desenharHud(t);
    diagMarca(28);
    tmedia(g_msH, qa);

    t->quadros++;
    double decorrido = agora() - t->inicio;
    if (decorrido >= 1.0) {
        t->fps = (int)(t->quadros / decorrido + 0.5);
        t->quadros = 0;
        t->inicio = agora();
    }
}

// ---- ligacao entre os menus e o jogo
#ifndef AWINDOW_FLAG_KEEP_SCREEN_ON
#define AWINDOW_FLAG_KEEP_SCREEN_ON 0x00000080
#endif
static android_app* g_app = 0;
static WInfo g_pendente;
static bool g_temPendente = false, g_pendenteNovo = false;

static void hookJogar(const WInfo& w, bool novo) { g_pendente = w; g_pendenteNovo = novo; g_temPendente = true; }
static void hookSair() { if (pronto) salvarMundo(caminhoSave); pronto = false; }
static void hookTeclado(bool mostrar) {
    if (!g_app || !g_app->activity) return;
    if (mostrar) ANativeActivity_showSoftInput(g_app->activity, ANATIVEACTIVITY_SHOW_SOFT_INPUT_FORCED);
    else ANativeActivity_hideSoftInput(g_app->activity, 0);
}

static Tela* g_telaCarga = 0;
static void telaCarga(float f) {   // fundo, texto e barra verde de progresso
    if (!g_telaCarga) return;
    if (f < 0) f = 0; if (f > 1) f = 1;
    uiComeco();
    fundo(0.016f);
    rect(0, 0, VW, VH, 0x90000000u);
    txtCentro(VW / 2, VH / 2 - 12, "Generating level...", C_WHITE);
    float bw = 100, bh = 4, bx = VW / 2 - bw / 2, by = VH / 2 + 2;
    rect(bx - 1, by - 1, bw + 2, bh + 2, 0xFF000000u);
    rect(bx, by, bw, bh, 0xFF505050u);
    rect(bx, by, bw * f, bh, 0xFF40E040u);
    uiFim();
    eglSwapBuffers(g_telaCarga->display, g_telaCarga->surface);
}

static void abrirMundo(Tela* t) {
    g_diagFn[0] = (unsigned long)&addFace; g_diagFn[1] = (unsigned long)&addCruz; g_diagFn[2] = (unsigned long)&textura;
    g_diagFn[3] = (unsigned long)&planta; g_diagFn[4] = (unsigned long)&construirChunk;
    g_diagAtivo = true; g_diagQuadros = 0; diagMarca(1);
    g_telaCarga = t;
    g_progresso = telaCarga;
    telaCarga(0.0f);

    const WInfo& w = g_pendente;
    caminhoMundo(w.id, caminhoSave, sizeof(caminhoSave));
    modoAtual = w.modo;
    memset(&mundo, 0, sizeof(mundo));
    survivalReiniciar();
    contLimpar();
    g_mProg = 0; g_mx = -1;
    for (int c = 0; c < CHUNKS; c++) for (int d = 0; d < CHUNKS; d++) { malha[c][d].clear(); malhaAgua[c][d].clear(); }
    folhasBonitas = (g_opt[2][2] == 2) ? 1 : 0;
    sel = 0;
    barra[0] = BLOCK_GRASS; barra[1] = BLOCK_DIRT; barra[2] = BLOCK_STONE; barra[3] = BLOCK_SAND; barra[4] = BLOCK_LOG;
    bool ok = !g_pendenteNovo && carregarMundo(caminhoSave);
    if (ok) telaCarga(0.7f);
    if (!ok) {
        memset(&mundo, 0, sizeof(mundo));
        gerarMundo(w.semente);
        nascer();
        vy = 0; yaw = 0; pitch = 0;
    }
    if (ok) luzTudo(); else luzLiberar();
    ceuTudo();
    diagMarca(2);
    construirTudo();
    diagMarca(3);
    vidaJog = 20.0f; fomeReiniciar(); yTopoQueda = pos[1];
    telaCarga(0.99f);
    receitasIniciar();
    diagMarca(4);
    mobsIniciar();
    g_dia = 0.22f;
    diagMarca(5);
    g_progresso = 0; g_telaCarga = 0;
    pronto = true;
    sujo = true;
    diagMarca(6);
    salvarMundo(caminhoSave);
    sujo = false;
    diagMarca(7);
    soltaDedos(t);
    t->fps = 0; t->quadros = 0; t->inicio = agora();
    U.scr = SC_GAME;
}

void android_main(android_app* app) {
    app_dummy();
    static Tela t;
    g_app = app;
    ANativeActivity_setWindowFlags(app->activity, AWINDOW_FLAG_KEEP_SCREEN_ON, 0);   // tela nunca apaga (ligado antes da janela aparecer)
    g_am = app->activity->assetManager;
    t.display = EGL_NO_DISPLAY; t.surface = EGL_NO_SURFACE; t.context = EGL_NO_CONTEXT;
    t.atlas = t.hud = 0; t.largura = t.altura = 1; t.quadros = t.fps = 0; t.inicio = 0;
    t.pausado = t.inventario = false;
    for (int i = 0; i < 10; i++) t.dedos[i].ativo = false;
    const char* dir = (app->activity && app->activity->internalDataPath) ? app->activity->internalDataPath : ".";
    uiIniciar(dir);
    if (readAsset("sounds.bin", g_somDados) && !g_somDados.empty()) { somAtualizaVolumes(); somIniciar(&g_somDados[0], g_somDados.size()); }
    HK.jogar = hookJogar; HK.sairParaTitulo = hookSair; HK.teclado = hookTeclado;
    app->userData = &t;
    app->onAppCmd = comando;
    app->onInputEvent = entrada;

    double ultimo = agora(), ultimoSave = ultimo;
    float distPasso = 0;
    for (;;) {
        int eventos;
        android_poll_source* fonte;
        while (ALooper_pollAll(t.display == EGL_NO_DISPLAY ? -1 : 0,
                               0, &eventos, (void**)&fonte) >= 0) {
            if (fonte) fonte->process(app, fonte);
            if (app->destroyRequested) { encerrar(&t); return; }
        }
        if (t.display == EGL_NO_DISPLAY) continue;

        double n = agora();
        float dt = (float)(n - ultimo);
        ultimo = n;
        if (dt > 0.05f) dt = 0.05f;
        if (dt < 0.0005f) dt = 0.0005f;

        if (g_temPendente) { g_temPendente = false; abrirMundo(&t); ultimo = agora(); continue; }
        musicaAtualizar(dt, (U.scr == SC_GAME || U.scr == SC_PAUSE) && pronto);

        if (U.scr == SC_GAME && pronto) {
            // protecao: valores invalidos (NaN) ou jogador fora do mundo deixam a tela so com ceu. Corrige na hora.
            if (!isfinite(pos[0] + pos[1] + pos[2] + vy + yaw + pitch + g_bobAmt + g_bobFase + g_fovAmt + g_jws + g_jwp) ||
                pos[1] < -4.0f || pos[1] > WORLD_H + 40.0f || pos[0] < 0 || pos[2] < 0 || pos[0] > WORLD_W || pos[2] > WORLD_D) {
                g_resgates++;
                bool ruim = !isfinite(pos[0] + pos[1] + pos[2]) || pos[1] < -4.0f || pos[1] > WORLD_H + 40.0f || pos[0] < 0 || pos[2] < 0 || pos[0] > WORLD_W || pos[2] > WORLD_D;
                if (!isfinite(yaw)) yaw = 0;
                if (!isfinite(pitch)) pitch = 0;
                if (!isfinite(vy)) vy = 0;
                g_bobAmt = g_bobFase = g_fovAmt = g_jws = g_jwp = 0;
                if (ruim) { nascer(); vy = 0; noChao = false; yTopoQueda = pos[1]; }
            }
            int ev = optAutoSave();
            if (sujo && ev > 0 && n - ultimoSave > ev) { salvarMundo(caminhoSave); ultimoSave = n; }
            if (!segurando(&t, P_CIMA) || t.inventario || vidaJog <= 0) g_correr = false;
            if (!t.inventario) {
                float jx = 0, jy = 0;
                if (segurando(&t, P_CIMA)) jy += 1;
                if (segurando(&t, P_BAIXO)) jy -= 1;
                if (segurando(&t, P_DIR)) jx += 1;
                if (segurando(&t, P_ESQ)) jx -= 1;
                if (jx != 0 && jy != 0) { jx *= 0.707f; jy *= 0.707f; }
                float px0 = pos[0], pz0 = pos[2];
                bool tinhaAgua = naAgua(0.4f);
                if (vidaJog <= 0) { jx = jy = 0; }   // morto: nao anda
                diagMarca(10);
                fisica(dt, jx, jy, vidaJog > 0 && segurando(&t, P_PULO));
                diagMarca(11);
                if (kbJx != 0 || kbJz != 0) {
                    moverEixo(0, kbJx * dt); moverEixo(2, kbJz * dt);
                    float ek = 1.0f - 8.0f * dt; if (ek < 0) ek = 0;
                    kbJx *= ek; kbJz *= ek;
                    if (fabsf(kbJx) < 0.05f) kbJx = 0;
                    if (fabsf(kbJz) < 0.05f) kbJz = 0;
                }
                bool temAgua = naAgua(0.4f);
                if (temAgua && !tinhaAgua) somTocar("random.splash", 0.5f, 1.0f, CAT_JOGADOR);
                if (noChao && !temAgua) {
                    distPasso += sqrtf((pos[0] - px0) * (pos[0] - px0) + (pos[2] - pz0) * (pos[2] - pz0));
                    if (distPasso > 1.7f) {
                        distPasso = 0;
                        unsigned char sob = bloco((int)floorf(pos[0]), (int)floorf(pos[1] - 0.2f), (int)floorf(pos[2]));
                        somBloco(sob, 0.35f, 0.9f + (rand() % 20) / 100.0f, CAT_JOGADOR);
                    }
                } else if (!noChao) distPasso = 0.8f;

                // segurar o dedo parado na tela = quebrar bloco (criativo: repete; sobrevivencia: quebra aos poucos)
                bool minerando = false;
                for (int i = 0; i < 10; i++) {
                    Dedo& d = t.dedos[i];
                    if (!d.ativo || d.papel != P_OLHAR) continue;
                    if (sobrevivencia()) {
                        if (!d.arrasta && n - d.t0 > 0.25) { minerando = true; d.quebrou = true; }   // arrastar o dedo = so gira a camera
                    } else if (!d.arrasta && n - d.t0 > 0.4 && n - d.ultimoAcao > 0.3) {
                        quebrar();
                        d.quebrou = true;
                        d.ultimoAcao = n;
                    }
                }
                if (sobrevivencia()) minerar(dt, minerando);
            } else g_mProg = 0;
            // queda: dano se cair de mais de 3 blocos
            if (modoAtual == 0 && vidaJog > 0) {
                if (naAgua(0.4f)) yTopoQueda = pos[1];
                else if (noChao) {
                    float q = yTopoQueda - pos[1];
                    if (q > 3.2f) {
                        float dm = floorf(q - 3.0f);
                        somTocar(dm >= 4 ? "damage.fallbig" : "damage.fallsmall", 0.8f, 1.0f, CAT_JOGADOR);
                        jogInv = 0;
                        jogadorDano(dm, pos[0], pos[2], false);
                    }
                    yTopoQueda = pos[1];
                } else if (pos[1] > yTopoQueda) yTopoQueda = pos[1];
            }
            diagMarca(12);
            mobsAtualizar(dt);
            diagMarca(13);
            dropsAtualizar(dt);
            fornAtualizar(dt);
            particulasAtualizar(dt);
            g_dia += dt / 1200.0f; if (g_dia >= 1.0f) g_dia -= 1.0f;
            diagMarca(14);
            if (g_suaveVal != (optSuave() ? 1 : 0)) { g_diagAtivo = true; g_diagQuadros = 0; construirTudo(); }   // Smooth Lighting foi ligado/desligado
            { float kfv = dt * 8.0f; if (kfv > 1) kfv = 1; g_fovAmt += ((g_correr ? 1.0f : 0.0f) - g_fovAmt) * kfv; }
            tmedia(g_msU, n);   // tudo que veio antes do desenho (fisica, criaturas, etc.)
            desenhar(&t, true);
            diagMarca(30);
            if (g_diagAtivo && ++g_diagQuadros >= 5) diagFim();
            { double qs = agora(); eglSwapBuffers(t.display, t.surface); tmedia(g_msS, qs); }
            if (optFps30()) {
                double gasto = agora() - n;
                if (gasto < 0.033) usleep((useconds_t)((0.033 - gasto) * 1e6));
            }
        } else {
            if (U.scr == SC_PAUSE && pronto) desenhar(&t, false);
            uiQuadro(dt);
            eglSwapBuffers(t.display, t.surface);
            usleep(8000);
        }
    }
}
