# Standby (DVD) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** item de menu "Standby (DVD)" que faz o pet quicar pelo monitor na pose de parado, mudando a cor a cada batida na borda.

**Architecture:** estado `E_STANDBY` em `pet.c` (posição, velocidade e rebate, como o `E_VOANDO`); o `main.c` roda o timer de 30 fps, gira o matiz do quadro pronto (`g_px`) antes do `UpdateLayeredWindow` e desenha a pose de parado; item de botão em `config_tela.c` + `IDM_STANDBY` em `menu.c`.

**Tech Stack:** C11 (zig cc), Win32 GDI, testes em `tests/test_pet.c` (macro `CHECK`), `.\build.ps1 test` / `.\build.ps1 install`.

**Spec:** [docs/superpowers/specs/2026-12-17-standby-dvd-design.md](../specs/2026-12-17-standby-dvd-design.md)

## Global Constraints

- Velocidade constante de 2 pixels do sprite por tick de 30 fps (`px_de(p)` converte, como `VOO_VEL_DESCE`); direção inicial sorteada; rebate de 45° (|vx| = |vy|).
- Área = tela (`Telas.r[k]`) do centro do pet, `x` em `[l, r - w]`, `y` em `[t, b - h]`.
- Passo de matiz de 60° por batida (borda tocada = uma batida; duas bordas no mesmo tick = uma batida).
- Não persiste no `config.ini`; clique, arrasto, "Sair do standby", Dormir e Claude trabalhando encerram.
- Comentários curtos, só onde a regra não é óbvia (CLAUDE.md global). Sem dado de pessoa real em commit.

## Review Focus

- Pet maior que a área (tela pequena/tamanho G): não pode travar nem sair da tela; fica colado no canto.
- Soltar de um estado no ar (caindo, voando, saltando) ao ligar o standby: não vira standby no ar sem tratar a queda.
- Standby ligado com pet desligado (bandeja "Desligar"): não deve ligar.
- Trocar de bicho ou tamanho com o standby ativo: não deixa a flag e o estado desencontrados.
- Rede: pet de colega desenhado (`g_bicho_cor`) não herda o giro de matiz.

---

### Task 1: Lógica do standby no pet

**Files:**
- Modify: `src/pet.h` (enum `Estado`, struct `Pet`, protótipos, constantes)
- Modify: `src/pet.c` (`pet_tick`, `pet_30fps`, `livre_pro_menu`, `pet_clique`, `pet_pegar`, `pet_dormir`, `pet_set_trabalhando`, `pet_decidir`, `pet_precisa_timer`)
- Test: `tests/test_pet.c`

**Interfaces:**
- Produces: `E_STANDBY` (último do enum `Estado`); campos `Pet.standby_vx`, `Pet.standby_vy` (float, px de tela/tick), `Pet.standby_matiz` (int, graus 0–359, soma 60 por batida); `#define STANDBY_VEL 2`, `#define STANDBY_MATIZ_PASSO 60`;
  `void pet_standby(Pet *p, int ativo, const Telas *t, unsigned (*rnd)(void));` — liga/desliga; `int pet_em_standby(const Pet *p);`.

- [ ] **Step 1: Testes que falham**, em `tests/test_pet.c` perto de `test_sentar` (chamar de `main` junto dele): 
  - `test_standby_liga_e_quica`: `Pet p = novo(500, 400); pet_standby(&p, 1, &UMA, rnd_lcg);` → `CHECK(p.est == E_STANDBY && pet_em_standby(&p))`, `CHECK(fabsf(p.standby_vx) == fabsf(p.standby_vy))`; rodar 5000 `pet_tick(&p, 1040, &UMA, rnd_lcg)` e a cada tick `CHECK(p.x >= 0 && p.x + p.w <= 1920 && p.y >= 0 && p.y + p.h <= 1040)`; ao final `CHECK(p.standby_matiz != 0)`.
  - `test_standby_matiz_por_batida`: pet colado na borda direita indo pra direita → um tick: `standby_vx` inverte e `standby_matiz == 60`; sem tocar borda, o matiz não muda.
  - `test_standby_borda_dupla`: pet no canto indo pro canto → um tick soma 60 uma vez só, não 120.
  - `test_standby_sai`: `pet_clique`, `pet_pegar`, `pet_dormir`, `pet_set_trabalhando(&p, 1)` e `pet_standby(&p, 0, ...)` tiram de `E_STANDBY` e zeram `standby_matiz`.
  - `test_standby_pet_grande`: `pet_init(&p, 3000, 2000, ...)` com `UMA`, ligar e 100 ticks: sem travar nem NaN, `x`/`y` finitos e dentro da tela mais próxima.
  - `test_standby_nao_liga`: `p.desligado = 1` e `p.est = E_CAINDO` → `pet_standby(&p, 1, ...)` não muda o estado.
  - `test_standby_ignora_decisao`: 50× `pet_decidir` em standby não mudam `est`.

- [ ] **Step 2: Rodar e ver falhar:** `powershell -File build.ps1 test` → erro de compilação (símbolos não definidos).

