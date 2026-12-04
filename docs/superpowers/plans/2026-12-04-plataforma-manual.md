# Plataforma criada pelo usuário — plano de implementação

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** item "Criar plataforma" no menu; a tábua nasce no mouse, arrasta pra mover (pet vai junto), clique quebra.

**Architecture:** lógica pura num `PlatUsuario` de slots fixos em `pet.c` (índice estável = HWND estável no `main.c`); o `main.c` reaproveita a classe de janela e o DIB das tábuas da escada e põe as do usuário na lista de superfícies logo depois da escada.

**Tech Stack:** C11, Win32/GDI, `zig cc` via `build.ps1`.

**Spec:** `docs/superpowers/specs/2026-12-04-plataforma-manual-design.md`

## Global Constraints

- Sem dependência nova; CPU 0% parado (plataforma parada não liga timer).
- Lógica pura em `pet.c`/`pet.h`, testada em `tests/test_pet.c` (`.\build.ps1 test`).
- Tamanho da tábua = o da escada: largura `2 * p->w`, altura `p->h / 4`.
- Máximo `MAX_PLAT_USUARIO 4`; a quinta ocupa o slot da mais antiga.
- Limite de arrasto: 4 px (mesmo do pet e da bola).

## Review Focus

- Topo da tábua na borda de cima da tela: `superficie_abaixo` descarta (regra da maximizada). Clamp: topo ≥ topo da tela + `p->h`.
- Tábua arrastada com o pet andando em cima: ele acompanha e não cai no meio do arrasto.
- Tábua quebrada com o pet em cima e timer rápido desligado: precisa `ligar_rapido()` pra ele cair na hora.
- Mudar o tamanho do pet com tábuas na tela: somem (senão ficam com o tamanho antigo).
- Clique em tábua da escada continua quebrando na hora (comportamento antigo intacto).

---

### Task 1: lógica pura das plataformas do usuário

**Files:**
- Modify: `src/pet.h` (tipos e protótipos após o bloco da `Escada`)
- Modify: `src/pet.c` (funções novas, perto de `escada_*`)
- Test: `tests/test_pet.c` (`test_plat_usuario`, chamado no `main` dos testes)

**Interfaces (Produces):**
```c
#define MAX_PLAT_USUARIO 4
typedef struct { Ret r[MAX_PLAT_USUARIO]; int viva[MAX_PLAT_USUARIO], idade[MAX_PLAT_USUARIO], relogio; } PlatUsuario;
int  plat_criar(PlatUsuario *u, int cx, int cy, const Pet *p, const Telas *t); /* devolve o slot usado */
void plat_remover(PlatUsuario *u, int i);
void plat_mover(PlatUsuario *u, int i, int l, int topo, const Telas *t, Pet *p); /* pet em cima vai junto */
int  plat_vivas(const PlatUsuario *u, Ret *out); /* copia as vivas; devolve quantas */
int  pet_em_cima(const Pet *p, const Ret *r);    /* fora do ar, pés no topo, centro dentro em x */
```

- [ ] **Step 1: testes que falham** — `test_plat_usuario` com `Pet p = novo(500, 976)` (80×64) e `UMA`:
  - `plat_criar(&u, 960, 500, &p, &UMA)` → `r = {880, 500, 1040, 516}` (centrada em x, topo em `cy`), `viva == 1`.
  - clamp: `cx = 5, cy = 0` → `r.l == 0` e `r.t == 64`; `cx = 1915, cy = 1040` → `r.r == 1920` e `r.b == 1040`.
  - 5 criações → só 4 vivas e a primeira (slot de menor `idade`) foi a substituída.
  - `plat_remover` zera `viva`; `plat_vivas` devolve só as vivas.
  - `superficie_abaixo` com `plat_vivas` como janelas: pet acima pousa no topo da tábua.
  - `pet_em_cima`: pés em `r.t` e centro dentro → 1; centro fora ou `E_CAINDO` → 0.
  - `plat_mover` com pet em cima desloca o pet do mesmo delta (pés continuam em `r.t`); sem pet em cima, pet não mexe; destino fora da tela é preso pelo mesmo clamp.
- [ ] **Step 2:** `.\build.ps1 test` → falha de compilação (símbolos inexistentes).
- [ ] **Step 3:** implementar. Clamp na tela de `tela_em(cx, cy)` (ou `tela_mais_proxima`): `l ∈ [m.l, m.r − pw]`, `t ∈ [m.t + p->h, m.b − ph]`. Slot: primeiro livre, senão o de menor `idade`; `idade = ++relogio`.
- [ ] **Step 4:** `.\build.ps1 test` → `N/N checks ok`.

### Task 2: janela, mouse e menu

**Files:**
- Modify: `src/main.c`, `README.md`, `DESIGN.md`

**Interfaces (Consumes):** tudo da Task 1.

- [ ] **Step 1:** estado `static PlatUsuario g_uplat; static HWND g_wuplat[MAX_PLAT_USUARIO];`. `indice_plat_usuario(HWND)`; `enum_janela` ignora essas janelas.
- [ ] **Step 2:** `chao_atual`: escada, depois `plat_vivas(&g_uplat, ...)`, depois janelas (`sup` dimensionado `MAX_PLAT + MAX_PLAT_USUARIO + MAX_JANELAS`). `chao_bola` não muda.
- [ ] **Step 3:** `sincronizar_plataformas` cria/destroi/posiciona `g_wuplat[i]` pelo `viva`, reaproveitando `g_plat_dc` e a classe `pixel-pet-plat`; mover = `SetWindowPos(..., SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE)`.
- [ ] **Step 4:** menu principal: `IDM_CRIAR_PLAT` "Criar plataforma" depois de "Chamar aqui"; posição = cursor no momento em que o menu abriu; chama `plat_criar`, `render()`.
- [ ] **Step 5:** mouse em tábua do usuário: `WM_LBUTTONDOWN` captura e guarda `off` (cursor − canto da tábua) e `na_uplat = i`; `WM_MOUSEMOVE` passou de 4 px → `plat_mover` + `render()`; `WM_LBUTTONUP` sem arrasto → `plat_remover`; os dois casos terminam com `render(); ligar_rapido();`. Tábua da escada segue quebrando no `WM_LBUTTONDOWN`.
- [ ] **Step 6:** `criar_superficie_plat` (troca de tamanho) zera `g_uplat`.
- [ ] **Step 7:** README (seção Menu e "O que ele faz") e DESIGN com o item novo.
- [ ] **Step 8:** `.\build.ps1 test` e `.\build.ps1 install`; conferir na mão: criar pelo menu do pet e pela bandeja, arrastar com e sem pet em cima, clique quebra e ele cai, 5ª substitui a 1ª, trocar tamanho limpa.
