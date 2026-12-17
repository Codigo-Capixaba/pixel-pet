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
  Quem tem `subida: 'voo'` no gerador (`SUBIDA_VOO`, hoje só o Dr. Domm) não gera tábuas: o mesmo
  sorteio do evento vira `E_VOANDO` (`Voo` no `pet.c`): sobe com ease até `VOO_SOBE_MIN` +
  `VOO_SOBE_VAR` pixels do sprite (4 a 8 alturas), limitado pra cabeça ficar `VOO_FOLGA` abaixo do
  topo do monitor de onde decolou (menos que `VOO_SOBE_MENOS` livres = não voa, anda), paira 1,5 a
  3 s derivando de lado sem sair desse monitor e subindo e descendo 1 pixel, e desce a
  `VOO_VEL_DESCE` por tick, sem gravidade, até pousar no chão de baixo que o main passa (chão, janela
  ou tábua do usuário). Tudo a 30 fps (`pet_no_ar`), o clique no ar é ignorado como num pulo e
  arrastar pega. `escada_encerrar` também encerra o voo (ele desce), então digitar e o Claude
  trabalhando fazem ele pousar antes; desligar Plataformas no menu (`pet_set_plataformas`) faz o mesmo
  no voo da subida sozinho; dormir desce e dorme ao pousar.
  `pet_set_subida` (o main chama ao trocar de bicho): virou quem voa, as tábuas somem; quem não voa,
  no meio do voo, cai. O main desenha o voo com a pose `ESCALANDO` (a do voo parede acima).
  **Solto do arrasto no ar** (`pet_soltar_arrasto`, que o main chama no `WM_LBUTTONUP` em vez do
  `pet_soltar`), quem voa não cai: entra no mesmo `E_VOANDO`, com `Voo.solto`, sem subir. Com impulso
  (1 pixel do sprite por tick ou mais, `VOO_DESLIZA_VEL_MIN`), primeiro desliza (`VOO_DESLIZA`) na
  direção do arremesso, sem gravidade, com a velocidade v0·(1 − t/n)² até zerar em n =
  `VOO_DESLIZA_MIN` a `VOO_DESLIZA_MAX` ticks (0,3 a 0,6 s; mais forte, mais longo); cada eixo para
  encostado na borda das áreas de trabalho (passa pro monitor vizinho se ele continua naquela altura) e,
  pra baixo, pousa no chão ou na janela que encontrar. Depois paira onde parou, com a mesma deriva e o
  mesmo sobe e desce de 1 pixel, por `VOO_SOLTO_MIN_MS` + sorteio de `VOO_SOLTO_VAR_MS` (3 a 10 s,
  sorteado a cada soltura, `TICKS_30FPS`), no monitor do meio do corpo (deriva de preferência pro lado
  do deslize), e desce com a descida de sempre. Solto até 1 pixel do sprite acima do chão (ou da janela,
  ou da tábua), o primeiro tick pousa: fica ali, sem voar. Com meio corpo num monitor que acaba logo
  abaixo dos pés, o sobe e desce espera e a descida escorrega primeiro pro monitor do meio do corpo, pra
  nada sair das áreas de trabalho. Vale com Plataformas desligada; os outros bichos caem como antes
  (`pet_soltar`). Mudança de tela, Chamar aqui, Ligar e trocar o tamanho continuam no `pet_soltar`
  (caem). Os tempos contam ticks de 30 fps (33 ms): se o Windows arredondar o timer pro passo de
  15,625 ms, 33 vira 46,875 e os 3 a 10 s viram 4,2 a 14 s (o simulador mede os dois).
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
- **Standby (DVD):** `E_STANDBY`, do menu: quica a 45° nas bordas da área útil do monitor (2 pixels do sprite por tick de 30 fps),
  na pose de parado, e a cada batida o corpo gira 60° de matiz (`girar_matiz` no quadro pronto do `main.c`; cinza não muda).
  Clique, arrasto, Dormir e Claude trabalhando encerram; não persiste no `config.ini`. Spec:
  [docs/superpowers/specs/2026-12-17-standby-dvd-design.md](docs/superpowers/specs/2026-12-17-standby-dvd-design.md).
- **Clique:** sorteia uma animação — "pensando" (estrelinha `· ✢ ✳ ✶ ✻ ✽` girando sobre a cabeça,
  balão "Cerebrando…"), pulinho com piscada, aceno.
- **Arrastar:** animação "pego" balançando com o mouse; ao soltar, cai com gravidade a partir do
  ponto de soltura, pousa (amassa e quica) na janela ou chão que estiver embaixo. Quem voa (o Dr. Domm)
  não cai: desliza com o impulso, paira 3 a 10 s e desce flutuando (acima, nas Plataformas).
