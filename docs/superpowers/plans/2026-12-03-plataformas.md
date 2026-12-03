# Pet mais ativo + plataformas — plano de implementação

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** o pet decide agir em 80% das vezes e, como evento, sobe uma escada de plataformas
clicáveis que vão sumindo atrás dele.

**Architecture:** a escada vira dado puro dentro do `Pet` (`Escada`), com geração, pulo e ciclo em
`pet.c`, testados em `tests/test_pet.c`. O `main.c` só espelha a escada em até 6 janelas layered
(uma por plataforma), põe as plataformas vivas na frente da lista de superfícies do pet e trata o
clique, o menu e a config.

**Tech Stack:** C11, Win32 (user32, gdi32, dwmapi), `zig cc` via `build.ps1`.

**Spec:** [docs/superpowers/specs/2026-12-03-plataformas-design.md](../specs/2026-12-03-plataformas-design.md)

## Global Constraints

- Sem dependência nova; RAM ≤ 3 MB; CPU 0% com o pet parado (o timer rápido para quando nada se mexe).
- Lógica pura em `pet.c` sem Win32; `.\build.ps1 test` precisa passar ao fim de cada tarefa.
- Comentários curtos, só para regra não óbvia. Identificadores em português, como o resto do código.
- **Sem commit:** quem commita é o Mestre Antonio. Cada tarefa termina com testes verdes, não com commit.
- Máximo de 6 plataformas; escada só com 3 ou mais.

## Review Focus

1. **Plataforma clicada enquanto ele está no ar indo pra ela:** ele cai até a superfície de baixo
   e o evento termina, sem ficar preso no ar (teste na Tarefa 3).
2. **Pet perto do topo ou numa janela alta:** não cabem 3 degraus, nada aparece e ele faz outra
   coisa (teste na Tarefa 1).
3. **Claude começa a trabalhar no meio da escada:** tudo some e ele trabalha no chão, nunca na
   plataforma (teste na Tarefa 3).
4. **Esperando no topo, sentado:** o timer rápido não pode parar senão o evento nunca termina
   (teste na Tarefa 3: `pet_precisa_timer` é 1 com a escada ativa).
5. **Mudar o tamanho ou trocar a escala de DPI no meio:** o evento termina e nenhuma janela de
   plataforma fica órfã (verificação manual na Tarefa 4).

---

### Tarefa 1: Escada — dados, geração e superfície

**Files:**
- Modify: `src/pet.h` (tipos e protótipos), `src/pet.c`
- Test: `tests/test_pet.c`

**Interfaces:**
- Produces:
  ```c
  #define MAX_PLAT 6
  typedef struct {
      Ret r[MAX_PLAT];
      int viva[MAX_PLAT];
      int n;      /* quantas foram geradas */
      int atual;  /* índice onde ele está; -1 = chão */
      int ativa;  /* evento em andamento */
      int espera; /* ticks sentado no topo antes de tudo sumir */
  } Escada;
  /* novos campos em Pet: */
  int plataformas; /* ligada no menu */
  Escada escada;
  int escada_gerar(Escada *e, const Pet *p, const Telas *t, unsigned (*rnd)(void)); /* n, ou 0 se < 3 */
  int escada_vivas(const Escada *e, Ret *out); /* copia as vivas, na ordem; devolve quantas */
  ```
- Tamanho de cada plataforma: largura `2 * p->w`, altura `p->h / 4` (40×4 pixels de sprite).

- [ ] **Step 1: Testes que falham**
  - `test_escada_gerar_dentro_da_tela`: pet em `(900, 976)` (pés em 1040), `rnd_fixo(0)` e depois
    `rnd_fixo(7)`. Esperado: `3 <= n <= 6`; cada `r[i]` inteiro dentro de `AREA`; largura `160`,
    altura `16`; `r[0].t < 1040`; subida entre degraus (`r[i-1].t - r[i].t`) em `[96, 160]`
    (1,5–2,5 × 64); deslocamento do centro em x em `[80, 240]` (1–3 × 80), salvo quando encostou
    na borda; o lado alterna entre degraus seguidos quando nenhum encostou; `r[n-1].t >= 160`
    (2,5 alturas do topo); todas `viva`, `atual == -1`.
  - `test_escada_perto_da_borda_inverte`: pet em `x = 0`: nenhuma plataforma sai da tela.
  - `test_escada_nao_cabe`: pés em `y = 300` → `escada_gerar` devolve 0 e `n == 0`.
  - `test_superficie_com_plataformas`: `escada_vivas` com a 1 morta devolve as outras, na ordem;
    `superficie_abaixo(centro de r[0], 1040 - 200, vivas, k, &UMA) == r[0].t`.