- [ ] **Step 3: Implementar** os símbolos acima. Pontos que o teste não determina:
  `pet_standby(ativo=1)` só liga se `livre_pro_menu(p)` (e não `E_TRABALHANDO`): sorteia `standby_vx/vy` = ±`STANDBY_VEL * px_de(p)` com `rnd`, zera `standby_matiz`, `mudar(p, E_STANDBY, 0)`, `encaixar` na tela; `ativo=0` em `E_STANDBY` → `voltar_ao_normal`. `pet_tick`: ramo `E_STANDBY` logo após o do `E_VOANDO`, anda `x += vx; y += vy`, limita na tela de `tela_mais_proxima` do centro, inverte o eixo que tocou e soma `STANDBY_MATIZ_PASSO` (mod 360) uma vez por tick com batida. `pet_30fps` devolve 1 em standby; `pet_decidir` sai logo em standby; `pet_clique`/`pet_pegar`/`pet_dormir`/`pet_set_trabalhando` encerram o standby (`mudar` já zera o estado; zerar `standby_matiz` dentro de `mudar` quando `e != E_STANDBY`).

- [ ] **Step 4: Rodar e ver passar:** `powershell -File build.ps1 test` → todos os checks ok, sem falha nova.

- [ ] **Step 5: Commit** (`✨ feat(pet): estado de standby quicando pela tela`), só se o Mestre Antonio pedir.

---

### Task 2: Menu, desenho e giro de matiz

**Files:**
- Modify: `src/main.c` (enum `IDM_*`, `render` perto do `UpdateLayeredWindow` do pet, `intervalo_desejado` já cobre via `a_30fps`)
- Modify: `src/menu.c` (`case IDM_STANDBY`)
- Modify: `src/config_tela.c:246` (botão)
- Modify: `tests/sim_main.c:1490` (lista de itens da janela)

**Interfaces:**
- Consumes: `pet_standby`, `pet_em_standby`, `Pet.standby_matiz` (Task 1).
- Produces: `IDM_STANDBY` no enum de `main.c`; `static void girar_matiz(unsigned *px, int n, int graus)` em `main.c`.

- [ ] **Step 1: Teste que falha** em `tests/sim_main.c`: incluir `IDM_STANDBY` em `IDS[]` de `sim_janela_completa` e, em `tests/test_pet.c`, um teste de simulação (`sim_menu(sim_id_standby())`, usando o padrão de `sim_id_sentar`) que confirma `g_pet.est == E_STANDBY` e que um segundo `sim_menu` sai dele. Rodar `build.ps1 test` → falha (`IDM_STANDBY` não definido).

- [ ] **Step 2: Implementar** o botão em `config_tela.c` (rótulo `L"Standby (DVD)"` / `L"Sair do standby"` conforme `pet_em_standby(&g_pet)`, `cols` como o Sentar); `case IDM_STANDBY` em `menu.c` no molde do `IDM_SENTAR` (`g_dormiu_manual = 0`, alterna `pet_standby(&g_pet, !pet_em_standby(&g_pet), &g_telas, rnd)`, `render()`, `if (precisa_timer()) ligar_rapido()`).

- [ ] **Step 3: Desenho.** Em `render`, enquanto `p->est == E_STANDBY`, mapear para `P_PARADO` no `switch` das poses; antes do `UpdateLayeredWindow(g_wnd, ...)` aplicar `girar_matiz(g_px, g_ww * g_wh, p->standby_matiz)` só se `standby_matiz != 0` e `g_bicho_cor < 0`. `girar_matiz` usa a matriz linear de rotação de matiz 3×3 sobre B,G,R do pixel premultiplicado (vale premultiplicado porque é linear; clamp 0..alpha; alfa intacto; cinza fica cinza).

- [ ] **Step 4: Rodar:** `powershell -File build.ps1 test` → ok. Depois `powershell -File build.ps1 install` e conferir à mão: abre, item aparece, pet quica, cor muda a cada batida, clique sai e a cor volta ao normal.

- [ ] **Step 5: Commit** (`✨ feat(menu): standby tipo DVD com troca de cor na batida`), só se o Mestre Antonio pedir.

---

### Task 3: Docs

**Files:**
- Modify: `README.md` (lista de ações do menu), `DESIGN.md` (seção Comportamento, um parágrafo curto)

- [ ] **Step 1:** descrever o Standby no README (onde o Sentar é citado) e no DESIGN.md, sem repetir a spec; apontar pra spec.
- [ ] **Step 2:** `powershell -File build.ps1 test` → ainda ok.
- [ ] **Step 3: Commit** (`📝 docs(standby): README e DESIGN`), só se o Mestre Antonio pedir.

## Self-review

- Spec: menu (T2), quicar 45° nas 4 bordas (T1), giro de matiz por batida (T1 conta, T2 aplica), todos os bichos (T2 gira o quadro final), sem persistência (T1 não grava ini), saídas por clique/arrasto/Dormir/Claude (T1). Coberto.
- Tipos: `pet_standby(Pet*, int, const Telas*, rnd)`, `pet_em_standby`, `standby_matiz`, `IDM_STANDBY` iguais nas tarefas 1 e 2.
- Câmera/janela de casa: `E_STANDBY` não está em `livre_pro_menu` nem em `pet_precisa_timer`'s lista de repouso, então eventos sorteados não começam; conferir ao testar à mão.
