/* Simulador do main.c de verdade (tests/sim_main.c), pros testes da luta com o Tór: o wndproc real com os
   três timers (33/100 ms, 3-8 s, 1 s), cliques, arrasto e menu, em tempo virtual, sobre um Windows falso
   (janelas, timers, entrada, monitores). O laço de mensagens do WinMain é simulado do mesmo jeito: acorda a
   cada timer ou evento, ou pelo timeout de 1 s, e chama a mesma vigiar_luta do main.c.
   A tela é a do relato: monitor 0..1920 e o segundo 1920..3840, área de trabalho até y 1032, bicho 9. */
#ifndef SIM_MAIN_H
#define SIM_MAIN_H

enum { SIM_CLIQUE, SIM_ARRASTO, SIM_MOUSE_AMPLO, SIM_DORMIR, SIM_N_ACOES };
/* falhas injetadas pra testar a rede de segurança: os três timers morrem; a janela principal fica
   visível mas sem conteúdo (o quadro do relato); a principal escondida; uma janela da classe da luta que
   o main não conhece; a g_wluta viva sem cena; o mesmo com a janela dos raios */
enum { SIM_F_TIMERS, SIM_F_APAGAR_DOMM, SIM_F_ESCONDER, SIM_F_JANELA_SOLTA, SIM_F_LUTA_SEM_CENA, SIM_F_TROVAO_SOLTO, SIM_F_TROVAO_SEM_CENA,
       /* Chegada em Wakanda: uma janela da classe dos atores que o main não conhece; o mesmo com a do feixe; o
          g_wwk[0] vivo sem cena */
       SIM_F_WAKANDA_SOLTA, SIM_F_FEIXE_SOLTO, SIM_F_WAKANDA_SEM_CENA,
       /* Cena do martelo: uma janela da classe dos atores dela que o main não conhece; o g_wmt[MTA_TANUS] vivo sem cena */
       SIM_F_MARTELO_SOLTA, SIM_F_MARTELO_SEM_CENA };

void   sim_montar(unsigned semente, int x, int musica, int quant); /* quant: timers no passo de 15,625 ms */
void   sim_fuzz(unsigned semente, double ms);  /* config e eventos aleatórios por ms, mais 30 s parado */
void   sim_rodar(double ms);
int    sim_rodar_ate_janela_luta(double lim);  /* 1 se a janela da luta apareceu */
int    sim_rodar_ate_fase(int fase, double lim); /* 1 se chegou na fase (LT_*) da luta */
void   sim_digitar(double ms);                 /* F24 a cada 250 ms, de agora até agora + ms */
void   sim_parar_digitacao(double depois);     /* tira as teclas agendadas depois de agora + depois */
void   sim_acao(int a);                        /* SIM_* em agora + 1 ms */
void   sim_falha(int f);                       /* SIM_F_* agora */
void   sim_sem_vigia(int sem);                 /* 1: o laço não chama a vigiar_luta (o código de antes) */
double sim_agora(void);
int    sim_em_luta(void);
int    sim_janelas_luta(void);                 /* janelas vivas da classe pixel-pet-luta */
int    sim_domm_desenhado(void);               /* principal visível, com pixel opaco no corpo do Domm */
int    sim_timers_vivos(void);                 /* o lento armado, e o rápido se o pet precisa dele */
int    sim_violacoes(void);
const char *sim_primeira(void);                /* a primeira violação, pra mensagem */
double sim_max_luta(void);                     /* a cena mais longa, em ms */
int    sim_lutas(void);                        /* cenas que começaram */
int    sim_disparos(void);                     /* vezes que a rede de segurança agiu */
int    sim_log_linhas(const char *trecho);     /* linhas do luta-trava.log com o trecho */

/* monitores do próximo sim_montar: n áreas de trabalho {l, t, r, b} e o dpi de cada (NULL = 96); n = 0
   volta pros do relato */