- [ ] **Step 2:** `.\build.ps1 test` → falha de compilação (símbolos não existem).
- [ ] **Step 3: Implementar** os tipos, `escada_gerar` e `escada_vivas`. Degrau: subida
  `1,5h + rnd % (h + 1)`; deslocamento `w + rnd % (2w + 1)`; lado alternando a partir de um lado
  sorteado; sem espaço, inverte; sem espaço ainda, encosta na borda. A primeira tem o mesmo passo,
  medido a partir dos pés. Para em 6 ou quando o topo ficaria acima de `tela.t + 2,5h`. Tela = a do
  centro dos pés (`tela_em`, ou `tela_mais_proxima`).
- [ ] **Step 4:** `.\build.ps1 test` → `N/N checks ok`.

### Tarefa 2: Pulo até uma plataforma (`E_SALTO`)

**Files:** Modify `src/pet.h`, `src/pet.c` · Test `tests/test_pet.c`

**Interfaces:**
- Consumes: `Escada` (Tarefa 1).
- Produces:
  ```c
  /* Estado novo E_SALTO, no fim do enum (depois de E_CHUTANDO). */
  void pet_saltar_para(Pet *p, const Ret *alvo); /* vx, vy e E_SALTO */
  ```
- `E_SALTO` usa a física do `E_CAINDO`: mesmo trecho de código, com condição `est == E_CAINDO ||
  est == E_SALTO`. Ao pousar vai para `E_POUSO`, como hoje. Fora isso, `E_SALTO` é tratado como
  `E_CAINDO` em todo `if` que testa queda em `pet.c` (`pet_chamar_pra_bola`, `pet_dormir`,
  `pet_clique`, o "não decide no ar").

- [ ] **Step 1: Teste que falha** `test_salto_acerta_a_plataforma`: para subidas de 96 e 160,
  deslocamentos de -240, 80 e 240 e pés partindo do chão (1040): monta um `Ret` alvo, chama
  `pet_saltar_para` e simula `pet_tick` com `chao_y = superficie_abaixo(centro, pés, &alvo, 1, &UMA)`
  recalculado a cada tick, até 200 ticks. Esperado: `est == E_POUSO`, `pés == alvo.t` e o centro do
  pet dentro de `[alvo.l, alvo.r)`. Durante o voo, `vy < 0` em algum tick (subiu de verdade).
- [ ] **Step 2:** `.\build.ps1 test` → falha.
- [ ] **Step 3: Implementar `pet_saltar_para`.** Algoritmo, que os testes sozinhos não determinam:
  ```
  H = (pés - alvo.t) + p->h              /* pés 1 altura acima do topo do alvo */
  vy0 = menor v inteiro tal que a subida discreta (v + (v-G) + ... enquanto > 0) >= H
  N = ticks simulando y até descer e cruzar alvo.t (mesma ordem do pet_tick: vy += G; cap; y += vy)
  dx = centro do alvo - centro do pet
  vx0 = dx * (1 - ATRITO_AR) / (1 - ATRITO_AR^N)   /* soma geométrica do atrito do ar */
  ```
- [ ] **Step 4:** `.\build.ps1 test` → todos ok.

### Tarefa 3: Ciclo do evento + sorteio 80/20

**Files:** Modify `src/pet.h`, `src/pet.c` · Test `tests/test_pet.c` (inclusive ajuste dos testes antigos)

