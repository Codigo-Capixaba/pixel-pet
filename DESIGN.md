# Pet do Claude — desenho

## Intenção
Bichinho de desktop (gênero Desktop Goose, personagem próprio) em pixel art laranja inspirado no
mascote do Claude Code. Só diversão: anda pela tela e reage ao mouse. Requisito principal: **o mais
leve possível em RAM e CPU**.

## Comportamento
- **Sozinho:** anda pra um lado e pro outro, para, senta; cochila após alguns minutos sem input no PC.
- **Superfícies:** anda no chão (topo da área de trabalho útil = acima da barra de tarefas) e em cima
  da borda superior de janelas visíveis.
- **Clique:** sorteia uma animação — "pensando" (estrelinha `· ✢ ✳ ✶ ✻ ✽` girando sobre a cabeça,
  balão "Cerebrando…"), pulinho com piscada, aceno.
- **Arrastar:** animação "pego" balançando com o mouse; ao soltar, cai com gravidade a partir do
  ponto de soltura, pousa (amassa e quica) na janela ou chão que estiver embaixo.
- **Botão direito:** menu dormir/acordar e fechar.
- Fora dos pixels do bicho, o clique passa para as janelas de trás.

## Abordagens consideradas
- **C nativo (Win32 + GDI, layered window)** — ~1–3 MB RAM. Exige instalar compilador (zig) uma vez.
  **Escolhida** pelo requisito de leveza.
- C# só com P/Invoke (.NET Framework) — ~10–15 MB RAM, sem instalar nada. Descartada: carrega o CLR.
- Electron/HTML — ~150 MB. Descartada.

## Decisões de implementação (calls do Zac)
- Um `main.c`, compilado com `zig cc` para um `.exe` GUI único, sem dependências.
- Sprites desenhados em código (matriz de pixels por quadro, paleta pequena), escalados ×3–4 em
  bitmap 32-bit com alpha e exibidos via `UpdateLayeredWindow` (per-pixel alpha → clique passa
  fora do bicho).
- CPU: timer de ~10 fps só com animação ativa; parado/dormindo o timer para (aguarda evento ou um
  timer lento para decidir a próxima ação). Janelas enumeradas só ao cair ou escolher caminho.
- Ocultar da barra de tarefas e do Alt+Tab (`WS_EX_TOOLWINDOW`), sempre no topo.
- Uma instância só (mutex nomeado).

## Fora de escopo
Som, vários bichos, múltiplos monitores (só o principal), integração com ntfy/notificações,
iniciar com o Windows (fica para depois).