void   sim_config_telas(int n, const int (*work)[4], const int *dpi);
int    sim_janelas_trovao(void);               /* janelas vivas da classe pixel-pet-trovao */
int    sim_trovao_ret(int r[4]);               /* onde a última foi pra tela; devolve quantas vezes foi */
void   sim_medir_brilho(int sim);              /* copia os pixels dos raios e mede as trocas de brilho */
typedef struct {
    int desenhos, janelas;                     /* idas pra tela; janelas criadas */
    double menor_ms, maior_ms;                 /* intervalo entre dois desenhos seguidos da mesma janela */
    int grandes, grandes_por_s;                /* trocas grandes de brilho (WCAG 2.3.1): no total e no pior segundo */
    double delta_max;                          /* maior fração de uma janela de 352x256 que mudou 10% de luminância */
    int tinta, brancos_max;                    /* pixels com alpha entre 0 e 255; mais pixels brancos num desenho */
} SimTrovao;
void   sim_trovao_medidas(SimTrovao *m);
void   sim_recursos(int *gdi, int *user, int *janelas); /* objetos GDI e USER do processo, janelas falsas vivas */
void   sim_comando(int id);                    /* WM_COMMAND na janela principal */
int    sim_menu_lutar(void);                   /* abre o menu: -1 sem o Lutar agora, 0 habilitado, 1 cinza */
void   sim_menu(int id);                       /* escolhe o item id no menu, agora */
int    sim_id_lutar(void);
int    sim_id_arremessar(void);
int    sim_id_dormir(void);
int    sim_id_ligar(void);
void   sim_mudar_telas(void);                  /* WM_DISPLAYCHANGE, com os mesmos monitores */
void   sim_bicho(int b);                       /* troca de bicho pelo menu */
int    sim_fase_luta(void);                    /* LT_*, ou -1 fora da luta */
int    sim_travessia(void);
int    sim_estado(void);                       /* Estado do pet */
/* o Domm solto do arrasto: pega pelo meio, n passos de (dx, dy) a cada 16 ms, solta parado_ms depois */
void   sim_arrastar(int dx, int dy, int n, double parado_ms);
int    sim_fase_voo(void);                     /* VOO_*, ou -1 fora do voo */
void   sim_pos_domm(float *x, float *y, int *h); /* canto de cima do corpo e altura */
int    sim_raios(void);                        /* raios disparados desde o sim_montar */
int    sim_rotulo_disparar_raio(void);         /* abre o menu: o item da digitação diz "Disparar raio enquanto digito" */
int    sim_raio_visivel(void);
void   sim_tor(int r[4]);                      /* o quadro do Tór na tela */
int    sim_janela_luta_ret(int r[4]);          /* 1 se a janela da luta está visível */
int    sim_luta_fora_das_telas(void);          /* pixel opaco da luta fora das áreas de trabalho */
int    sim_trovao_abaixo_do_domm(void);
int    sim_trovao_estilo(void);                /* WS_EX_* da janela dos raios (0 = não existe) */
int    sim_trovao_estilo_ok(void);             /* layered, transparent, noactivate, toolwindow, topmost, sem appwindow */

/* Chegada em Wakanda */
int    sim_id_wakanda(void);
int    sim_menu_wakanda(void);                 /* abre o menu: -1 sem o item, 0 habilitado, 1 cinza */
int    sim_em_wakanda(void);
int    sim_fase_wakanda(void);                 /* WK_*, ou -1 fora da cena */
int    sim_wakanda_travessia(void);
int    sim_rodar_ate_fase_wakanda(int fase, double lim); /* 1 se chegou na fase (com t >= 1) */
int    sim_rodar_ate_janela_wakanda(double lim); /* 1 se alguma janela da cena apareceu */
int    sim_wakandas(void);                     /* cenas que começaram */
double sim_max_wakanda(void);                  /* a cena mais longa, em ms */
int    sim_janelas_wakanda(void);              /* janelas vivas da classe pixel-pet-wakanda (atores) */
int    sim_janelas_feixe(void);                /* janelas vivas da classe pixel-pet-feixe */
int    sim_atores_visiveis(void);
int    sim_feixe_ret(int r[4]);                /* 1 se o feixe está visível */
int    sim_ator_ret(int a, int r[4]);          /* WKA_*: 1 se a janela do ator está visível */
int    sim_wakanda_fora_das_telas(void);       /* pixel opaco dos atores ou do feixe fora das áreas de trabalho */
int    sim_wakanda_estilo_ok(int *n);          /* todas as janelas da cena com o estilo certo; n = quantas */
int    sim_atores_acima_do_feixe(void);
int    sim_domm_capa(void);                    /* o Domm está com a capa erguida */
void   sim_medir_cena(int sim);                /* compõe a tela inteira a cada mudança e mede as trocas de brilho */
void   sim_cena_medidas(SimTrovao *m);         /* desenhos = composições; tinta = pixels do feixe; brancos_max = brancos puros no feixe */
void   sim_fuzz_wakanda(unsigned semente, double ms); /* o sim_fuzz começando pela Chegada em Wakanda */