**Interfaces:**
- Consumes: Tarefas 1 e 2.
- Produces:
  ```c
  void pet_decidir(Pet *p, const Telas *t, unsigned (*rnd)(void)); /* ganha t */
  void escada_encerrar(Pet *p);                 /* todas somem, ativa = 0 */
  void pet_plataforma_clicada(Pet *p, int i);   /* some a i; se era a próxima, encerra */
  #define CHANCE_ESCALAR 80
  ```
- **Sorteio** (só a partir de `E_PARADO`/`E_SENTADO`): `r = rnd() % 10`; `r <= 7` ativo; `r == 8`
  senta; `r == 9` parado. Ativo: um segundo `rnd() % soma_dos_pesos` sobre a lista **nesta ordem**:
  bola 2 (se `p->bola`), andar 2, plataformas 1 (se `p->plataformas` e `!p->trabalhando`), dançar 1
  (se `p->musica`). Plataformas sorteadas mas `escada_gerar == 0` → anda. Com `rnd_fixo(0)` sai
  bola (com bola) ou andar (sem bola), o que mantém os testes antigos.
- **Ciclo:** ao sortear plataformas, gera a escada (`ativa = 1`, `atual = -1`) e agacha
  (`E_POUSO`, 3 ticks). No fim de um `E_POUSO` com a escada ativa:
  - pousou na plataforma `atual + 1` (pés `== r[atual+1].t` e centro dentro dela): `atual++` e a
    `atual - 2` morre (quando `>= 0`);
  - pousou em outro lugar: `escada_encerrar`;
  - ainda há próxima viva: `pet_saltar_para(r[atual + 1])`;
  - próxima morta (clicada): `escada_encerrar`;
  - no topo: `E_ACENO` (15 ticks), depois `E_SENTADO` com `espera = 30 + rnd % 21`, e quando zera,
    `escada_encerrar` (ele cai sozinho, pela regra do chão que sumiu).
  - O `E_POUSO` entre degraus dura 5 ticks (~0,5 s).
- `pet_chamar_pra_bola` não faz nada com `escada.ativa` (teste `test_bola_nao_tira_da_escada`).
- **Encerram o evento:** `pet_pegar`, `pet_set_trabalhando(p, 1)`, `pet_dormir` e
  `pet_plataforma_clicada` no próximo alvo ou na plataforma onde ele está (aí ele cai).
- `pet_precisa_timer` devolve 1 com `escada.ativa`.

- [ ] **Step 1: Testes que falham**
  - `test_sorteio_80_20`: `rnd_fixo(8)` → `E_SENTADO`; `rnd_fixo(9)` → `E_PARADO`; para `v` de 0 a 7
    (com `rnd_seq` dando `v` e depois 0), nunca parado nem sentado.
  - `test_sorteio_so_o_que_esta_disponivel`: sem bola, sem música e sem plataformas, toda decisão
    ativa sai `E_ANDANDO`; com música e a sequência que escolhe o peso de dançar, sai `E_OUVINDO`.
  - `test_escada_sobe_e_some_atras`: pet no chão, `plataformas = 1`, decisão que sorteia
    plataformas; rodar `pet_tick` com `chao_y` vindo das vivas (como no teste da Tarefa 2) até
    `atual == 2`. Esperado: `viva[0] == 0`, `viva[1] == 1`, `viva[2] == 1`.
  - `test_escada_topo_espera_e_some`: rodar até o fim. Esperado: passou por `E_ACENO` e
    `E_SENTADO`; depois `ativa == 0`, nenhuma viva, e o pet acaba em `E_POUSO`/`E_PARADO` no chão
    (pés em 1040).
  - `test_clique_no_alvo_em_voo`: em `E_SALTO` rumo à `i`, `pet_plataforma_clicada(i)` → ele pousa
    abaixo, `ativa == 0`, sem plataforma viva.
  - `test_escada_interrompida`: com a escada ativa, `pet_pegar`, `pet_set_trabalhando(1)` e
    `pet_dormir` (um caso por vez) → `ativa == 0` e nenhuma viva.
  - `test_escada_segura_o_timer`: escada ativa e `E_SENTADO` → `pet_precisa_timer == 1`.
  - `test_escalar_80`: andando contra a borda, `rnd` 79 → `E_ESCALANDO`; 80 → vira.
