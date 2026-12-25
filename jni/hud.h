static void desenharHud(Tela* t) {
    glDisable(GL_ALPHA_TEST);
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

    g_alfa = 1.0f;
    if (optBrilho() > 0) quad(0, 0, W, H, 1, 1, 1, optBrilho() * 0.25f);
    if (flashJog > 0 && modoAtual == 0) quad(0, 0, W, H, 0.85f, 0.05f, 0.05f, (flashJog / 0.45f) * 0.45f);
    if (msgMorte > 0 && vidaJog <= 0) {
        quad(0, 0, W, H, 0.5f, 0, 0, 0.55f);
        float es = H / 80.0f; const char* tm = "You died!";
        txtRawSombra(W / 2 - txtLarg(tm) * es / 2, H / 2 - 4 * es, tm, 0xFFFFFFFFu, es);
    }
    if (optSemHud() && !t->inventario) goto fim_hud;
    g_alfa = 0.25f + 0.75f * optOpac();

    if (!t->inventario) {
        // mira
        if (!optCirculo()) {
            if (!g_tp) {
                quad(W / 2 - 6, H / 2 - 1, 12, 2, 1, 1, 1, 0.8f);
                quad(W / 2 - 1, H / 2 - 6, 2, 12, 1, 1, 1, 0.8f);
            }
        } else if (g_mirAtivo && vidaJog > 0) {
            // circulo do MCPE: aparece onde o dedo toca e vai enchendo enquanto quebra
            float prog = 0;
            if (sobrevivencia()) prog = g_mProg;
            else { double dt0 = agora() - g_mirT0; prog = dt0 > 0.25 ? (float)((dt0 - 0.25) / 0.4) : 0; if (prog > 1) prog = 1; }
            float R = 0.1f * H, e = 0.012f * H + 1.0f;
            const int N = 40;
            float vo[(N + 1) * 4];
            for (int i = 0; i <= N; i++) {
                float an = i * 2 * PI / N;
                vo[i * 4 + 0] = g_mirPx + sinf(an) * (R + e);  vo[i * 4 + 1] = g_mirPy - cosf(an) * (R + e);
                vo[i * 4 + 2] = g_mirPx + sinf(an) * (R - e);  vo[i * 4 + 3] = g_mirPy - cosf(an) * (R - e);
            }
            desenhaV(GL_TRIANGLE_STRIP, vo, (N + 1) * 2, 1, 1, 1, 0.45f);
            int n2 = (int)(prog * N);
            if (n2 >= 1) {
                float va[(N + 1) * 4];
                for (int i = 0; i <= n2; i++) {
                    float an = i * 2 * PI / N;
                    va[i * 4 + 0] = g_mirPx + sinf(an) * (R + e * 1.8f);  va[i * 4 + 1] = g_mirPy - cosf(an) * (R + e * 1.8f);
                    va[i * 4 + 2] = g_mirPx + sinf(an) * (R - e * 1.8f);  va[i * 4 + 3] = g_mirPy - cosf(an) * (R - e * 1.8f);
                }
                desenhaV(GL_TRIANGLE_STRIP, va, (n2 + 1) * 2, 1, 1, 1, 1.0f);
            }
        }

        // coracoes e armadura
        float kh = 1.0f + (optHudTam() - 1.0f) * 0.5f;
        float hs = 0.046f * H * kh, ox = 0.015f * H, oy = 0.015f * H;
        if (optBarraTopo()) oy += rSlot(t, 0).h + 0.014f * H;   // coracoes ficam abaixo da barra
        if (modoAtual == 0) {
            float gs0 = g_mr, gs1 = g_mg, gs2 = g_mb;
            g_mr = g_mg = g_mb = 0.22f;                       // coracoes vazios (escuros)
            for (int i = 0; i < 10; i++)
                texQuad(t->hud, ox + i * hs, oy, hs, hs, 0, 0, 9.0f / 32, 9.0f / 16);
            g_mr = gs0; g_mg = gs1; g_mb = gs2;
            int vi = (int)ceilf(vidaJog);
            for (int i = 0; i < 10; i++) {
                if (vi >= 2 * i + 2) texQuad(t->hud, ox + i * hs, oy, hs, hs, 0, 0, 9.0f / 32, 9.0f / 16);
                else if (vi == 2 * i + 1) texQuad(t->hud, ox + i * hs, oy, hs / 2, hs, 0, 0, 4.5f / 32, 9.0f / 16);
            }
        }
        if (modoAtual == 0) {   // barra de fome, na linha de baixo dos coracoes
            float fy = oy + hs + 2, gs0 = g_mr, gs1 = g_mg, gs2 = g_mb;
            g_mr = g_mg = g_mb = 0.22f;
            for (int i = 0; i < 10; i++) texQuad(t->hud, ox + i * hs, fy, hs, hs, 18.0f / 32, 0, 27.0f / 32, 9.0f / 16);
            g_mr = gs0; g_mg = gs1; g_mb = gs2;
            int fi = (int)ceilf(fomeJog);
            for (int i = 0; i < 10; i++) {
                if (fi >= 2 * i + 2) texQuad(t->hud, ox + i * hs, fy, hs, hs, 18.0f / 32, 0, 27.0f / 32, 9.0f / 16);
                else if (fi == 2 * i + 1) texQuad(t->hud, ox + i * hs, fy, hs / 2, hs, 18.0f / 32, 0, 22.5f / 32, 9.0f / 16);
            }
        }
        {
            float esc = H / 160.0f * kh, ty = oy + (modoAtual == 0 ? 2 * hs + 5 : 0);
            char b[64];
            g_alfa = 1.0f;
            if (optMostraFps()) {
                snprintf(b, sizeof(b), "%d FPS", t->fps); txtRawSombra(ox, ty, b, 0xFFFFFFFFu, esc); ty += 10 * esc;
                snprintf(b, sizeof(b), "U%.0f T%.0f M%.0f O%.0f H%.0f S%.0f ms R%d E%x", g_msU, g_msT, g_msM, g_msO, g_msH, g_msS, g_resgates, g_glErr);
                txtRawSombra(ox, ty, b, 0xFFBBBBBBu, esc * 0.8f); ty += 8 * esc;
            }
            if (optMostraXYZ()) {
                snprintf(b, sizeof(b), "X:%.1f Y:%.1f Z:%.1f", pos[0], pos[1], pos[2]);
                txtRawSombra(ox, ty, b, 0xFFFFFFFFu, esc);
            }
            g_alfa = 0.25f + 0.75f * optOpac();
        }

        // setas (imagem original do Minecraft PE: touchgui.png)
        for (int p = P_CIMA; p <= P_PULO; p++) {
            Ret r = rBotao(t, p);
            bool press = segurando(t, p);
            if (g_gui.id) {
                static const float SX[5] = { 2, 54, 28, 80, 108 };   // cima, baixo, esq, dir, pulo
                static const float SY[5] = { 109, 109, 109, 109, 111 };
                static const float SW[5] = { 22, 22, 22, 22, 18 };
                g_mr = g_mg = g_mb = press ? 0.6f : 1.0f;
                sprite(g_gui, r.x, r.y, r.w, r.h, SX[p - P_CIMA], SY[p - P_CIMA], SW[p - P_CIMA], SW[p - P_CIMA]);
                g_mr = g_mg = g_mb = 1;
                continue;
            }
            quad(r.x, r.y, r.w, r.h, 0.55f, 0.55f, 0.55f, press ? 0.75f : 0.45f);
            moldura(r, 1, 0.8f, 0.8f, 0.8f, 0.55f);
            float cx = r.x + r.w / 2, cy = r.y + r.h / 2, q = r.w * 0.28f;
            float k = 0.12f;
            if (p == P_CIMA) triangulo(cx, cy - q, cx - q, cy + q, cx + q, cy + q, k, k, k, 0.85f);
            if (p == P_BAIXO) triangulo(cx, cy + q, cx - q, cy - q, cx + q, cy - q, k, k, k, 0.85f);
            if (p == P_ESQ) triangulo(cx - q, cy, cx + q, cy - q, cx + q, cy + q, k, k, k, 0.85f);
            if (p == P_DIR) triangulo(cx + q, cy, cx - q, cy - q, cx - q, cy + q, k, k, k, 0.85f);
            if (p == P_PULO) {
                float s = q * 0.6f;
                triangulo(cx, cy - s, cx - s, cy, cx + s, cy, k, k, k, 0.85f);
                triangulo(cx, cy + s, cx - s, cy, cx + s, cy, k, k, k, 0.85f);
            }
        }
        // pausa
        {
            Ret r = rBotao(t, P_PAUSA);
            if (g_gui.id) {
                g_mr = g_mg = g_mb = segurando(t, P_PAUSA) ? 0.6f : 1.0f;
                sprite(g_gui, r.x, r.y, r.w, r.h, 202, 66, 15, 15);
                g_mr = g_mg = g_mb = 1;
            } else {
            quad(r.x, r.y, r.w, r.h, 0.55f, 0.55f, 0.55f, 0.45f);
            moldura(r, 1, 0.8f, 0.8f, 0.8f, 0.55f);
            quad(r.x + r.w * 0.3f, r.y + r.h * 0.25f, r.w * 0.14f, r.h * 0.5f, 0.9f, 0.9f, 0.9f, 0.9f);
            quad(r.x + r.w * 0.56f, r.y + r.h * 0.25f, r.w * 0.14f, r.h * 0.5f, 0.9f, 0.9f, 0.9f, 0.9f);
            }
        }
        // barra de blocos
        {
            Ret r0 = rSlot(t, 0);
            float pitchS = r0.w;
            if (g_gui2.id) {
                sprite(g_gui2, r0.x, r0.y, pitchS * 6 * 122.0f / 120.0f, r0.h, 0, 0, 122, 22);
            } else {
                for (int i = 0; i < 6; i++) {
                    Ret r = rSlot(t, i);
                    quad(r.x, r.y, r.w, r.h, 0.05f, 0.05f, 0.05f, 0.6f);
                    moldura(r, 1, 0.45f, 0.45f, 0.45f, 0.9f);
                }
            }
            for (int i = 0; i < 6; i++) {
                Ret r = rSlot(t, i);
                if (i < 5) {
                    if (sobrevivencia()) iconeItem(t, g_inv[i].n > 0 ? g_inv[i].id : 0, g_inv[i].n, r, r.w * 0.14f, g_inv[i].dano);
                    else iconeBloco(t, barra[i], r, r.w * 0.14f);
                }
                else {
                    float d = r.w * 0.1f, cy = r.y + r.h / 2 - d / 2;
                    for (int j = 0; j < 3; j++) quad(r.x + r.w * 0.22f + j * r.w * 0.24f, cy, d, d, 0.9f, 0.9f, 0.9f, 1);
                }
            }
            Ret s = rSlot(t, sel);
            if (g_gui2.id) {
                float e = s.w * 0.1f;
                sprite(g_gui.id ? g_gui : g_gui2, s.x - e, s.y - e, s.w + 2 * e, s.h + 2 * e, 0, 22, 24, 24);
            } else moldura(s, 2, 1, 1, 1, 1);
        }
    } else if (g_aba == 2 && !contAberto()) {
        t->inventario = false;   // o bau/fornalha sumiu
    } else if (g_aba == 2) {
        quad(0, 0, W, H, 0, 0, 0, 0.6f);
        Ret p = rPainel(t);
        quad(p.x, p.y, p.w, p.h, 0.2f, 0.2f, 0.2f, 0.96f);
        moldura(p, 2, 0.6f, 0.6f, 0.6f, 1);
        Cont& c = g_cont[g_contSel];
        float ga = g_alfa; g_alfa = 1.0f;
        float es = H / 150.0f;
        txtRawSombra(p.x + 8, p.y + 8, c.tipo == 1 ? "Chest" : "Furnace", 0xFFFFFFFFu, es);
        txtRawSombra(p.x + 8, p.y + 8 + 10 * es, "Tap an item to move it", 0xFFBBBBBBu, es * 0.7f);
        float s = contCelula(t);
        if (c.tipo == 2) {   // chama e seta de progresso
            Ret a = rContSlot(t, 0), b = rContSlot(t, 1), o = rContSlot(t, 2);
            float fx = a.x + a.w * 0.25f, fy = a.y + a.h + 0.1f * s, fw = a.w * 0.5f, fh = b.y - fy - 0.1f * s;
            quad(fx, fy, fw, fh, 0.1f, 0.1f, 0.1f, 1);
            if (c.queima > 0 && c.queimaMax > 0) { float q = c.queima / c.queimaMax; quad(fx, fy + fh * (1 - q), fw, fh * q, 1.0f, 0.55f, 0.1f, 1); }
            float ax = a.x + a.w + 0.4f * s, aw = o.x - ax - 0.4f * s, ay = o.y + o.h / 2 - 0.15f * s, ah = 0.3f * s;
            quad(ax, ay, aw, ah, 0.1f, 0.1f, 0.1f, 1);
            if (c.prog > 0) quad(ax, ay, aw * c.prog / TEMPO_FUNDIR, ah, 0.95f, 0.85f, 0.35f, 1);
        }
        g_alfa = ga;
        for (int k = 0; k < contNSlots(); k++) {
            Ret r = rContSlot(t, k);
            if (g_gui2.id) sprite(g_gui2, r.x + 1, r.y + 1, r.w - 2, r.h - 2, 0, 0, 22, 22);
            else quad(r.x + 1, r.y + 1, r.w - 2, r.h - 2, 0.1f, 0.1f, 0.1f, 0.8f);
            iconeItem(t, c.s[k].n > 0 ? c.s[k].id : 0, c.s[k].n, r, r.w * 0.14f, c.s[k].dano);
        }
        for (int i = 0; i < NSLOT; i++) {
            Ret r = rContInv(t, i);
            if (g_gui2.id) sprite(g_gui2, r.x + 1, r.y + 1, r.w - 2, r.h - 2, 0, 0, 22, 22);
            else quad(r.x + 1, r.y + 1, r.w - 2, r.h - 2, 0.1f, 0.1f, 0.1f, 0.8f);
            iconeItem(t, g_inv[i].n > 0 ? g_inv[i].id : 0, g_inv[i].n, r, r.w * 0.14f, g_inv[i].dano);
            if (i == sel) {
                if (g_gui.id) { float e = r.w * 0.08f; sprite(g_gui, r.x - e, r.y - e, r.w + 2 * e, r.h + 2 * e, 0, 22, 24, 24); }
                else moldura(r, 2, 1, 1, 1, 1);
            } else if (i < 5) moldura(r, 1, 0.9f, 0.8f, 0.3f, 0.8f);
        }
        Ret f = rFechar(t);
        quad(f.x, f.y, f.w, f.h, 0.75f, 0.2f, 0.2f, 0.9f);
        float cx = f.x + f.w / 2, cy = f.y + f.h / 2, q = f.w * 0.25f;
        float v[8] = { cx - q, cy - q, cx + q, cy + q, cx + q, cy - q, cx - q, cy + q };
        linhas(v, 4, 1);
    } else {
        quad(0, 0, W, H, 0, 0, 0, 0.6f);
        Ret p = rPainel(t);
        quad(p.x, p.y, p.w, p.h, 0.2f, 0.2f, 0.2f, 0.96f);
        moldura(p, 2, 0.6f, 0.6f, 0.6f, 1);
        for (int i = 0; i < nInvItens() && !craftAberto(); i++) {
            Ret r = rInvItem(t, i);
            if (g_gui2.id) sprite(g_gui2, r.x + 1, r.y + 1, r.w - 2, r.h - 2, 0, 0, 22, 22);
            else quad(r.x + 1, r.y + 1, r.w - 2, r.h - 2, 0.1f, 0.1f, 0.1f, 0.8f);
            bool escolhido;
            if (sobrevivencia()) {
                iconeItem(t, g_inv[i].n > 0 ? g_inv[i].id : 0, g_inv[i].n, r, r.w * 0.14f, g_inv[i].dano);
                escolhido = (i == sel);
            } else {
                iconeBloco(t, INV[i], r, r.w * 0.16f);
                escolhido = (INV[i] == barra[sel]);
            }
            if (escolhido) {
                if (g_gui.id) { float e = r.w * 0.08f; sprite(g_gui, r.x - e, r.y - e, r.w + 2 * e, r.h + 2 * e, 0, 22, 24, 24); }
                else moldura(r, 2, 1, 1, 1, 1);
            } else if (sobrevivencia() && i < 5) moldura(r, 1, 0.9f, 0.8f, 0.3f, 0.8f);   // espacos da barra de blocos
        }
        if (barraNoInv()) {
            for (int i = 0; i < 5; i++) {
                Ret r = rBarraInv(t, i);
                if (g_gui2.id) sprite(g_gui2, r.x + 1, r.y + 1, r.w - 2, r.h - 2, 0, 0, 22, 22);
                else quad(r.x + 1, r.y + 1, r.w - 2, r.h - 2, 0.1f, 0.1f, 0.1f, 0.8f);
                iconeBloco(t, barra[i], r, r.w * 0.16f);
                if (i == sel) {
                    if (g_gui.id) { float e = r.w * 0.08f; sprite(g_gui, r.x - e, r.y - e, r.w + 2 * e, r.h + 2 * e, 0, 22, 24, 24); }
                    else moldura(r, 2, 1, 1, 1, 1);
                }
            }
        }
        if (sobrevivencia() && !craftAberto()) {
            float ga = g_alfa; g_alfa = 1.0f;
            float es = H / 150.0f; Ret p2 = rPainel(t);
            txtRawSombra(p2.x + 8, p2.y + 8, "Inventory", 0xFFFFFFFFu, es);
            txtRawSombra(p2.x + 8, p2.y + 8 + 10 * es, "Tap an item to swap with the selected slot", 0xFFBBBBBBu, es * 0.7f);
            g_alfa = ga;
        }
        if (sobrevivencia()) {
            float ga = g_alfa; g_alfa = 1.0f;
            Ret ab = rAba(t);
            quad(ab.x, ab.y, ab.w, ab.h, 0.3f, 0.35f, 0.6f, 1);
            moldura(ab, 1, 0.8f, 0.8f, 0.9f, 1);
            float es = H / 170.0f; const char* tx = craftAberto() ? "Items" : "Craft";
            txtRawSombra(ab.x + (ab.w - txtLarg(tx) * es) / 2, ab.y + (ab.h - 8 * es) / 2, tx, 0xFFFFFFFFu, es);
            if (craftAberto()) {
                bool mp = mesaPerto();
                Ret p2 = rPainel(t);
                float es2 = H / 150.0f;
                txtRawSombra(p2.x + 8, p2.y + 8, mp ? "Crafting Table" : "Crafting", 0xFFFFFFFFu, es2);
                txtRawSombra(p2.x + 8, p2.y + 8 + 10 * es2, mp ? "Tap a recipe to craft" : "Stand near a Crafting Table for tools", 0xFFBBBBBBu, es2 * 0.7f);
                float et = H / 190.0f;
                for (int i = 0; i < NVIS && g_scroll + i < g_nRec; i++) {
                    const Receita& rc = REC[g_scroll + i];
                    Ret r = rReceita(t, i);
                    bool ok = podeFabricar(rc, mp);
                    if (ok) quad(r.x, r.y, r.w, r.h, 0.18f, 0.38f, 0.18f, 1);
                    else quad(r.x, r.y, r.w, r.h, 0.12f, 0.12f, 0.12f, 1);
                    moldura(r, 1, ok ? 0.5f : 0.3f, ok ? 0.8f : 0.3f, ok ? 0.5f : 0.3f, 1);
                    Ret ic = { r.x + 2, r.y + 1, r.h - 2, r.h - 2 };
                    iconeItem(t, rc.res, rc.n, ic, ic.w * 0.1f);
                    float tx0 = ic.x + ic.w + 5;
                    txtRawSombra(tx0, r.y + r.h * 0.18f, nomeItem(rc.res), ok ? 0xFFFFFFFFu : 0xFF909090u, et);
                    if (rc.mesa && !mp) txtRawSombra(tx0, r.y + r.h * 0.58f, "Needs Crafting Table", 0xFF6060FFu, et * 0.7f);
                    int ni = 0; for (int k = 0; k < 3; k++) if (rc.ing[k][0]) ni++;
                    int q = 0;
                    for (int k = 0; k < 3; k++) {
                        if (!rc.ing[k][0]) continue;
                        float s = r.h - 4;
                        Ret ir = { r.x + r.w - (ni - q) * s - 2, r.y + 2, s, s };
                        iconeItem(t, rc.ing[k][0], rc.ing[k][1], ir, s * 0.08f);
                        q++;
                    }
                }
                for (int b = 0; b < 2; b++) {   // setas de rolar a lista
                    Ret r = rRolar(t, b == 1);
                    bool pode = b == 0 ? g_scroll > 0 : g_scroll < g_nRec - NVIS;
                    quad(r.x, r.y, r.w, r.h, 0.25f, 0.25f, 0.3f, pode ? 1.0f : 0.4f);
                    moldura(r, 1, 0.7f, 0.7f, 0.8f, pode ? 1.0f : 0.4f);
                    float cx = r.x + r.w / 2, cy = r.y + r.h / 2, q2 = r.w * 0.28f;
                    if (b == 0) triangulo(cx - q2, cy + q2, cx + q2, cy + q2, cx, cy - q2, 1, 1, 1, pode ? 1.0f : 0.4f);
                    else triangulo(cx - q2, cy - q2, cx + q2, cy - q2, cx, cy + q2, 1, 1, 1, pode ? 1.0f : 0.4f);
                }
            }
            g_alfa = ga;
        }
        Ret f = rFechar(t);
        quad(f.x, f.y, f.w, f.h, 0.75f, 0.2f, 0.2f, 0.9f);
        float cx = f.x + f.w / 2, cy = f.y + f.h / 2, q = f.w * 0.25f;
        float v[8] = { cx - q, cy - q, cx + q, cy + q, cx + q, cy - q, cx - q, cy + q };
        linhas(v, 4, 1);
    }

    if (t->pausado) {
        quad(0, 0, W, H, 0, 0, 0, 0.55f);
        float q = 0.1f * H;
        triangulo(W / 2 - q * 0.7f, H / 2 - q, W / 2 - q * 0.7f, H / 2 + q, W / 2 + q, H / 2, 1, 1, 1, 0.9f);
    }

fim_hud:
    g_alfa = 1.0f;
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glDisable(GL_BLEND);
}