- **Claude trabalhando:** enquanto alguma sessão do Claude Code estiver processando um pedido, ele
  senta e digita num mini notebook (tela piscando); quando todas terminam, fecha o notebook e volta
  ao normal. Clique e arrasto continuam valendo (ao pousar, volta a digitar).
- **Várias telas:** anda, cai e é arremessado por todos os monitores. Cada tela tem seu chão (área
  útil); com telas empilhadas ele atravessa pra de baixo; tela vizinha com chão mais alto ou vão
  sem monitor viram parede. Soltar fora de qualquer tela puxa pra mais próxima.
- **Botão direito / ícone na bandeja:** enquanto o pet roda, fica um ícone (o próprio bicho) na área de
  notificação. Os dois abrem a mesma janela (`config_tela.c`), com todos os comandos; não há menu do Windows.
  Config salva em
  `%LOCALAPPDATA%\pixel-pet\config.ini`.
- **Bichinhos:** a grade "Bichinho" troca o personagem (original + gato, sapo, fantasminha,
  pinguim, robozinho, gotinha, Chico, Gemini, gatinho laranja, basquete, Dr. Domm, capivara, Shih Tzu, Jinbe); muda o visual e, por bicho, a ação de
  digitação (`acao`: cesta, o padrão, ou raio), o balão do clique (`pensando`, NULL =
  "Cerebrando…") e os bordões. Novos bichos entram sempre no fim da tabela, para o índice salvo no
  `config.ini` continuar valendo. Cada bicho é um arquivo em `tools/bichos/` (desenho base, poses
  à mão e paleta) e a ordem do menu fica em `tools/bichos/index.mjs`; os atores das cenas do Dr. Domm
  ficam em `tools/cenas/`. Bicho novo = arquivo novo + uma linha no fim do índice, sem tocar no
  gerador. O `tools/gerar_bichos.mjs` junta tudo e monta as 49 poses de cada um a partir de um desenho base com as mesmas regras do original
  (piscar, pés alternados ou onda, sentar, amassar, costas, fone, notebook); gato, sapo, pinguim
  e Chico têm andar de lado e escalada de costas desenhados à mão no arquivo de cada um; a bola de
  basquete (sem pé, com braços) anda quicando e acena, escala e dá o tapa no lugar do chute com os braços. O gatinho
  laranja reaproveita o desenho do gato com outra paleta e listras de malhado (letra `T`). O gerador escreve
  `src/bichos.h` (commitado; o build não roda Node; marcado como gerado no `.gitattributes`: em
  conflito de merge, rode o gerador de novo em vez de resolver à mão). Cada bicho tem paleta própria; fone e notebook
  usam a `PALETA` global, por isso `P/p/G/g` são reservadas. Spec:
  [docs/superpowers/specs/2026-12-04-bichinhos-design.md](docs/superpowers/specs/2026-12-04-bichinhos-design.md).
- **Sprites HD (`src/hd.c`, `src/hd.h`, Shih Tzu e Jinbe):** um bicho pode ter um pacote de quadros PNG em alta
  definição (Shih Tzu 192×160, Jinbe 366×305, sempre na proporção de 24×20 unidades de sprite, centrado no pet e alinhado nos pés)
  embutido em C (`tools/empacotar_hd.py` gera `src/<bicho>_hd.h` a partir de `tools/hd/<bicho>/`,
  commitado para o build não depender de Python). O `hd.c` carrega `gdiplus.dll` sob demanda (como o
  `uxtheme.dll`), decodifica cada PNG na primeira vez que aparece, redimensiona por área exata na
  escala atual (`g_esc`) em BGRA pré-multiplicado (mesmo formato do `UpdateLayeredWindow`) e guarda no
  cache; quem não usa bicho HD não gasta RAM extra. Poses de música usam quadros dedicados (parado,
  dormindo, notebook, dancinha) ou sobrepõem fones finos (frente, perfil 3/4, costas) na âncora de
  cada quadro. O `Bicho` também continua com o desenho 20×16 em `tools/bichos/shih-tzu.mjs` como
  fallback seguro. O Jinbe é pixel art de 52×61 células, desenhada por `tools/gerar_jinbe.py` (grava os PNGs
  e o `manifest.json`), e tem os quadros de fone inteiros, sem sobreposição. Ele traz poses que os outros não têm (`HD_CAMA` a
  `HD_COSTAS`, depois das `N_POSES`); bicho sem elas usa as comuns, com a cama e a tigela de sprite. Funciona no pet principal, nos extras/remotos e no ícone da bandeja.
- **Skins externas** (`skin.c`): o mesmo `skin.ini` da variante do Davi, com as chaves dos tempos do motor dele
  ignoradas (`passo`, `toques`, `trecho`...). O relógio é o do quadro (fps da skin), não o do passo. Cada PNG
  é lido na primeira vez que aparece, recortado e guardado na escala; passou de 48 MB, o cache recomeça. Nome de
  pasta e de arquivo só aceita letra, número, `_`, `-` e `.`, então o manifesto não sai da pasta da skin. Com `assento=`,
  o desenho desce até essa linha encostar na superfície, metade do que falta por quadro, e a janela ganha a sobra embaixo.
  No chão da tela, o pet fica logo acima da barra de tarefas enquanto a perna passa por cima dela.
