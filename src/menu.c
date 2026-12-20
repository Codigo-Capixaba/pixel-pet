/* Bandeja, menu e o que cada item faz.
   Incluído pelo main.c, no meio dele: usa os static de lá e não compila sozinho. */

/* ---------- bandeja e menu ---------- */

/* desligado: o ícone fica cinza e meio apagado (alpha do ícone é direto, não pré-multiplicado) */
static unsigned apagar(unsigned c) {
    unsigned r = c >> 16 & 255, g = c >> 8 & 255, b = c & 255, l = (r * 30 + g * 59 + b * 11) / 100;
    l = 0x50 + l * 0x70 / 255;
    return 0xA0000000u | l << 16 | l << 8 | l;
}

/* o parado do bicho b num s x s (BGRA, alpha direto): o HD se tem, senão o sprite de 16x16 */
static void icone_do_bicho(int b, unsigned *px, int s, int ligado) {
    int hd = hd_id_por_nome(BICHOS[b].nome);
    if (hd >= 0 && hd_desenhar_icone(hd, px, s, ligado)) return;
    int k = s / 16 > 0 ? s / 16 : 1, off = (s - 16 * k) / 2, antes = g_bicho_cor;
    g_bicho_cor = b;
    /* corpo sem as pontas dos braços: colunas 2..17 = 16x16 */
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 16; x++) {
            char c = BICHOS[b].pose[P_PARADO].q[0][y][x + 2];
            if (c == '.') continue;
            for (int j = 0; j < k; j++)
                for (int i = 0; i < k; i++) px[(off + y * k + j) * s + off + x * k + i] = ligado ? cor_pet(c) : apagar(cor_pet(c));
        }
    g_bicho_cor = antes;
}

static HICON criar_icone(void) {
    int s = GetSystemMetrics(SM_CXSMICON);
    BITMAPINFO bi = { 0 };
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = s;
    bi.bmiHeader.biHeight = -s;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    unsigned *px;
    HBITMAP cores = CreateDIBSection(NULL, &bi, DIB_RGB_COLORS, (void **)&px, NULL, 0);
    memset(px, 0, (size_t)s * s * 4);
    if (!(g_skin && skin_icone(g_skin, px, s, g_ligado))) icone_do_bicho(g_bicho, px, s, g_ligado);
    HBITMAP mascara = CreateBitmap(s, s, 1, 1, NULL);
    ICONINFO ii = { TRUE, 0, 0, mascara, cores };
    HICON ic = CreateIconIndirect(&ii);
    DeleteObject(cores);
    DeleteObject(mascara);
    return ic;
}

static void dica_da_bandeja(void) {
    if (g_ligado) lstrcpyW(g_nid.szTip, L"Pixel Pet");
    else if (!g_fila.n) lstrcpyW(g_nid.szTip, L"Pixel Pet (desligado)");
    else wsprintfW(g_nid.szTip, g_fila.n > 1 ? L"Pixel Pet (desligado): %d avisos guardados" : L"Pixel Pet (desligado): %d aviso guardado", g_fila.n);
}

static void adicionar_bandeja(void) {
    g_nid.cbSize = sizeof g_nid;
    g_nid.hWnd = g_wnd;
    g_nid.uID = 1;
    g_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    g_nid.uCallbackMessage = WM_BANDEJA;
    if (!g_nid.hIcon) g_nid.hIcon = criar_icone();
    dica_da_bandeja();
    Shell_NotifyIconW(NIM_ADD, &g_nid);
}

static void atualizar_icone(void) {
    if (g_extra) return; /* a bandeja é do principal */
    HICON antigo = g_nid.hIcon;
    g_nid.hIcon = criar_icone();
    dica_da_bandeja();
    Shell_NotifyIconW(NIM_MODIFY, &g_nid);
    if (antigo) DestroyIcon(antigo);
}

static int ritmo_do_bicho(void) { return g_skin ? skin_info(g_skin)->ritmo : BICHOS[g_bicho].ritmo; }