- [ ] **Step 2:** atualizar as chamadas existentes `pet_decidir(&p, rnd_seq)` para
  `pet_decidir(&p, &UMA, rnd_seq)`. Os testes que dependiam de `rnd_fixo(9)` dar dança passam a
  usar a sequência que sorteia dançar; `rnd_fixo(99)` de "não escalar" continua valendo.
- [ ] **Step 3:** `.\build.ps1 test` → falham só os testes novos.
- [ ] **Step 4:** implementar.
- [ ] **Step 5:** `.\build.ps1 test` → todos ok.

### Tarefa 4: Plataformas na tela (`main.c`, `sprites.h`)

**Files:** Modify `src/main.c`, `src/sprites.h`

**Interfaces:**
- Consumes: `Pet.escada`, `Pet.plataformas`, `escada_vivas`, `escada_encerrar`,
  `pet_plataforma_clicada`, `pet_decidir(&g_pet, &g_telas, rnd)`, `E_SALTO`.
- Produces: `SPR_PLAT` (`#define PLAT_SW 40`, `PLAT_SH 4`), linha 1 com brilho `L`, contorno `D` e
  miolo `O`.

- [ ] **Step 1: Sprite** `SPR_PLAT` em `sprites.h`.
- [ ] **Step 2: Janelas.** `static HWND g_wplat[MAX_PLAT]`, classe `"claude-pet-plat"` com o mesmo
  `wndproc`, estilos iguais aos da bola. Uma DIB compartilhada `PLAT_SW*g_esc × PLAT_SH*g_esc`,
  desenhada uma vez e refeita em `criar_superficie`. `sincronizar_plataformas()` cria, posiciona
  (`UpdateLayeredWindow`) ou destrói cada janela conforme `escada.ativa && viva[i]`. É chamada no
  fim de `tick_rapido`, de `tick_lento`, do clique e do menu.
- [ ] **Step 3: Chão.** `chao_atual()` monta um vetor local: primeiro as vivas (`escada_vivas`),
  depois `g_janelas` (`MAX_PLAT + MAX_JANELAS`). `chao_bola()` não muda.
- [ ] **Step 4: `E_SALTO` no main.** Em todo lugar do `main.c` que testa `E_CAINDO` (intervalo
  rápido, `passo_pet`, ritmo de `atualizar_janelas`), `E_SALTO` entra junto. No render: `SPR_PULO`
  com `vy < 0`, `SPR_CAINDO` descendo (e as versões `_FONE`).
- [ ] **Step 5: Clique.** `WM_LBUTTONDOWN` numa janela de plataforma → `pet_plataforma_clicada`,
  `sincronizar_plataformas()`, `ligar_rapido()`. Sem captura nem arrasto.
- [ ] **Step 6: Menu e config.** `IDM_PLAT` "Plataformas" logo depois de "Bola"; chave
  `plataformas` no `config.ini`, padrão 1; desligar → `escada_encerrar`. `mudar_tamanho` →
  `escada_encerrar` antes de recriar as superfícies. `g_pet.plataformas` é setado ao ler a config.
- [ ] **Step 7: Verificar.** `.\build.ps1 test` e `.\build.ps1` sem warning. Rodar o pet e
  conferir: escada aparece, ele sobe, a de duas atrás some, o clique derruba, o topo some, e
  "Plataformas" desligado para tudo. Mudar o tamanho no meio não deixa janela órfã
  (`Get-Process` e a tela). Working set ≤ 3 MB.

### Tarefa 5: Documentação e `variantes.png`

**Files:** Modify `README.md`, `DESIGN.md`, `docs/variantes.png`

- [ ] **Step 1:** README e DESIGN: o sorteio 80/20, as plataformas e o item do menu.
- [ ] **Step 2:** regerar `docs/variantes.png` a partir do `sprites.h`, no mesmo layout de hoje,
  com uma linha nova **"Plataforma"** (a tábua) depois de "Bola (rolando)". Script descartável no
  scratchpad, fora do repo.
- [ ] **Step 3:** conferir a imagem visualmente.