- **Agente de IA** (`agente.c`, `cli_proc.c`, `agente_tela.c`): `claude -p` com `--safe-mode --restricted`, `dontAsk` e
  `--tools ""`, com o texto pelo stdin. O `--setting-sources` sozinho não bastava: a sessão ainda lia o `CLAUDE.md`
  global da pessoa. Só com `pastas=` entram Read, Grep e Glob, presos a elas. O e-mail é texto de estranho: vai entre
  marcadores que ele não consegue fechar, numa sessão sem ferramenta e sem histórico, e o que volta é só uma frase. O
  processo nasce suspenso, entra num Job e só então roda, pra morrer junto com o pet. A sessão dele é reconhecida pela
  pasta, e por isso não põe o pet no notebook.
- **Vários pets, um processo:** cada pet é uma thread com as janelas, os timers e o estado dela. No `main.c` e nos pedaços
  dele, o que é `DO_PET` (`_Thread_local`) existe uma vez por pet; o que é só `static` vale pro processo, e só o principal
  mexe: bandeja, rede, avisos, agente e atualização. Os vizinhos se enxergam por uma tabela comum, cada um escrevendo na
  sua linha. Pra fechar um extra o principal pede e espera, nunca mata a thread. Com 4 pets, a memória privada caiu de
  13,4 MB (um processo cada) pra 4,8 MB; em troca, um erro fatal num pet derruba todos.
- **OpenCode e Codex** (só nas perguntas): as travas foram conferidas olhando o que cada um manda pro modelo, com um servidor
  local no lugar do provedor. OpenCode: agente próprio com `"*": "deny"` e `XDG_CONFIG_HOME` e `OPENCODE_TEST_HOME` numa pasta vazia (sem a
  segunda ele lia o `~/.opencode` e subia os MCPs de lá); sai sem
  ferramenta nenhuma. Codex: sandbox só leitura, aprovação `never`, web desligada e onze recursos desligados; sobra o
  `exec` de JavaScript, que falha sem o `code_mode_host`. Nome de recurso desconhecido derruba o Codex, por isso versão antiga
  não serve. O OpenCode fica tentando de novo quando o provedor recusa e só conta no stderr: o `cli_proc.c` junta as duas
  saídas e dá mais 12 s depois do primeiro erro
- **Dr. Domm:** vilão caricato (paródia genérica de vilão de quadrinho, sem nome, logo ou arte de
  terceiros): máscara de metal com rebites e grade na boca, olhos nas fendas, capuz e capa verdes,
  manoplas de metal e cinto. Letras próprias na paleta (`M H h b B E e Q q`, fora das globais).
  Anda de frente com a capa balançando; no lugar de escalar, voa de costas com o brilho verde dos
  propulsores sob os pés (a mesma pose do voo que substitui a escada de tábuas); pula e cai de capa
  aberta; aceno solene com a manopla. Poses à mão em
  `manual` no gerador; fone aplicado no corpo sem o braço erguido, e o braço por cima.
- **Raio Domm (digitação, `ACAO_RAIO`):** generaliza o `E_ARREMESSO` (mesmas prioridades, mesmo
  `sem_lugar`, mesma opção do menu). Fases em `pet.c`: início (escolhe o lado: o que ele encara se
  o alcance inteiro cabe, senão o de mais tela livre na altura da mão, atravessando monitores;
  menos de `RAIO_MIN` dos dois lados = não atira), carga (1 s, manopla erguida, bola crescendo em 3
  tamanhos), disparo (a 30 fps: ponta a 5 px/tick até `RAIO_ALCANCE` ou a borda da tela, rastro de
  faíscas, explosão com 16 faíscas que freiam e caem; na borda, as da frente voltam e nada passa
  dela), pausa dramática (1 a 1,7 s, braços cruzados) e de novo. Tranco de 2 px pra trás só com
  tela e chão atrás; na pausa ele volta pro lugar. Parar de digitar larga na carga e na pausa e
  espera a explosão no disparo. Bordão: o primeiro disparo sempre, depois 1 em 3, do disparo ao fim
  da pausa. O desenho do raio é feito em `pet.c` (`raio_desenhar`, grade de letras com faíscas por
  hash fixo do disparo, testável) e o `main.c` só pinta numa janela própria, layered,
  `WS_EX_TRANSPARENT | NOACTIVATE | TOPMOST`, espelhada quando atira pra esquerda e cortada na
  linha dos pés. Enquanto você digita é sempre o raio, sessão após sessão: a digitação nunca abre a
  luta (abaixo).