static void vestir(int i) {
    g_bicho = i;
    skin_ler_pct();
    criar_superficie_pet(); /* cada skin tem a sua altura */
    g_pet.cabeca_dx = (float)(BICHOS[g_bicho].cabeca * g_esc); /* onde a mão e a bola ficam no saque */
    salvar_config();
    pet_set_acao(&g_pet, BICHOS[i].acao); /* no meio da cesta (ou do raio) de outro bicho, recomeça */
    g_pet.ritmo = ritmo_do_bicho();
    pet_set_subida(&g_pet, BICHOS[i].subida); /* quem voa larga as tábuas; quem não voa, no ar, cai */
    atualizar_icone();
    render();
    ligar_rapido();
}

static void trocar_bicho(int i) {
    fechar_skin();
    g_skin_pasta[0] = 0;
    vestir(i);
}

/* as pastas de skins\ com um skin.ini que serve, lidas quando o menu abre */
DO_PET WCHAR g_skins[MAX_SKINS][64];

static int skins_listar(WCHAR nomes[][48]) {
    WCHAR busca[MAX_PATH];
    WIN32_FIND_DATAW d;
    int n = 0;
    wsprintfW(busca, L"%s\\skins\\*", g_dir_cfg);
    HANDLE f = FindFirstFileW(busca, &d);
    if (f != INVALID_HANDLE_VALUE) {
        do {
            if (!(d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || lstrlenW(d.cFileName) >= 64) continue;
            SkinAberta *s = skin_da_pasta(d.cFileName);
            if (!s) continue;
            lstrcpyW(g_skins[n], d.cFileName);
            lstrcpyW(nomes[n++], skin_info(s)->nome);
            skin_fechar(s);
        } while (n < MAX_SKINS && FindNextFileW(f, &d));
        FindClose(f);
    }
    return n;
}

static void trocar_skin(const WCHAR *pasta) {
    SkinAberta *s = skin_da_pasta(pasta);
    if (!s) return;
    fechar_skin();
    g_skin = s;
    lstrcpynW(g_skin_pasta, pasta, NQ(g_skin_pasta));
    vestir(0); /* a skin só muda o desenho; as brincadeiras são as do original */
}

static void mudar_tamanho_skin(int passo) {
    WCHAR v[8];
    int pct = g_skin_pct + passo;
    if (!g_skin || pct < SKIN_PCT_MIN || pct > SKIN_PCT_MAX) return;
    g_skin_pct = pct;
    wsprintfW(v, L"%d", pct);
    WritePrivateProfileStringW(L"skin_tamanho", g_skin_pasta, v, g_ini);
    criar_superficie_pet();
    render();
}

static void skins_pasta(void) {
    WCHAR dir[MAX_PATH];
    wsprintfW(dir, L"%s\\skins", g_dir_cfg);
    CreateDirectoryW(dir, NULL);
    ShellExecuteW(NULL, L"open", dir, NULL, NULL, SW_SHOWNORMAL);
}

static void mudar_tamanho(int t) {
    casa_fim(0);
    g_tamanho = t;
    salvar_config();
    criar_superficie();
    pet_soltar(&g_pet, &g_telas, 0, 0);
    if (g_wbola) bola_soltar(&g_bola, &g_telas, 0, 0);
    ligar_rapido();
}

/* cai do topo da tela, do lado do pet que tiver espaço */
static void soltar_bola_perto_do_pet(void) {
    POINT c = { (LONG)g_pet.x + g_pet.w / 2, (LONG)g_pet.y + g_pet.h / 2 };
    Ret m = tela_do_ponto(c);
    float x = g_pet.x + g_pet.w + g_bola.d;
    if (x + g_bola.d > m.r) x = g_pet.x - 2 * g_bola.d;
    g_bola.x = x;
    g_bola.y = (float)m.t;
    bola_soltar(&g_bola, &g_telas, 0, 0);
    render_bola();
}

static void mostrar_bola(int sim) {
    if (sim && !g_wbola) {
        g_wbola = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE,
                                  L"pixel-pet-bola", L"", WS_POPUP, 0, 0, 1, 1, NULL, NULL,
                                  GetModuleHandleW(NULL), NULL);
        if (!g_wbola) return;
        bola_init(&g_bola, BOLA_T * g_esc, 0, 0);
        criar_superficie_bola();
        soltar_bola_perto_do_pet();
        ShowWindow(g_wbola, SW_SHOWNOACTIVATE);
        ligar_rapido();
    } else if (!sim && g_wbola) {
        if (g_mouse.na_bola) g_mouse.ativo = 0;
        DestroyWindow(g_wbola);
        g_wbola = NULL;
        SelectObject(g_bola_dc, g_bola_orig);
        DeleteObject(g_bola_dib);
        g_bola_dib = NULL;
        g_bola_px = NULL;
    }
    g_pet.bola = g_wbola != NULL;
    pet_com_bola(&g_pet, &g_bola, &g_telas, rnd); /* desligou no meio da corrida: para */
    render();
}

