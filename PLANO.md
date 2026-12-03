# Pet do Claude — plano de implementação

> **Para agentes:** usar superpowers:executing-plans. Passos com `- [ ]`.

**Objetivo:** `.exe` nativo minúsculo com um bichinho em pixel art que anda pela tela, reage a clique
e pode ser arrastado e solto com queda por gravidade.

**Arquitetura:** lógica pura (estado, física, escolha de superfície) em `pet.c` sem Win32, testável
por um executável de teste de console; `main.c` só cuida de janela layered, timer, input e
enumeração de janelas; `sprites.h` guarda os quadros como strings de caracteres + paleta.

**Stack:** C11, Win32 (user32, gdi32, dwmapi), `zig cc` (instalado via winget `zig.zig`).

**Spec:** `C:\Users\antonio.vitor\tools\claude-pet\DESIGN.md`

## Restrições globais
- RAM alvo ≤ 3 MB de working set; CPU 0% parado/dormindo (timer parado).
- Sem dependências em runtime; um `.exe` GUI (`-Wl,--subsystem,windows`).
- Pasta: `C:\Users\antonio.vitor\tools\claude-pet\`, repo git pessoal (conta `T8ninho`).
- Commits: gitmoji + conventional (`✨ feat(pet): ...`), **sem** trailer `Co-Authored-By` (projeto
  fora da org Novo Seguros). `.gitignore` com `*.exe`, `zig-cache/`, `*.pdb`.
- Só monitor principal. Uma instância (mutex `Local\claude-pet`).

## Foco de revisão
1. Soltar o bicho fora da área útil (abaixo da barra de tarefas / fora da tela) → ele volta para
   dentro e pousa no chão, nunca some.
2. Soltar em cima de janela maximizada → topo da janela coincide com o topo da tela: pousar no chão
   em vez de ficar preso no topo.
3. A janela embaixo dele fecha/minimiza/move → na próxima checagem ele cai até a superfície seguinte.
4. DPI 125%/150% → bicho e coordenadas certos (processo DPI-aware).
5. Clique rápido (sem mover) ≠ arrasto: arrasto só após mover > 4 px.

---

### Tarefa 1: Toolchain e esqueleto
**Arquivos:** criar `build.ps1`, `src/main.c` (janela vazia).
- [ ] Instalar zig: `winget install -e --id zig.zig --accept-source-agreements --accept-package-agreements`.
- [ ] `build.ps1`: `zig cc -O2 -s -std=c11 src/main.c src/pet.c -o claude-pet.exe -luser32 -lgdi32 -ldwmapi -lshell32 -Wl,--subsystem,windows -target x86_64-windows-gnu`; e alvo `test` compilando `tests/test_pet.c src/pet.c` como console.
- [ ] Verificar: `.\build.ps1` gera `claude-pet.exe` < 200 KB.

### Tarefa 2: Lógica pura (`src/pet.h`, `src/pet.c`, `tests/test_pet.c`)
**Interfaces (produz):**
```c
typedef struct { int l, t, r, b; } Ret;
typedef enum { E_PARADO, E_ANDANDO, E_SENTADO, E_DORMINDO, E_PEGO, E_CAINDO, E_POUSO,
               E_PENSANDO, E_PULO, E_ACENO, E_TRABALHANDO } Estado;
typedef struct { float x, y, vy; int dir; Estado est; int quadro, ticks, tempo_estado; } Pet;
int  superficie_abaixo(int x_centro, int y_pes, const Ret *janelas, int n, Ret area); /* y do chão */
void pet_tick(Pet *p, int chao_y, Ret area, unsigned (*rnd)(void));
void pet_clique(Pet *p, unsigned (*rnd)(void));
void pet_pegar(Pet *p); void pet_soltar(Pet *p);
int  pet_precisa_timer(const Pet *p); /* 0 = pode parar o timer */
void pet_set_trabalhando(Pet *p, int ativo); /* sinal do Claude Code */
```
- [ ] Testes: `superficie_abaixo` escolhe o topo de janela mais alto abaixo dos pés; ignora janela
  cujo topo ≤ `area.t` (maximizada) e janela que não cobre `x_centro`; sem janela → `area.b`.
- [ ] Testes: `pet_soltar` → `E_CAINDO`; ticks com gravidade (0.8 px/tick², teto 18) até `chao_y`
  → `E_POUSO` e depois `E_PARADO`; `pet_soltar` com y fora da área → clamp para dentro.
- [ ] Testes: andar nunca sai de `[area.l, area.r - largura]`, inverte `dir` na borda;
  `E_DORMINDO` → `pet_precisa_timer == 0`.
- [ ] Implementar até `.\build.ps1 test` passar.

### Tarefa 3: Sprites (`src/sprites.h`)
- [ ] Bicho próprio 20×16 px (corpo laranja `#D97757`, olhos escuros), quadros: parado (2, piscada),
  andar (4), sentado, dormindo (2, com "z"), pego (2, pernas balançando), caindo, pouso (amassado),
  pulo (3), aceno (3), trabalhando no notebook (3, mãos digitando + tela piscando), e estrela "pensando" 7×7 com 6 quadros (`· ✢ ✳ ✶ ✻ ✽` em pixel).
