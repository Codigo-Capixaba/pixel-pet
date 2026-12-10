# Pixel Pet — desenho

## Intenção
Bichinho de desktop (gênero Desktop Goose, personagem próprio) em pixel art laranja inspirado no
mascote do Claude Code. Só diversão: anda pela tela e reage ao mouse. Requisito principal: **o mais
leve possível em RAM e CPU**.

## Comportamento
- **Sozinho:** em 80% das decisões age (anda, brinca com a bola, sobe plataformas, dança) e em 20%
  para ou senta; cochila após alguns minutos sem input no PC.
- **Plataformas (evento):** gera 3–6 tábuas em zigue-zague acima dele, cada uma uma janela layered
  própria (clique só pega na tábua). Só a próxima fica visível: ao pousar na `i`, surge a `i+1`
  e some a `i-2`. Pula de uma pra outra com arco calculado. No topo acena, senta e tudo some. Pegar, Claude trabalhando, dormir, mudar
  tamanho/tela ou desligar no menu encerram o evento. Spec:
  [docs/superpowers/specs/2026-12-03-plataformas-design.md](docs/superpowers/specs/2026-12-03-plataformas-design.md).
- **Plataformas do usuário:** "Criar plataforma" no menu; até 4 em slots fixos (`PlatUsuario`), a
  mais antiga é trocada. Mesma janela e sprite das tábuas da escada, mas arrastar move (com o pet junto
  se ele estiver em cima; acima de `PUXAO_RAPIDO` larguras do pet por tick, de lado ou pra baixo,
  ele fica e cai) e só o clique quebra. Em cima de uma (`pet_ver_tabua`, antes de cada tick e
  decisão) ele vira na ponta em vez de cair ou escalar, e a escada não é sorteada. Topo fica ao menos uma altura do pet abaixo do topo
  da tela. Somem ao mudar o tamanho. Spec:
  [docs/superpowers/specs/2026-12-04-plataforma-manual-design.md](docs/superpowers/specs/2026-12-04-plataforma-manual-design.md).
- **Tábua quebrando:** só no clique (dele ou da escada), a tábua vira 5 pedaços (`Cacos`, pool de 25),
  cada um uma janela layered com `WS_EX_TRANSPARENT` desenhada da DIB da tábua com deslocamento na
  origem. Física da bola com um quique baixo; pousou, espera 1 s e some em fade de 0,5 s. Timer a
  30 fps só enquanto houver pedaço. Spec:
  [docs/superpowers/specs/2026-12-04-tabua-quebrando-design.md](docs/superpowers/specs/2026-12-04-tabua-quebrando-design.md).
- **Superfícies:** anda no chão (topo da área de trabalho útil = acima da barra de tarefas) e em cima
  da borda superior de janelas visíveis.
- **Vôlei:** "Bola de futebol" e "Bola de vôlei" no menu, exclusivas (config `bola` + `volei`; a
  janela da bola é a mesma, muda o sprite `SPR_VOLEI`, estilo Mikasa com paleta própria `PALETA_VOLEI`:
  a `PALETA` global vira o ícone de 16 cores e não cabe mais nada). Com a de vôlei, ao alcançar a bola
  em vez de chutar: `E_SEGURANDO` (agacha e pega, a bola fica `BOLA_NA_MAO` e quem posiciona é o pet;
  depois sobe pra cima da cabeça), `E_LANCANDO` (solta com vy pra subir `LANCE_ALTURA` alturas e um
  pouco de vx), `E_APROXIMANDO` (corre pra baixo da bola prevendo a queda dela), `E_IMPULSO`
  (agacha `TEMPO_IMPULSO` ticks) e `E_SAQUE` (salto balístico com vx que leva até o ponto do golpe, o
  "viagem"; a pata alta encontra a bola e manda forte pra frente). Pousa e volta pra bola até cansar,
  como nos chutes. Do pegar ao pouso o pet roda a 30 fps junto com a bola (`pet_sacando`). Pegar o
  pet, Claude trabalhando, dormir ou trocar de bola no meio larga a bola onde estiver; em rede, pegar,
  lançar e golpear fazem deste pet o dono da bola. Poses: `PEGANDO`, `LEVANTANDO` e `SAQUE` em 6
  quadros (impulso, subindo, armando, golpe, braço descendo, pouso), pelas mesmas regras do gerador pra
  todos os bichos, inclusive o original. Quem tem andar de lado desenhado à mão saca de lado (o corpo da
  corrida inclinado por cisalhamento, com braço); os outros de frente, inclinando o corpo. O
  `Bicho.cabeca` diz onde fica a cabeça (de lado, na ponta), e é ali que a bola e a mão ficam no saque.
- **Clique:** sorteia uma animação — "pensando" (estrelinha `· ✢ ✳ ✶ ✻ ✽` girando sobre a cabeça,
  balão "Cerebrando…"), pulinho com piscada, aceno.
- **Arrastar:** animação "pego" balançando com o mouse; ao soltar, cai com gravidade a partir do
  ponto de soltura, pousa (amassa e quica) na janela ou chão que estiver embaixo.
- **Claude trabalhando:** enquanto alguma sessão do Claude Code estiver processando um pedido, ele
  senta e digita num mini notebook (tela piscando); quando todas terminam, fecha o notebook e volta
  ao normal. Clique e arrasto continuam valendo (ao pousar, volta a digitar).