/* cai no meio da tela onde está o mouse */
static void chamar_aqui(void) {
    POINT c;
    GetCursorPos(&c);
    Ret m = tela_do_ponto(c);
    g_pet.x = (float)((m.l + m.r - g_pet.w) / 2 + (g_extra + 1) / 2 * (g_extra & 1 ? -1 : 1) * g_pet.w);
    g_pet.y = (float)m.t;
    g_dormiu_manual = 0;
    pet_soltar(&g_pet, &g_telas, 0, 0);
    if (g_wbola) soltar_bola_perto_do_pet();
    ligar_rapido();
}

static void copiar_texto(const char *txt) {
    int n = MultiByteToWideChar(CP_UTF8, 0, txt, -1, NULL, 0);
    HGLOBAL mem = n > 0 ? GlobalAlloc(GMEM_MOVEABLE, (SIZE_T)n * sizeof(WCHAR)) : NULL;
    if (!mem) return;
    MultiByteToWideChar(CP_UTF8, 0, txt, -1, GlobalLock(mem), n);
    GlobalUnlock(mem);
    if (OpenClipboard(g_wnd)) {
        EmptyClipboard();
        if (!SetClipboardData(CF_UNICODETEXT, mem)) GlobalFree(mem);
        CloseClipboard();
    } else GlobalFree(mem);
}

static int ler_area_de_transferencia(char *out, int max) {
    int ok = 0;
    if (!OpenClipboard(g_wnd)) return 0;
    HANDLE h = GetClipboardData(CF_UNICODETEXT);
    const WCHAR *w = h ? GlobalLock(h) : NULL;
    if (w) {
        ok = WideCharToMultiByte(CP_UTF8, 0, w, -1, out, max, NULL, NULL) > 0; /* grande demais falha, e convite nunca é */
        GlobalUnlock(h);
    }
    CloseClipboard();
    return ok;
}

static void aviso_rede(const WCHAR *txt) {
    MessageBoxW(g_wnd, txt, L"Pets em dupla", MB_OK | MB_ICONWARNING | MB_TOPMOST);
}