- **Luta com o Tór (`RAIO_LUTA`, só sob demanda):** só começa pelo **Lutar agora** do menu (ou o
  `WM_COMMAND` dele), que marca `raio.manual`; digitar nunca a dispara. Sem lugar pra ela (o Domm
  inteiro dentro de um monitor, `LUTA_LONGE` + a largura do Tór livres de um lado,
  `LUTA_ACIMA + LUTA_BALAO` acima), o pedido vira um raio só. A travessia, os raios do céu e o resto
  abaixo valem dentro da luta pedida. O Tór (paródia genérica, sem nome nem arte de terceiros: capacete alado
  prateado, cabelo loiro, capa vermelha, armadura azul-escura com discos prateados, martelo de
  cabeça cinza e cabo marrom) é só um ator: 9 quadros 20x16 (`TOR_Q`, `PAL_TOR`) no fim do
  `bichos.h`, não selecionável. Fases (`Luta`, `LT_*`): chegada (30 fps, travessia ou recuo,
  abaixo), fala do Tór (4 s, paira 1 px pra cima e pra baixo), martelo erguido com raios (1 s),
  investida (30 fps, 1 s: 0,6 s pairando de martelo erguido com os raios do céu, depois
  `LUTA_T_AVANCO` = 0,4 s acelerando) até a face do martelo (`TOR_FACE`, linha `TOR_MARTELO_Y`)
  encostar na ponta do indicador do Domm (`DEDO_X`, `DEDO_Y`), impacto (30 fps, 0,5 s, clarão
  branco com arcos azuis pros lados e tremor de 1 pixel), fala do Domm (3,6 s, o martelo segue
  preso no dedo e três quadros de faísca se revezam, diminuindo nos últimos ticks), peteleco (30
  fps) e triunfo (1 s, sem o Tór). Medido nos testes: recuo 12,9 s; travessia 14,6 a 15,1 s em dois
  Full HD lado a lado. O Domm fica de braços cruzados (quadro da pausa do raio) até a investida, de
  perfil e de capuz com o dedo erguido (`LQ_DEDO`, manopla com a marca no punho) até o peteleco
  (`LQ_PETELECO`, o único verde da cena) e de frente no triunfo (`LQ_TRIUNFO`); poses no `P_LUTA`,
  que o gerador exige de quem tem `acao: 'raio'`. Começar ou parar de digitar e desligar a ação da
  digitação no menu não cortam a cena; o Domm sair do lugar (tábua arrastada) encerra, e clique,
  arrastar, Desligar, trocar de bicho, mudança de tela e dormir tiram o pet do `E_ARREMESSO`. No fim
  (triunfo) ele volta ao normal; se você estiver digitando, o ciclo seguinte é o do raio. Os efeitos
  (`luta_desenhar`, só `W Z z`) e os balões (`luta_balao`: em cima de quem fala, abrindo pro lado
  de fora; `balao_quebrar`: quebra por palavra até `BALAO_LARGURA` px lógicos) saem do `cenas.c`/`pet.c`; o
  `cenas_tela.c` pinta o Tór (espelhado e girado), a grade e o balão (texto GDI, Segoe UI) numa janela
  `pixel-pet-luta` no padrão da do raio, pequena, que anda com o Tór a cada quadro (nada de janela
  do tamanho da tela), criada quando o Tór entra e destruída (com DIB e DC) quando ele sai, no fim
  ou num aborto, cortada na união das áreas de trabalho do palco (`Luta.palco`), pixel a pixel
  quando as alturas diferem; o balão fica no monitor do palco onde está a ponta dele.
  - **Travessia** (`luta_travessia`, `travessia_montar`, `travessia_cabe`): com um monitor
    encostado ao lado do do Domm e com o mesmo dpi (`Telas.dpi`, do `GetDpiForMonitor` do shcore,
    carregado em tempo de execução; desconhecido vale a geometria), o Tór nasce inteiro fora da
    borda mais distante desse outro monitor, atravessa ele voando (pose de voo, martelo girando),
    passa a divisa e para na posição da fala, que pode cair já no outro monitor quando o Domm está
    perto da divisa. Tenta primeiro o lado com mais espaço no monitor do Domm, depois o outro. O
    caminho é paramétrico (`Trajeto`): x linear; altura de base que só muda com o Tór inteiro no
    monitor do Domm (sobre o outro ele voa na altura da fala, ou na mais perto dela que cabe nos
    dois); menos um arco leve (`LUTA_ARCO_IDA`, 16 px do sprite). Chegada com velocidade constante
    até 60% do tempo e freada no fim, `LUTA_T_CRUZA_MIN` a `MAX` = 60 a 75 ticks (2 a 2,5 s; uns
    2.500 px em dois Full HD). O peteleco faz o caminho de volta girando, com arco maior
    (`LUTA_ARCO_VOLTA`) e já na altura do outro monitor antes de tocá-lo, até inteiro fora da mesma
    borda: `LUTA_T_VOLTA_MIN` a `MAX` = 45 a 60 ticks (1,5 a 2 s). O caminho inteiro (ida, investida
    e volta, esta com 2 px de folga do Tór girando) é conferido tick a tick antes de começar
    (`luta_no_palco`: cada pedaço do quadro que cai num monitor do palco cabe na altura dele; o que
    passa das bordas de fora é fora de cena); os arcos encolhem (inteiro, metade, nenhum) até caber
    e, sem caber, é o recuo.
  - **Recuo** (`luta_recuo`, o comportamento de antes): um monitor só, monitores empilhados, vão
    entre os dois, dpi diferente ou sem faixa de altura em comum. O Tór entra inteiro de fora da
    borda do monitor do Domm do lado com mais espaço e freia até a fala (`LUTA_T_CHEGADA_MIN` a
    `MAX`, 0,6 a 1,3 s); o peteleco o tira girando pela mesma borda, ou pelo topo, em menos de
    `LUTA_T_PETELECO_MAX` (1 s). O palco é só o monitor do Domm.
  - **Raios do céu** (`trovao_*` no `cenas.c`, `sincronizar_trovao` no `cenas_tela.c`): da hora em que o
    Tór termina de erguer o martelo até o contato (a investida inteira, 1 s), vários raios
    recortados e ramificados, miolo branco com brilho azul, descem do topo de cada monitor na área
    de trabalho inteira (`Luta.ceu`: o retângulo de todas as áreas de trabalho; acima de
    `TROVAO_MAX_PX`, só o do palco, ou só o monitor do Domm). Desenho em grade de letras (`W Z z`,
    a paleta do Tór), uma célula por pixel do sprite: por monitor, uma faixa a cada `TROVAO_FAIXA`
    (96) pixels do sprite de largura (no mínimo 2; até `TROVAO_MAX_RAIOS` no total), cada faixa com
    um raio por vez num ciclo de 4 desenhos (desce, inteiro com 1 a 3 galhos, apagando, some)
    defasado das outras; no começo só entram os que estão descendo. Tronco de 40 a 75% da altura do
    monitor; nada fora das áreas de trabalho. Segurança: nenhum clarão de tela inteira e nenhuma
    tinta de fundo (só pixel opaco ou transparente); o desenho troca a cada `TROVAO_TROCA_MS` (100
    ms) mais um tick, nunca a cada quadro (132 ms com o tick de 33 ms; 140,6 ms no passo de 15,625
    ms do timer). Medido no simulador com a definição de flash geral do WCAG 2.3.1 (pixels que mudam
    10% ou mais da luminância máxima, com fundo preto, em qualquer janela de 352x256 px; 25% ou mais
    da janela é uma troca grande, e o limite é 3 por segundo): a maior fração foi 9,1%, nenhuma troca
    grande. No contato os raios do céu somem e fica só o brilho do contato. Janela própria
    `pixel-pet-trovao` (`WS_EX_LAYERED | TRANSPARENT | NOACTIVATE | TOOLWINDOW | TOPMOST`: clique
    passa, sem foco, fora da barra, do Alt+Tab e da lista de chão), do tamanho da área dos raios
    (uns 16 MB de DIB com dois Full HD, por 1 s), logo abaixo do Domm na ordem z; criada quando a
    investida começa e destruída (com DIB, DC e grades) no contato, em qualquer aborto ou pela rede;
    só vai pra tela quando o desenho troca e só apaga as colunas que tinham raio. Sem memória pra
    ela, a investida segue sem os raios do céu.
  - **Lutar agora** (menu da bandeja; `IDM_LUTAR` = 124, que também funciona como `WM_COMMAND` na
    janela principal): só pro bicho com `acao` raio; cinza desligado ou com o raio ou a luta em cena
    (`pet_pode_lutar_agora`: fora do `E_ARREMESSO`, que inclui o ciclo da digitação). O
    `pet_lutar_agora` marca `luta_pedida`: no chão (ou dormindo, que acorda) a cena começa já, com
    `raio.manual`; voando, ele desce (`voo_descer`) e luta ao pousar; caindo, pulando, escalando
    (solta da parede) ou na escada (as tábuas somem), ao chegar no chão. Arrastar, soltar, trocar a
    ação, dormir ou desligar desfazem o pedido. É o único caminho da luta: funciona com **Raio
    ao digitar** marcado ou não (essa opção liga e desliga só o raio da digitação), não
    para quando a digitação começa ou para; clique, arrastar, Desligar, troca de bicho, mudança de
    tela e a rede seguem encerrando. Sem lugar pra cena, um raio só e acabou; sem lugar nem pro raio,
    nada. Com ela em cena ou pendente, o "dormir
    sozinho" espera.
  Rede de segurança (`vigiar_luta` no `main.c`, não é correção de causa conhecida: o travamento
  relatado com o Tór parado na tela e o Domm sumido não reproduziu no simulador): o laço de
  mensagens acorda pelo menos 1x por segundo e confere de 500 em 500 ms; cena com mais de
  `LUTA_MAX_MS` (25 s; a mais longa possível fica abaixo de 22,5 s: as fases de 10 fps a cada 3
  ticks de 46,875 ms, as de 30 fps a cada tick, com a chegada e o peteleco mais longos), janela da
  luta ou dos raios viva sem cena em duas conferências seguidas, ou janela da classe da luta ou da
  dos raios que o main não conhece, abortam com limpeza completa (`luta_abortar`, as duas janelas
  destruídas, principal mostrada no topo e redesenhada, timers rearmados) e uma linha em
  `%LOCALAPPDATA%\pixel-pet\luta-trava.log` (até 64 KB) com o estado. A mesma rede cobre a Chegada em
  Wakanda (abaixo): teto próprio `WAKANDA_MAX_MS` (23 s; a mais longa possível fica abaixo de 19,1 s),
  janela de ator ou do feixe viva sem cena em duas conferências, e as classes `pixel-pet-wakanda` e
  `pixel-pet-feixe` na busca de órfãs (`juntar_orfa`); o limite chama `wakanda_abortar` e
  `soltar_wakanda`, e a linha do log diz qual cena era (`cena=luta`, `wakanda`, `martelo` ou
  `nenhuma`, mais `wk=fase t/n`, `wk_vis`, `feixe_vis` e `pedida`; na Cena do martelo, `mt=fase t/n` e
  `mt_vis`). A Cena do martelo (abaixo) entra na mesma rede, com teto próprio.
  Os testes rodam o `main.c` de verdade num Windows falso (`tests/sim_main.c`), com os monitores
  configuráveis (quantos, onde, dpi). Toda luta nos testes começa pelo comando do menu; o simulador
  acusa como violação qualquer luta sem `raio.manual` ("luta sem o pedido do menu"), e
  `test_digitar_so_raio` (na lógica do `pet.c`) e `test_digitar_sem_luta_sim` (no simulador) digitam várias
  sessões em um e dois monitores e conferem que só sai raio e que a janela da luta nunca abre.
