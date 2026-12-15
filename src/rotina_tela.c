/* Rotina do dia: a cama de noite e a tigela no almoço. São móveis por cima da pose do bicho (dormindo ou
   sentado), então valem pra todos, inclusive os de desenho HD. Incluído pelo main.c, antes do render. */

#define CAMA_W 26
#define CAMA_SOBE 6 /* quanto o bicho fica acima do chão, em pixels do sprite */
static const Cor PALETA_ROTINA[] = {
    { 'M', 0x8B5A2B }, { 'm', 0x5E3A1A }, /* madeira */
    { 'W', 0xFFFFFF }, { 'w', 0xD9DCE6 }, /* travesseiro, dobra do lençol e arroz */
    { 'Q', 0x5B7FD6 }, { 'q', 0x3A5BAE }, /* cobertor */
    { 'R', 0xC8453A }, { 'r', 0x8F2C24 }, { 'Y', 0xF5C26B }, /* tigela e ovo */
    { 'V', 0xC9CDD6 }, /* vapor */
};
static const char *const SPR_CABECEIRA[] = {
    "MM......................MM",
    "MM.MMMMMMMMMMMMMMMMMMMM.MM",
    "MMMMMMMMMMMMMMMMMMMMMMMMMM",
    "MMmmmmmmmmmmmmmmmmmmmmmmMM",
    "MMMMMMMMMMMMMMMMMMMMMMMMMM",
    "MMMMwwwwwwwwwwwwwwwwwwMMMM",
    "MMMwWWWWWWWWWWWWWWWWWWwMMM",
    "MMwWWWWWWWWWWWWWWWWWWWWwMM",
    "MMwWWWWWWWWWWWWWWWWWWWWwMM",
    "MMwWWWWWWWWWWWWWWWWWWWWwMM",
    "MMwWWWWWWWWWWWWWWWWWWWWwMM",
};
static const char *const SPR_COBERTOR[] = {
    "MMWWWWWWWWWWWWWWWWWWWWWWMM",
    "MMwwwwwwwwwwwwwwwwwwwwwwMM",
    "MMQQQQQQQQQQQQQQQQQQQQQQMM",
    "MMQQQQQQqQQQQQQqQQQQQQQQMM",
    "MMQQQQQQqQQQQQQqQQQQQQQQMM",
    "MMqqqqqqqqqqqqqqqqqqqqqqMM",
    "MMMMMMMMMMMMMMMMMMMMMMMMMM",
    "MMmmmmmmmmmmmmmmmmmmmmmmMM",
    "mm......................mm",
};
#define TIGELA_W 10
static const char *const SPR_TIGELA[][8] = {
    { "...V......", ".....V....", "..........", "..WWWWWW..", ".WWWYWWWW.", "RRRRRRRRRR", ".RRRRRRRR.", "..rrrrrr.." },
    { ".....V....", "...V......", "..........", "..WWWWWW..", ".WWWYWWWW.", "RRRRRRRRRR", ".RRRRRRRR.", "..rrrrrr.." },
};

static unsigned cor_rotina(char c) {
    for (int i = 0; i < NQ(PALETA_ROTINA); i++)
        if (PALETA_ROTINA[i].c == c) return 0xFF000000u | PALETA_ROTINA[i].rgb;
    return 0;
}

/* a cabeceira vai antes do bicho; o cobertor e a tigela, depois */
static SkPapel papel_da_pose(const Pet *p, int pose);

static int hd_tem(int pose) {
    if (g_skin) return skin_tem(g_skin, papel_da_pose(&g_pet, pose));
    return hd_nquadros(hd_id_por_nome(BICHOS[g_bicho].nome), pose, 0) > 0;
}

static void rotina_atras(const Pet *p) {
    if (!p->cama || hd_tem(HD_CAMA)) return;
    int h = NQ(SPR_CABECEIRA), pe = g_mt + g_pet.h - NQ(SPR_COBERTOR) * g_esc;
    desenhar_sprite(SPR_CABECEIRA, CAMA_W, h, g_ml + (SPR_W - CAMA_W) / 2 * g_esc, pe - h * g_esc, g_esc, 0, cor_rotina);
}

static void rotina_na_frente(const Pet *p) {
    int pe = g_mt + g_pet.h;
    if (p->cama ? hd_tem(HD_CAMA) : hd_tem(HD_ALMOCO)) return; /* o desenho dele já traz o móvel */
    if (p->cama)
        desenhar_sprite(SPR_COBERTOR, CAMA_W, NQ(SPR_COBERTOR), g_ml + (SPR_W - CAMA_W) / 2 * g_esc,
                        pe - NQ(SPR_COBERTOR) * g_esc, g_esc, 0, cor_rotina);
    else if (p->est == E_ALMOCO)
        desenhar_sprite(SPR_TIGELA[g_fase_z / 3 & 1], TIGELA_W, 8, g_ml + (SPR_W - TIGELA_W) / 2 * g_esc, pe - 8 * g_esc,
                        g_esc, 0, cor_rotina);
}

static void agendar_lento(void);

static void rotina_configurar(void) {
    if (g_usar_rotina && g_ligado) SetTimer(g_wnd, ID_ROTINA, 5000, NULL);
    else KillTimer(g_wnd, ID_ROTINA);
}

static void rotina_aplicar(Rotina r) {
    if (g_mouse.ativo || !pet_rotina(&g_pet, r, (int)((GetTickCount() - g_ult_mexida) / 1000), g_dormiu_manual)) return;
    render();
    agendar_lento();
    if (precisa_timer()) ligar_rapido();
    else parar_rapido_se_pode();
}

static void tick_rotina(void) {
    SYSTEMTIME st;
    GetLocalTime(&st);
    rotina_aplicar(rotina_do_horario(st.wHour, st.wMinute));
}