- [ ] Formato: `const char *` por linha, um caractere por pixel indexando paleta (`.` = transparente).
- [ ] Escala ×4 na renderização; espelhar horizontalmente quando `dir < 0`.

### Tarefa 4: Janela, render e input (`src/main.c`)
- [ ] `SetProcessDpiAwarenessContext(PER_MONITOR_AWARE_V2)`; janela `WS_POPUP`, ex-style
  `WS_EX_LAYERED|WS_EX_TOOLWINDOW|WS_EX_TOPMOST|WS_EX_NOACTIVATE`; DIB 32-bit premultiplicado
  reaproveitado; `UpdateLayeredWindow` por quadro (alpha 0 fora do bicho = clique passa).
- [ ] Timer 100 ms ligado só quando `pet_precisa_timer`; parado: `SetTimer` lento (3–8 s aleatório)
  para decidir próxima ação; dormir após 5 min de `GetLastInputInfo` ocioso.
- [ ] Mouse: `WM_LBUTTONDOWN` + movimento > 4 px → `pet_pegar` com `SetCapture`, janela segue o
  cursor; `WM_LBUTTONUP` → `pet_soltar` ou, sem arrasto, `pet_clique`. Pensando mostra balão
  "Cerebrando…" desenhado no DIB (texto GDI).
- [ ] Superfícies: `EnumWindows` (visíveis, não minimizadas, não cloaked via `DWMWA_CLOAKED`,
  bounds via `DWMWA_EXTENDED_FRAME_BOUNDS`) só ao cair/pousar e a cada 2 s andando.
- [ ] Ícone na bandeja (`Shell_NotifyIcon`, ícone gerado do sprite) e botão direito no pet abrem o
  mesmo menu: Dormir/Acordar, Chamar aqui, Tamanho P/M/G (×3/×4/×5), Reagir ao Claude Code, Fechar.
  Config em `%LOCALAPPDATA%\claude-pet\config.ini`. Recriar o ícone em `TaskbarCreated`.
- [ ] Verificar manual: arrastar e soltar sobre VS Code (pousa na barra de título), sobre janela
  maximizada (vai pro chão), fora da tela (volta); clique sorteia animação; Gerenciador de Tarefas
  mostra ≤ 3 MB e 0% parado.

### Tarefa 4b: Sinal "Claude trabalhando"
- [ ] `hooks/claude-hook.js <start|stop>`: lê o JSON do stdin, pega `session_id`, cria/apaga
  `%LOCALAPPDATA%\claude-pet\ativo\<session_id>` (id saneado: só `[A-Za-z0-9_-]`). Nunca falha o hook.
- [ ] `main.c`: `FindFirstChangeNotification` na pasta + `MsgWaitForMultipleObjects` no loop; ao
  mudar, conta arquivos com mtime < 2 h → `pet_set_trabalhando`.
- [ ] Hooks no `~/.claude/settings.json` (UserPromptSubmit → start; Stop e SessionEnd → stop).
- [ ] Verificar: mandar um prompt numa sessão → ele digita; terminar → para.

### Tarefa 5: Repo no GitHub
- [ ] `README.md`: o que é, gif/print, como compilar (`build.ps1`), consumo medido; aviso de que é
  projeto de fã, não oficial da Anthropic.
- [ ] Confirmar com o Mestre Antonio nome e visibilidade antes de criar.
- [ ] `gh repo create T8ninho/<nome> --<visibilidade> --source . --push`.