- **Chegada em Wakanda (`RAIO_WAKANDA`, só sob demanda):** só pelo item **Chegada em Wakanda** do menu
  (`IDM_WAKANDA` = 125, que também funciona como `WM_COMMAND` na janela principal); digitar nunca a
  dispara. O pedido é o mesmo do Lutar agora (`pedir_cena` marca `luta_pedida` = `CENA_WAKANDA`, e
  `raio.cena` diz ao `raio_inicio` qual cena tentar): no chão começa já, voando desce e começa ao
  pousar, dormindo acorda; sem lugar pra ela, o raio comum; sem lugar nem pro raio, nada. As duas
  cenas usam o mesmo `E_ARREMESSO` e o mesmo pedido, então nunca rodam juntas: com uma em cena ou
  pendente (ou o raio da digitação), os itens ficam cinza (`pet_pode_wakanda`). Sem balões.
  Atores (20x16, no fim do `bichos.h`, não selecionáveis): o Tór de machado (`TORM_Q`, `PAL_TOR`), o
  Roque (`ROQUE_Q`, `PAL_ROQUE`) e o Grut (`GRUT_Q`, `PAL_GRUT`, com `GALHO_TRECHO` e `GALHO_PONTA`
  pro galho comprido); o Domm ganha a pose `P_CAPA` (2 quadros, com fone). Fases (`Wakanda`, `WK_*`,
  durações no `pet.h`): o feixe desce do topo ao chão (0,6 s), impacto (`IMPACTO_Q` 1 a 3, 1 s, com os
  raios do céu; os três aparecem no chão na metade, em fila a partir do Domm: Grut, Tór, Roque,
  virados pra ele), o feixe afina e some (0,6 s), pausa (1,5 s a 10 fps: o Roque dá um tiro pra cima,
  o Grut estica o galho uma vez), machado erguido (1,2 s a 10 fps, pulinho de 1 a `WK_PULO` pixels,
  os raios do céu de novo, outro desenho), ida (1,8 a 2,5 s pela distância: sai do grupo, passa
  `WK_RENTE` pixels acima da cabeça do Domm e para `WK_ALEM` além dele, encolhendo se o monitor
  acabar), volta (1,5 s, arco alto de `WK_ARCO_VOLTA`), pouso (1 s), o feixe largo desce, impacto, os
  três sobem dentro dele um depois do outro e somem no alto (1,5 s) e o feixe some. Medido nos testes:
  12,5 s com um monitor e 12,9 s com dois Full HD (no simulador do main, 12,4 e 12,7 s; 16,9 s com os
  timers no passo de 15,625 ms). Onde cai: com um monitor encostado ao lado e com o mesmo dpi, no meio
  dele (`wk_travessia`, o lado com mais espaço primeiro), e sobre a divisa o Tór voa numa altura que
  cabe nos dois monitores; senão, na borda oposta do monitor do Domm (`wk_recuo`: `WK_MARGEM` da
  borda e pelo menos `WK_LONGE` do Domm). O grupo fica no chão do monitor do feixe. O caminho inteiro
  do Tór é conferido tick a tick antes de começar (`wk_caminho_ok`: dentro da união do palco e sem
  encostar no Domm); o arco da volta encolhe até caber e, sem caber, é o recuo. A capa sobe quando o
  Tór chega a menos de `WK_CAPA_PERTO` do Domm e baixa quando ele já voltou pro lado do grupo e se
  afastou; tremula pro lado do vento (`wakanda_capa_espelhar`). O feixe (`feixe_janela`,
  `feixe_desenhar`) é o `FEIXE_REF` (20x16) esticado 2x na chegada e 3x na saída, com o brilho
  rolando pra baixo; desce em linha reta (a área nova por quadro fica pequena) e some afinando das
  bordas pro meio; a paleta `PAL_FEIXE` não tem branco puro (a cor mais clara tem luminância 0,86).
  Janelas no `cenas_tela.c`: uma pro feixe (`pixel-pet-feixe`, 64 pixels do sprite de largura, do topo do
  monitor ao chão do grupo, parada) e uma por ator (`pixel-pet-wakanda`, o quadro com a grade dos
  efeitos em volta, que anda com ele, cortada na união do palco e pixel a pixel quando as alturas
  diferem), todas `WS_EX_LAYERED | TRANSPARENT | NOACTIVATE | TOOLWINDOW | TOPMOST`, os atores acima
  do feixe; criadas quando aparecem e destruídas (com DIBs, DCs e grade) quando somem, no fim, em
  qualquer aborto ou pela rede (`soltar_wakanda`). Os raios do céu usam a mesma janela
  `pixel-pet-trovao` da luta (`ceu_cena`; `WK_TROVAO_FAIXA` = 64, raios mais juntos que os 96 da
  luta), uma janela por rajada. Clarão medido no simulador na tela inteira composta (raios, feixe,
  atores e Domm sobre fundo preto, o mesmo critério do WCAG 2.3.1): maior fração 16,4% de uma janela
  de 352x256 px, nenhuma troca grande. Encerram a cena os mesmos eventos da luta: clique, arrastar,
  Desligar, trocar de bicho, mudança de tela, dormir, o Domm sair do lugar e o chão sumir.