static void rede_criar_convite(void) {
    unsigned char rnd[32];
    char url[320];
    RedeConvite c;
    if (BCryptGenRandom(NULL, rnd, sizeof rnd, BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0
        || !rede_convite_montar(g_relay, rnd, rnd + 16, url, sizeof url) || !rede_convite_ler(url, &c)) {
        aviso_rede(L"O endere\x00e7o do relay no config.ini ([rede] relay) \x00e9 inv\x00e1lido.");
        return;
    }
    rede_srv_parar();
    if (!rede_ligar(&c)) return;
    copiar_texto(url);
    MessageBoxW(g_wnd, L"Convite copiado. Ele \x00e9 a chave da sala: mande s\x00f3 pra quem vai entrar, e essa pessoa escolhe \x201c" L"Entrar com o convite copiado\x201d no menu.",
                L"Pets em dupla", MB_OK | MB_ICONINFORMATION | MB_TOPMOST);
}

/* o pet vira o servidor da sala: o convite já sai com o IP da rede local, sem config */
static void rede_criar_sala(void) {
    unsigned char rnd[32];
    char url[320], ip[16], relay[48];
    RedeConvite c;
    if (BCryptGenRandom(NULL, rnd, sizeof rnd, BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0
        || !rede_convite_montar("ws://127.0.0.1:1", rnd, rnd + 16, url, sizeof url) || !rede_convite_ler(url, &c)) return;
    rede_desligar();
    int porta = rede_srv_iniciar(c.sala, ip);
    if (!porta) {
        aviso_rede(L"N\x00e3o achei uma rede local (Wi-Fi ou cabo) neste PC.");
        return;
    }
    wsprintfA(relay, "ws://%s:%d", ip, porta);
    if (!rede_convite_montar(relay, rnd, rnd + 16, url, sizeof url) || !rede_convite_ler(url, &c) || !rede_ligar(&c)) {
        rede_srv_parar();
        return;
    }
    copiar_texto(url);
    MessageBoxW(g_wnd, L"Sala criada neste PC e convite copiado. Mande s\x00f3 pra quem est\x00e1 na mesma rede; a pessoa escolhe \x201c" L"Entrar com o convite copiado\x201d.\n\nSe o Windows perguntar sobre o firewall, permita na rede privada.",
                L"Pets em dupla", MB_OK | MB_ICONINFORMATION | MB_TOPMOST);
}

static void rede_entrar_com_convite(void) {
    char txt[420];
    RedeConvite c;
    if (!ler_area_de_transferencia(txt, sizeof txt) || !rede_convite_ler(txt, &c)) {
        aviso_rede(L"O texto copiado n\x00e3o \x00e9 um convite v\x00e1lido.");
        return;
    }
    /* o convite escolhe pra onde o pet conecta: quem vai usar confirma o endere\x00e7o */
    WCHAR host[256], pergunta[400];
    MultiByteToWideChar(CP_UTF8, 0, c.host, -1, host, 256);
    wsprintfW(pergunta, L"Conectar em %s?\n\nO seu IP fica vis\x00edvel pra esse servidor e pra quem estiver na sala.", host);
    if (MessageBoxW(g_wnd, pergunta, L"Pets em dupla", MB_YESNO | MB_ICONQUESTION | MB_TOPMOST) != IDYES) return;
    rede_srv_parar();
    rede_ligar(&c);
}

static void aplicar_acoes(void) {
    g_pet.andar = g_usar_andar;
    g_pet.escalar = g_usar_escalar;
    g_pet.dancar = g_usar_dancar;
    g_pet.plataformas = g_usar_plat;
    g_pet.volei = g_usar_volei;
    g_pet.arremessar = g_usar_arremesso;
    salvar_config();
}

/* sinal do Claude, sensores, bola e timers: no começo e ao Ligar */
static void acordar_tudo(void) {
    g_claude_ativo = -1;
    aplicar_sinal_claude();
    configurar_sensores();
    if (g_casa.estado == CASA_NADA) casa_agendar();
    if (g_usar_bola && !g_wbola) mostrar_bola(1);
    rotina_configurar();
    agente_configurar();
    clima_configurar();
    agendar_lento();
    ligar_rapido();
}

/* Desligar: some tudo (pet com o balão, bola, tábuas, cacos, cesta, raio, luta, Wakanda e martelo), param os timers e os sensores,
   o processo segue vivo só com o ícone cinza. As tábuas que você criou voltam no Ligar. */
static void desligar(void) {
    if (g_mouse.ativo) {
        g_mouse.ativo = 0;
        g_mouse.na_uplat = -1;
        ReleaseCapture();
    }
    mostrar_bola(0);
    cam_fechar_todas();
    ponte_fechar();
    casa_fim(0);
    rede_desligar(); /* sai da dupla: desligado, os timers da rede e do jogo não rodam */
    g_ligado = 0;
    salvar_config();
    pet_desligar(&g_pet);
    g_claude_ativo = 0;
    configurar_sensores();
    KillTimer(g_wnd, ID_RAPIDO);
    KillTimer(g_wnd, ID_LENTO);
    KillTimer(g_wnd, ID_CASA);
    KillTimer(g_wnd, ID_ROTINA);
    balao_guardar();
    UnregisterHotKey(g_wnd, AG_ATALHO);
    KillTimer(g_wnd, ID_CLIMA);
    g_rapido = 0;
    g_cacos = (Cacos){ 0 };
    render_cacos();
    render(); /* desligado: só esconde tábuas, cesta, raio e a luta */
    ShowWindow(g_wnd, SW_HIDE);
    atualizar_icone();
}

/* Ligar: volta de onde estava, caindo até o chão de agora; se nunca apareceu (abriu desligado),
   cai no meio da tela do mouse */
static void ligar(void) {
    g_ligado = 1;
    salvar_config();
    atualizar_telas();
    atualizar_janelas();
    g_dormiu_manual = 0;
    pet_ligar(&g_pet, &g_telas);
    if (!g_apareceu) chamar_aqui();
    g_apareceu = 1;
    render();
    ShowWindow(g_wnd, SW_SHOWNOACTIVATE);
    atualizar_icone();
    acordar_tudo();
}

/* Lutar agora (menu da bandeja, ou WM_COMMAND IDM_LUTAR na janela principal): a luta na hora, sem digitar
   e mesmo com "Raio ao digitar" desmarcado (a luta só vem por aqui: digitando é só o raio);
   no ar, ao pousar; dormindo, acorda; sem lugar, o
   raio. Ignorado desligado, com outro bicho ou com o raio ou a luta já em cena. */
static void lutar_agora(void) {
    if (!g_ligado || BICHOS[g_bicho].acao != ACAO_RAIO) return;
    int dormia = g_pet.est == E_DORMINDO;
    if (!pet_lutar_agora(&g_pet, &g_telas, rnd)) return;
    if (dormia) g_dormiu_manual = 0;
    render();
    ligar_rapido();
}

/* Chegada em Wakanda (menu da bandeja, ou WM_COMMAND IDM_WAKANDA na janela principal): como o Lutar agora, a
   cena na hora, sem digitar; no ar, ao pousar; dormindo, acorda; sem lugar nem pro recuo, o raio. Ignorado
   desligado, com outro bicho ou com o raio, a luta ou a Wakanda já em cena. */
static void wakanda_agora(void) {
    if (!g_ligado || BICHOS[g_bicho].acao != ACAO_RAIO) return;
    int dormia = g_pet.est == E_DORMINDO;
    if (!pet_wakanda_agora(&g_pet, &g_telas, rnd)) return;
    if (dormia) g_dormiu_manual = 0;
    render();
    ligar_rapido();
}

/* Cena do martelo (menu da bandeja, ou WM_COMMAND IDM_MARTELO na janela principal): como as outras duas, a cena
   na hora, sem digitar; no ar, ao pousar; dormindo, acorda; sem lugar nem pra ponta oposta do monitor, o raio.
   Ignorado desligado, com outro bicho ou com o raio ou qualquer cena já em andamento. */
static void martelo_agora(void) {
    if (!g_ligado || BICHOS[g_bicho].acao != ACAO_RAIO) return;
    int dormia = g_pet.est == E_DORMINDO;
    if (!pet_martelo_agora(&g_pet, &g_telas, rnd)) return;
    if (dormia) g_dormiu_manual = 0;
    render();
    ligar_rapido();
}

static void arroto_agora(void) {
    if (!g_ligado || BICHOS[g_bicho].acao != ACAO_ARROTO) return;
    int dormia = g_pet.est == E_DORMINDO;
    if (!pet_arroto_agora(&g_pet, &g_telas, rnd)) return;
    if (dormia) g_dormiu_manual = 0;
    render();
    ligar_rapido();
}

static void ini_extra(int s, WCHAR *out) { wsprintfW(out, L"%s\\config-%d.ini", g_dir_cfg, s); }

static int extra_marcado(int s) {
    WCHAR k[16];
    wsprintfW(k, L"extra%d", s);
    return GetPrivateProfileIntW(L"pet", k, 0, g_ini) != 0;
}

static void extra_marcar(int s, int v) {
    WCHAR k[16];
    wsprintfW(k, L"extra%d", s);
    WritePrivateProfileStringW(L"pet", k, v ? L"1" : L"0", g_ini);
}

static int extra_vivo(int s) { return g_fios[s].fio && WaitForSingleObject(g_fios[s].fio, 0) == WAIT_TIMEOUT; }

static void extra_mandar_parar(int s) {
    HWND h = g_fios[s].wnd;
    InterlockedExchange(&g_fios[s].parar, 1);
    if (h) PostMessageW(h, WM_CLOSE, 0, 0); /* fecha até com o menu dele aberto */
}

/* 0 = não fechou a tempo: fica como está, porque matar uma thread deixaria o processo quebrado */
static int extra_parar(int s) {
    MSG m;
    if (!g_fios[s].fio) return 1;
    extra_mandar_parar(s);
    for (ULONGLONG fim = GetTickCount64() + 3000; extra_vivo(s);) {
        if (GetTickCount64() > fim) return 0;
        MsgWaitForMultipleObjects(1, &g_fios[s].fio, FALSE, 100, QS_SENDMESSAGE);
        PeekMessageW(&m, NULL, 0, 0, PM_NOREMOVE | PM_QS_SENDMESSAGE); /* o Windows pode mandar mensagem daqui pra lá e esperar */
    }
    CloseHandle(g_fios[s].fio);
    g_fios[s].fio = NULL;
    return 1;
}

static DWORD WINAPI extra_vida(LPVOID s);

static void extra_abrir(int s) {
    if (!extra_parar(s)) return;
    g_fios[s].wnd = NULL;
    g_fios[s].parar = 0;
    g_fios[s].fio = CreateThread(NULL, 0, extra_vida, (LPVOID)(INT_PTR)s, 0, NULL);
}

/* v: 0 = desligado; 1 + i = o bicho i. O bicho do extra fica no config-N.ini dele */
static void extra_definir(int s, int v) {
    if (!extra_parar(s)) return;
    extra_marcar(s, v > 0);
    if (v <= 0) return;
    WCHAR ini[MAX_PATH], b[8];
    ini_extra(s, ini);
    wsprintfW(b, L"%d", v - 1);
    WritePrivateProfileStringW(L"pet", L"bicho", b, ini);
    WritePrivateProfileStringW(L"pet", L"skin", NULL, ini); /* senão a skin cobriria o bicho escolhido */
    extra_abrir(s);
}

/* um extra fechado pelo menu dele (Remover este pet) fica desligado também aqui */
static void extra_sincronizar(void) {
    for (int s = 1; s <= MAX_EXTRA; s++)
        if (extra_marcado(s) && !extra_vivo(s)) { extra_parar(s); extra_marcar(s, 0); }
}

/* o que cada item da janela faz; pt = onde o cursor estava quando ela abriu */
static void executar_comando(int id, POINT pt) {
    switch (id) {
    case IDM_LIGAR:
        if (g_ligado) desligar();
        else ligar();
        break;
    case IDM_DORMIR:
        if (g_pet.est == E_DORMINDO) { g_dormiu_manual = 0; pet_acordar(&g_pet); }
        else { g_dormiu_manual = 1; pet_dormir(&g_pet); }
        render();
        if (precisa_timer()) ligar_rapido();
        else { KillTimer(g_wnd, ID_RAPIDO); g_rapido = 0; agendar_lento(); }
        break;
    case IDM_SENTAR:
        g_dormiu_manual = 0;
        pet_sentar(&g_pet, !g_pet.sentar_fixo);
        render();
        if (precisa_timer()) ligar_rapido();
        break;
    case IDM_STANDBY:
        g_dormiu_manual = 0;
        pet_standby(&g_pet, !pet_em_standby(&g_pet), &g_telas, rnd);
        render();
        ligar_rapido(); /* saindo no ar, o timer rápido faz ele cair; ele se desliga sozinho */
        break;
    case IDM_ESCALAR_AGORA:
        if (!pet_ir_escalar(&g_pet, &g_telas)) break;
        g_dormiu_manual = 0;
        render();
        ligar_rapido();
        break;
    case IDM_CHAMAR: chamar_aqui(); break;
    case IDM_LUTAR: lutar_agora(); break;
    case IDM_WAKANDA: wakanda_agora(); break;
    case IDM_MARTELO: martelo_agora(); break;
    case IDM_ARROTO: arroto_agora(); break;
    case IDM_CRIAR_PLAT:
        /* pela bandeja o cursor está na barra de tarefas: colada no chão a tábua não serviria */
        if (tela_em(&g_telas, pt.x, pt.y) < 0) {
            pt.x = (LONG)g_pet.x + g_pet.w / 2;
            pt.y = (LONG)g_pet.y - g_pet.h;
        }
        plat_criar(&g_uplat, pt.x, pt.y, &g_pet, &g_telas);
        render();
        ligar_rapido();
        break;
    case IDM_TAM_MINI: mudar_tamanho(2); break;
    case IDM_TAM_P: mudar_tamanho(3); break;
    case IDM_TAM_M: mudar_tamanho(4); break;
    case IDM_TAM_G: mudar_tamanho(5); break;
    case IDM_CLAUDE:
        g_reagir_claude = !g_reagir_claude;
        salvar_config();
        g_claude_ativo = -1;
        aplicar_sinal_claude();
        break;
    case IDM_MUSICA:
        g_reagir_musica = !g_reagir_musica;
        salvar_config();
        configurar_sensores();
        break;
    case IDM_ARREMESSAR:
        g_usar_arremesso = !g_usar_arremesso;
        aplicar_acoes();
        configurar_sensores(); /* desligado no meio: ele termina o arremesso no próximo toque no chão */
        ligar_rapido();
        break;
    case IDM_BOLA:
    case IDM_VOLEI: {
        /* uma bola só: marcar a outra troca o tipo; marcar a que já está ligada desliga */
        int volei = id == IDM_VOLEI;
        g_usar_bola = !(g_usar_bola && g_usar_volei == volei);
        if (g_usar_bola) g_usar_volei = volei;
        g_pet.volei = g_usar_volei;
        salvar_config();
        mostrar_bola(g_usar_bola);
        render_bola();
        break;
    }
    case IDM_PLAT:
        g_usar_plat = !g_usar_plat;
        salvar_config();
        pet_set_plataformas(&g_pet, g_usar_plat); /* as tábuas somem; no voo da subida sozinho, ele desce */
        render();
        break;
    case IDM_ANDAR: g_usar_andar = !g_usar_andar; aplicar_acoes(); break;
    case IDM_ESCALAR: g_usar_escalar = !g_usar_escalar; aplicar_acoes(); break;
    case IDM_DANCAR: g_usar_dancar = !g_usar_dancar; aplicar_acoes(); break;
    case IDM_ROTINA:
        g_usar_rotina = !g_usar_rotina;
        salvar_config();
        rotina_configurar();
        if (!g_usar_rotina) rotina_aplicar(ROT_LIVRE);
        break;
    case IDM_DORMIR_SOZINHO: g_dormir_sozinho = !g_dormir_sozinho; aplicar_acoes(); break;
    case IDM_PONTE:
        if (g_ponte.wnd) ponte_fechar();
        else ponte_abrir();
        break;
    case IDM_LEMBRETES_EDITAR: lembretes_editar(); break;
    case IDM_VERSICULO_AGORA: versiculo_agora(); break;
    case IDM_VERSICULOS_EDITAR: versiculos_editar(); break;
    case IDM_CLIMA: clima_alternar_rodape(); break;
    case IDM_OLHAR_JANELA: casa_manual(); break;
    case IDM_INICIAR: inicio_windows_definir(!inicio_windows_ligado()); break;
    case IDM_JANELA:
        g_usar_janela = !g_usar_janela;
        salvar_config();
        g_casa.falhas = 0;
        if (!g_usar_janela) casa_fim(0);
        if (g_casa.estado == CASA_NADA) casa_agendar();
        break;
    case IDM_ATUALIZAR: aplicar_atualizacao(); break;
    case IDM_BUSCAR_ATUALIZACAO:
        if (atualizacao_buscar() < 0) g_aviso_pend = L"Build local n\x00e3o se atualiza";
        break;
    case IDM_REDE_SALA: rede_criar_sala(); break;
    case IDM_REDE_CRIAR: rede_criar_convite(); break;
    case IDM_REDE_ENTRAR: rede_entrar_com_convite(); break;
    case IDM_JOGO: jogo_alternar(); break;
    case IDM_SOLO: if (g_solo) { jogo_parar(); render(); } else solo_iniciar(); break;
    case IDM_REDE_SAIR: rede_desligar(); break;
    case IDM_AG_PERGUNTAR: agente_abrir(); break;
    case IDM_AG_LIGAR: agente_alternar(); break;
    case IDM_AG_EMAIL: agente_alternar_email(); break;
    case IDM_SKIN_MENOS: mudar_tamanho_skin(-10); break;
    case IDM_SKIN_MAIS: mudar_tamanho_skin(10); break;
    case IDM_FECHAR: DestroyWindow(g_wnd); break;
    case IDM_ADD_PET:
        for (int s = 1; s <= MAX_EXTRA; s++)
            if (!extra_vivo(s)) { extra_definir(s, 1); break; }
        break;
    case IDM_AVISO_TESTE: g_aviso_pend = L"Aviso de teste!"; break;
    case IDM_LEMBRETE_TESTE: {
        static WCHAR lembrete[1][64];
        g_aviso_pend = lembretes_hoje(lembrete, 1) > 0 ? lembrete[0] : L"Nenhum lembrete pra hoje";
        break;
    }
    default:
        if (id >= IDM_FORCAR0 && id < IDM_FORCAR0 + N_FORCAS) {
            if (g_ligado && pet_forcar(&g_pet, id - IDM_FORCAR0, &g_telas, rnd)) {
                render();
                if (precisa_timer()) ligar_rapido();
            }
        } else if (id > IDM_REM_PET0 && id <= IDM_REM_PET0 + MAX_EXTRA) extra_definir(id - IDM_REM_PET0, 0);
        else if (id >= IDM_SKIN0 && id < IDM_SKIN0 + MAX_SKINS) trocar_skin(g_skins[id - IDM_SKIN0]);
        else if (id == IDM_SKINS_PASTA) skins_pasta();
        else if (id >= IDM_BICHO0 && id < IDM_BICHO0 + N_BICHOS) trocar_bicho(id - IDM_BICHO0);
        else if (id >= IDM_CAM0 && id < IDM_CAM0 + N_CAMERAS) {
            if (g_cams[id - IDM_CAM0].wnd) cam_fechar(id - IDM_CAM0);
            else cam_abrir(id - IDM_CAM0);
        } else if (id >= IDM_AG_MOTOR0 && id < IDM_AG_MOTOR0 + N_AG_MOTOR) agente_trocar_motor((AgMotor)(id - IDM_AG_MOTOR0));
        else if (id >= IDM_AVISO0 && id < IDM_AVISO0 + N_AO) avisos_alternar(id - IDM_AVISO0);
        else if (id >= IDM_EXTRA0 && id < IDM_EXTRA0 + 32 * MAX_EXTRA) extra_definir((id - IDM_EXTRA0) / 32 + 1, (id - IDM_EXTRA0) % 32);
        break;
    }
}