/* Cena do martelo */
int    sim_id_martelo(void);
int    sim_menu_martelo(void);                 /* abre o menu: -1 sem o item, 0 habilitado, 1 cinza */
int    sim_em_martelo(void);
int    sim_fase_martelo(void);                 /* MT_*, ou -1 fora da cena */
int    sim_martelo_travessia(void);
int    sim_martelo_lado(void);
int    sim_rodar_ate_fase_martelo(int fase, double lim); /* 1 se chegou na fase (com t >= 1) */
int    sim_martelos(void);                     /* cenas que começaram */
double sim_max_martelo(void);                  /* a cena mais longa, em ms */
int    sim_janelas_martelo(void);              /* janelas vivas da classe pixel-pet-martelo (atores) */
int    sim_martelo_visiveis(void);             /* janelas dos atores visíveis */
int    sim_martelo_ret(int a, int r[4]);       /* MTA_*: 1 se a janela do ator está visível */
int    sim_martelo_fora_das_telas(void);       /* pixel opaco dos atores ou do feixe fora das áreas de trabalho */
int    sim_martelo_estilo_ok(int *n);          /* todas as janelas dos atores com o estilo certo; n = quantas */
int    sim_martelo_ordem_ok(void);             /* visíveis de baixo pra cima: feixe, portal, Tór, Tanus, Capitão, martelo */
int    sim_martelo_balao(void);                /* o balão do Tór foi pintado no último quadro */
void   sim_fuzz_martelo(unsigned semente, double ms); /* o sim_fuzz começando pela Cena do martelo */
/* a tela composta agora (todas as janelas visíveis por cima do fundo transparente, de baixo pra cima na ordem z),
   na área l, t, w, h da tela: devolve w x h pixels 0xAARRGGBB (o chamador libera com free) */
unsigned *sim_quadro_rgba(int l, int t, int w, int h);


/* câmeras: a foto chega por sim_camera_foto (px = a cor dela inteira); meio = o pixel do centro do widget */
int      sim_id_camera(int k);
int      sim_cameras_pedidos(void);
int      sim_cameras_abertas(void);
void     sim_camera_foto(int k, int ok, unsigned px);
unsigned sim_camera_meio(int k);
int  sim_id_ponte(void);
int  sim_ponte(void);         /* 0 = fechada; 5 ou 3 = o modo */
int  sim_ponte_pedidos(void); /* PONTE_J_* pedidos desde a última leitura */
void sim_ponte_foto(int i, int ok);
void sim_ponte_rotas(int ok);
int  sim_id_mini(void), sim_id_sentar(void), sim_id_escalar(void), sim_id_standby(void);
int  sim_id_olhar(void), sim_id_janela(void); /* itens da janela de casa */
int  sim_casa(void);          /* 1 = a janela de casa está na tela */
int  sim_casa_abertura(void); /* das cortinas, 0..1000 */
int  sim_casa_camera(void);
int  sim_clima_pedidos(void), sim_noite(void);
void sim_clima_chave(void);
int  sim_id_aviso(int i);
void sim_aviso(int tipo, const char *txt);
int  sim_balao(void), sim_balao_tipo(void), sim_balao_junto(void); /* aberto; AV_*; colado no pet */
int  sim_resumo_email(void); /* liga o resumo, desliga e religa o aviso de e-mail; 0 = não voltou sozinho */
int  sim_vizinho_caca(int i); /* o pet i (1 a 3) me caça de perto: 1 = fugi */
int  sim_janela_completa(void); /* o botão direito abre a janela, com todos os comandos e sem item sobreposto */
int  sim_avisos_guardados(void); /* na fila */
const wchar_t *sim_dica(void); /* a do ícone da bandeja */
void sim_balao_clique(void);
void sim_reuniao(int em_s, const char *assunto); /* a agenda do Outlook com uma só, daqui a em_s */
void sim_lembretes(const char *txt); /* grava o lembretes.md (NULL = deixa como está) e relê já */
void sim_mexeu(void);         /* alguém usou o PC agora */

#endif