- **Cena do martelo (`RAIO_MARTELO`, só sob demanda):** só pelo item **Cena do martelo** do menu
  (`IDM_MARTELO` = 126, que também funciona como `WM_COMMAND` na janela principal); digitar nunca a
  dispara. O mesmo pedido das outras duas (`pedir_cena` com `CENA_MARTELO`; `pet_pode_martelo` é o
  `pet_pode_lutar_agora`): no chão começa já, voando desce e começa ao pousar, dormindo acorda; sem
  lugar pra ela, o raio comum; sem lugar nem pro raio, nada. Raio, luta, Wakanda e martelo usam o
  mesmo `E_ARREMESSO` e o mesmo pedido, então nunca rodam juntos. O Domm assiste de braços cruzados
  (`RQ_PAUSA`), virado pra cena. Atores (no fim do `bichos.h`, não selecionáveis, com o tamanho de
  pixel do bicho): o Tanus (`TANUS_Q`, 30x24, `PAL_TANUS`), o Capitão Estrela (`CAP_Q`, 24x16, na
  `PAL_TOR`, com escudo e estrela de 5 de largura no capacete e no peito), o Tór sentado (`TORC_Q`;
  no ar ele usa o `TOR_Q` da luta e de pé o `TORM_Q` da Wakanda), o martelo (`MARTELO_Q`, 8x8, girado
  em 90° pelo `main`) e o portal (`PORTAL_Q`, 24x28, `PAL_PORTAL`); a fala é `MARTELO_FALA_TOR`.
  Posições num eixo u que cresce pra longe do Domm (`MT_U_*`, a borda do quadro mais perto dele; o
  `main` espelha conforme o lado). Fases (`Martelo`, `MT_*`, durações no `pet.h`), medidas nos testes
  da lógica, 19,7 s no total (iguais na travessia e no recuo): portal e soco 2,1 s (o portal abre,
  saem o Tanus e o Tór se atracando, o soco, o Tór num arco de `MT_ARCO_TOR` e o martelo mais longe),
  empurrão 2,9 s (o Tanus avança e prende o Tór no chão, 2,5 s a 10 fps), martelo 4,6 s (treme 0,8 s,
  levanta girando e acerta o queixo do Tanus, `MT_QUEIXO_X/Y`, volta num arco de `MT_ARCO_VOLTA` pra
  mão do Capitão, `MT_MAO_X/Y`, que chega correndo; o balão "Eu sabia!" do Tór sentado, 2 s), troca
  3,7 s (o Capitão avança, troca de golpes 2 s, martelo erguido 1,2 s com os raios do céu), recuo e
  feixe 3,9 s (o soco do Tanus joga o Capitão pra trás, ele recua até `MT_U_CAP_FEIXE`, o feixe
  desce, impacto, o Tór sobe e o Capitão `MT_SOBE_ATRASO` ticks depois, o feixe some) e o Tanus sai
  2,5 s (ri 1,5 s, entra no portal, que fecha). No simulador do `main`: 19,6 s; 24,4 s com os timers no
  passo de 15,625 ms. Onde: com um monitor encostado ao lado e com o mesmo dpi, o miolo da cena
  centrado nele (`mt_travessia`, o lado com mais espaço primeiro); senão, `MT_U_FIM` a `MT_MARGEM`
  da borda do monitor do Domm do lado com mais espaço e o Capitão aparecendo a pelo menos `MT_LONGE`
  dele (`mt_recuo`). Antes de começar, o caminho de todos os atores é conferido tick a tick
  (`mt_caminho_ok`: dentro do monitor da cena, acima do chão e abaixo do topo, menos na subida do feixe,
  e sem encostar no Domm; o Tór girado de lado perto do chão fica de pé ou de cabeça pra baixo pra
  não passar dele); sem caber, o recuo, e sem o recuo, o raio. Raios do céu: a mesma janela
  `pixel-pet-trovao` (`ceu_cena` com `TROVAO_FAIXA`), só na fase `MT_RAIO`, mais um raio por desenho
  guiado até o topo da cabeça do Tanus (`trovao_no_tanus`, `trovao_alvo`). Feixe: a mesma janela
  `pixel-pet-feixe` da Wakanda (`feixe_cena` traduz as fases do martelo nas da Wakanda), em
  `MT_FEIXE_U`, entre o Capitão e o Tór. Janelas no `cenas_tela.c`: uma por ator (`pixel-pet-martelo`,
  `WS_EX_LAYERED | TRANSPARENT | NOACTIVATE | TOOLWINDOW | TOPMOST`), as cinco criadas no primeiro
  quadro e destruídas (com DIB e DC) no fim, em qualquer aborto ou pela rede (`soltar_martelo`);
  escondidas fora de quadro; cortadas na união do palco e pixel a pixel quando as alturas diferem;
  por cima do feixe, de baixo pra cima: portal, Tór, Tanus, Capitão e martelo. O balão do Tór
  (`balao_pintar_em`, o mesmo desenho dos balões da luta) vai na janela dele. Rede de segurança: teto
  `MARTELO_MAX_MS` (32 s; a mais longa possível fica abaixo de 28,3 s, e a mais longa medida no fuzz
  do simulador, 24,4 s), janela de ator viva sem cena em duas conferências e a classe
  `pixel-pet-martelo` na busca de órfãs; o limite chama `martelo_abortar` e `soltar_martelo`.
  Clarão medido no simulador na tela inteira composta: maior fração 18,8% de uma janela de 352x256 px,
  nenhuma troca grande; o feixe sem branco puro. Encerram a cena os mesmos eventos da luta.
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
- Compilado com `zig cc` para um `.exe` GUI único, sem dependências. As cenas do Dr. Domm ficam
  à parte: a lógica no `cenas.c` (divide helpers com o `pet.c` pelo `pet_interno.h`) e as janelas no
  `cenas_tela.c`, que o `main.c` inclui no meio dele. Por isso o simulador dos testes, que inclui o
  `main.c` sobre um Windows falso, cobre as janelas das cenas sem mudança. O sinal do Claude, a
  rede, o menu e as câmeras seguem o mesmo padrão (`claude_sinal.c`, `rede_tela.c`, `menu.c`,
  `camera_tela.c`, `casa_tela.c`, `ponte_tela.c`): recurso novo ganha o arquivo dele e só encosta no `main.c` pra se ligar.
- Avisos: cada fonte (`lembretes_tela.c`, `versiculos_tela.c`, `outlook_tela.c`, `clima_tela.c`) só põe na fila;
  quem decide a hora e desenha é o `avisos_tela.c`. A ordem do enum em `avisos.h` é a prioridade. O que já foi
  avisado só é marcado quando o balão aparece, e tudo vem desligado de fábrica. Os arquivos do usuário
  (`lembretes.md`, `versiculos.txt`) são só lidos, fora a linha que o agente de IA acrescenta a pedido; do Outlook nada vai pra disco. Sem versículo do usuário, sai um do
  `biblia.bin` (LZMS do `cabinet.dll`), descomprimido só na hora de sortear; no disco ficam só a semente e a posição.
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
