# Bichinhos novos — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 7 bichos novos (gato, sapo, fantasminha, pinguim, robozinho, gotinha, Chico) escolhidos no submenu "Bichinho", com todas as poses do original, com e sem fone.

**Architecture:** `tools/gerar_bichos.mjs` (Node, rodado à mão) descreve cada bicho uma vez e monta as poses com as mesmas regras que o original segue; escreve `src/bichos.h` (commitado) com os quadros e a tabela `BICHOS[]`, cujo índice 0 aponta para os `SPR_*` do original. `render()` escolhe os quadros pela tabela; o pet usa a paleta do bicho e o resto (tábua, bola, notinha, Z, estrela, balão) a `PALETA` global.

**Tech Stack:** C11 + Win32/GDI (`zig cc`), Node só para o gerador.

**Spec:** [docs/superpowers/specs/2026-12-04-bichinhos-design.md](../specs/2026-12-04-bichinhos-design.md)

## Global Constraints

- Quadros 20×16; o original (`sprites.h`) não muda.
- Letras reservadas para sobreposições globais: `P`, `p` (fone), `G`, `g` (notebook), `W` (branco). Paleta de bicho não define `P/p/G/g`.
- Build não depende de Node.

## Review Focus

- Pose sem quadro ou linha com tamanho ≠ 20 → teste `test_bichos` cobre todos os bichos e poses.
- Letra sem cor (sai preta/transparente) → mesmo teste.
- `config.ini` com `bicho` fora da faixa → original.
- Tábua/bola mudando de cor ao trocar de bicho → `cor()` global separado de `cor_pet()`.
- Ícone da bandeja desatualizado após troca.

---

### Task 1: Gerador e `src/bichos.h`

**Files:** Create `tools/gerar_bichos.mjs`, `src/bichos.h`; Test `tests/test_pet.c`.

**Produces (`bichos.h`, incluído depois de `sprites.h`):**
```c
enum { P_PARADO, P_ANDAR, P_SENTADO, P_DORMINDO, P_PEGO, P_CAINDO, P_POUSO, P_PULO,
       P_ACENO, P_TRABALHANDO, P_ESCALANDO, P_CHUTANDO, P_OUVINDO, N_POSES };
typedef struct { const char *const (*q)[SPR_H]; int n; } Pose;
typedef struct { const wchar_t *nome; const Cor *paleta; int ncores; Pose pose[N_POSES], fone[N_POSES]; } Bicho;
static const Bicho BICHOS[]; /* 0 = original */
#define N_BICHOS ...
```
Contagem de quadros igual ao original por pose (2,4,1,2,2,1,1,3,3,3,2,1,2).

- [ ] Teste `test_bichos`: para todo bicho e pose (com e sem fone) `n >= 1`, cada linha com `strlen == SPR_W`, e toda letra ≠ `.` existe na paleta do bicho ou na `PALETA`.
- [ ] Rodar `./build.ps1 test` → falha (sem `bichos.h`).
- [ ] Gerador: regras por pose (piscar, pés alternados ou onda, sentar, pego/caindo, amassar, aceno, notebook, costas, chute, fone) + validação; `node tools/gerar_bichos.mjs` escreve `src/bichos.h` e uma folha PNG de conferência fora do repo.
- [ ] `./build.ps1 test` verde.

### Task 2: Integração no `main.c`

**Files:** Modify `src/main.c` (`cor`, `desenhar_sprite`, `render`, `criar_icone`, config, menu), `README.md`, `DESIGN.md`.

- [ ] `cor_pet(c)`: paleta do bicho atual, depois `PALETA`. `desenhar_sprite` ganha parâmetro de qual lookup usar; pet e ícone usam `cor_pet`, o resto `cor`.
- [ ] `render()`: `QUADRO(P_xxx, i)` lendo `BICHOS[g_bicho].pose/fone`; `E_OUVINDO` usa `P_OUVINDO`.
- [ ] Config `bicho` (0..N_BICHOS-1, fora = 0); submenu "Bichinho" com IDs `IDM_BICHO0 + i` (base 200), item atual marcado; troca → salva, recria ícone (`NIM_MODIFY` + `DestroyIcon`), `render()`.
- [ ] `./build.ps1` sem warning; `./build.ps1 install`; conferir manualmente cada bicho andando, dormindo, pego, com fone e digitando.