- **Várias telas:** anda, cai e é arremessado por todos os monitores. Cada tela tem seu chão (área
  útil); com telas empilhadas ele atravessa pra de baixo; tela vizinha com chão mais alto ou vão
  sem monitor viram parede. Soltar fora de qualquer tela puxa pra mais próxima.
- **Botão direito / ícone na bandeja:** enquanto o pet roda, fica um ícone (o próprio bicho) na área de
  notificação. O menu tem: Dormir/Acordar, Chamar aqui (volta pro meio da tela), Criar plataforma, Tamanho
  (P/M/G), Bichinho, Reagir ao Claude Code (liga/desliga) e Fechar. Config salva em
  `%LOCALAPPDATA%\pixel-pet\config.ini`.
- **Bichinhos:** submenu "Bichinho" troca o personagem (original + gato, sapo, fantasminha,
  pinguim, robozinho, gotinha, Chico, Gemini, gatinho laranja); só o visual muda. Os novos saem de `tools/gerar_bichos.mjs`,
  que monta as 49 poses de cada um a partir de um desenho base com as mesmas regras do original
  (piscar, pés alternados ou onda, sentar, amassar, costas, fone, notebook); gato, sapo, pinguim
  e Chico têm andar de lado e escalada de costas desenhados à mão no próprio gerador. O gatinho
  laranja reaproveita o desenho do gato com outra paleta e listras de malhado (letra `T`), e fica no
  fim da lista porque o `config.ini` guarda o índice do bicho. O gerador escreve
  `src/bichos.h` (commitado; o build não roda Node). Cada bicho tem paleta própria; fone e notebook
  usam a `PALETA` global, por isso `P/p/G/g` são reservadas. Spec:
  [docs/superpowers/specs/2026-12-04-bichinhos-design.md](docs/superpowers/specs/2026-12-04-bichinhos-design.md).
- **Atualização automática (silenciosa):** o build grava a tag (`-Versao`, padrão `dev`); só exe
  com `vA.B.C` confere `releases/latest` numa thread (1 min após abrir, depois a cada 24 h). Versão
  maior → baixa `pixel-pet.exe.sha256` e o exe, exige `MZ` e hash igual, grava `pixel-pet.exe.new`.
  No tick lento, com o pet parado/sentado/dormindo e sem arrasto: renomeia o exe em uso pra `.old`
  (Windows deixa renomear, não sobrescrever), põe o novo no lugar, solta o mutex, abre o novo e
  fecha; falhou ao abrir → desfaz. O `.old` é apagado pela thread da próxima execução.
  Release sem `.sha256` nunca é instalada.
- Fora dos pixels do bicho, o clique passa para as janelas de trás.

## Abordagens consideradas
- **C nativo (Win32 + GDI, layered window)** — ~1–3 MB RAM. Exige instalar compilador (zig) uma vez.
  **Escolhida** pelo requisito de leveza.
- C# só com P/Invoke (.NET Framework) — ~10–15 MB RAM, sem instalar nada. Descartada: carrega o CLR.
- Electron/HTML — ~150 MB. Descartada.

## Decisões de implementação
- Um `main.c`, compilado com `zig cc` para um `.exe` GUI único, sem dependências.
- Sprites desenhados em código (matriz de pixels por quadro, paleta pequena), escalados ×3–4 em
  bitmap 32-bit com alpha e exibidos via `UpdateLayeredWindow` (per-pixel alpha → clique passa
  fora do bicho).
- CPU: timer de ~10 fps só com animação ativa; parado/dormindo o timer para (aguarda evento ou um
  timer lento para decidir a próxima ação). Janelas enumeradas só ao cair ou escolher caminho.
- Ocultar da barra de tarefas e do Alt+Tab (`WS_EX_TOOLWINDOW`), sempre no topo. Ícone da bandeja
  (`Shell_NotifyIcon`) gerado do sprite em runtime; o ícone do exe sai do mesmo sprite
  (`tools/gerar_icone.c` gera o `.ico` no build).
- Uma instância só (mutex nomeado).
- Sinal "Claude trabalhando", sem configuração: o Claude Code grava `status` (`busy`/`idle`), `pid`
  e `procStart` em `~/.claude/sessions/<pid>.json` (ou `$CLAUDE_CONFIG_DIR/sessions`). O pet vigia a
  pasta com `FindFirstChangeNotification` e conta sessões `busy` cujo processo existe com o mesmo
  horário de início (pid reciclado não passa). Parser puro em `sessao_claude_ler` (`pet.c`),
  testado. Formato não documentado: por isso o hook continua como segunda via.
- Hooks (Claude Code e Codex): chamam o próprio exe (`pixel-pet.exe --hook start|stop`, ~10 ms).
  `UserPromptSubmit` e `PreToolUse` criam/renovam `%LOCALAPPDATA%\pixel-pet\ativo\<session_id>`;
  `Stop` e `SessionEnd` apagam. Arquivo parado há mais de 15 min expira. O arquivo guarda o PID do
  `claude.exe`/`codex.exe` dono da sessão: se o processo morreu, o pet apaga o arquivo na hora. Se
  o registro de sessões do Claude existe pra esse PID, ele manda no hook (Esc não roda `Stop`).

## Fora de escopo
Som, vários bichos, integração com notificações (fora o sinal de trabalho do Claude Code),
iniciar com o Windows (fica para depois).
