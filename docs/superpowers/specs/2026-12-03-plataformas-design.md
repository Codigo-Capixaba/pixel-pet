# Pet mais ativo + plataformas para escalar

## Intenção

Hoje o pet passa muito tempo parado e só vive no chão: a base da tela ou o topo das janelas.
Ele sai dali apenas escalando a borda ou quando é arremessado. O pedido tem duas partes:

1. **Mais ativo:** em 80% das decisões ele faz alguma coisa e só em 20% fica parado ou sentado.
2. **Plataformas:** de vez em quando aparecem plataformas em escada pela tela e ele sobe pulando de
   uma pra outra. A plataforma de **duas etapas atrás** some depois que ele passa. Clicar numa
   plataforma faz ela sumir, e se ele estiver em cima, cai.

O modo das plataformas é **evento**, decisão do usuário: elas não ficam na tela o tempo todo.
Aparecem, ele sobe, tudo some.

## Objetivos

- Ser divertido de ver acontecer, sem atrapalhar o uso do computador.
- Reaproveitar a física que já existe (queda, pouso, arremesso), em vez de criar outra.

## Não-objetivos

- Plataformas permanentes ou posicionadas pelo usuário.
- Escada que atravessa de um monitor pra outro.
- Bola interagindo com plataformas (a bola continua ignorando as plataformas).
- Pet descendo pelas plataformas de volta.

## Anti-objetivos (seria falha mesmo funcionando)

- Poluir a tela de forma permanente ou deixar plataforma "órfã" depois do evento.
- Roubar foco ou clique fora da área visível de uma plataforma.
- Gastar CPU com o pet parado (o timer rápido continua parando quando nada se mexe).
- Pet preso no ar, ou fora da tela.

## Restrições

- C11, Win32 e `zig cc`, sem dependência nova. Meta de memória ≤ 3 MB e CPU 0% parado.
- A lógica pura fica em `pet.c`/`pet.h` e é testada em `tests/test_pet.c`. O `main.c` cuida de
  janela, render, mouse e menu.
- O tamanho do pixel segue o do pet (`g_esc`), e as coordenadas são físicas (o processo é DPI-aware).

## Abordagens consideradas

1. **Uma janela layered por plataforma**, como a da bola (`WS_EX_LAYERED | TOOLWINDOW | TOPMOST |
   NOACTIVATE`). O clique só pega onde a plataforma é desenhada. No máximo 6 janelas pequenas.
   **Escolhida.**
2. Uma camada transparente cobrindo todos os monitores. Descartada: só a superfície passaria de
   10 MB em dois monitores, estourando a meta de memória.
3. Desenhar na janela do pet. Inviável: a janela tem o tamanho do bicho e as plataformas ficam longe.

## Design

### 1. Sorteio de ações (`pet_decidir`)

- **20% calmo:** metade senta, metade fica parado.
- **80% ativo**, dividido por peso entre as ações disponíveis no momento:
  andar 2, bola 2 (se ligada), plataformas 1 (se ligadas e couber uma escada), dançar 1 (se houver
  música). *Pesos: decisão minha.*
- `CHANCE_ESCALAR` (encarar a borda em vez de virar) sobe de 40% para 80%. *Decisão minha: entra no
  "mais ativo".*
- Durante a escada a bola não interrompe: `pet_chamar_pra_bola` ignora o chamado com o evento
  ativo. *Decisão minha: ele termina a subida primeiro.*

### 2. Geração da escada (pura, em `pet.c`)

`plataformas_gerar(...)` recebe a posição do pet, o tamanho dele e a tela (monitor) onde ele está,
e devolve de 0 a 6 retângulos:

- **Tamanho:** 40×4 pixels de sprite, escalados como o pet (largura = 2× a do corpo). O topo do
  retângulo é a superfície.
- **Primeira:** acima do chão atual do pet.
- **Cada degrau** sobe entre 1,5 e 2,5 alturas do pet e se desloca de 1 a 3 larguras do pet na
  horizontal, alternando o lado (zigue-zague). Se sair da tela, inverte o lado. Se mesmo assim não
  couber, encosta na borda.
- **Para** quando o próximo topo ficaria a menos de 2,5 alturas do pet do topo da tela, ou ao chegar
  em 6 plataformas. *Decisão minha: com o ápice do pulo, a cabeça fica sempre dentro da tela.*
- **Menos de 3** que caibam (pet já lá no alto): sem evento, e o sorteio cai em outra ação.
- Aparecem aos poucos: no início só a primeira; cada vez que ele pousa, surge a próxima (pedido do
  Mestre Antonio depois da primeira versão). Com a de duas atrás sumindo, ficam no máximo 3 na tela.

### 3. Pouso nas plataformas

- As plataformas vivas entram como superfícies em `superficie_abaixo`, no começo da lista (ficam
  acima de tudo na ordem z). Pouso, queda quando o chão some e arremesso funcionam sem mudança.
- Só se pousa descendo (regra que já existe): no pulo ele atravessa a plataforma por baixo.

### 4. O pulo

- **Estado novo `E_SALTO`:** mesma física do `E_CAINDO`, com sprite `SPR_PULO` subindo e o de queda
  descendo. Um estado separado evita que outros pontos confundam pulo com queda.
- **Preparação:** antes de cada pulo, 3 ticks agachado (pose de pouso).
- **Velocidade:** calculada pra que, no ápice, os **pés** fiquem 1 altura do pet acima do topo do alvo e ele chegue
  descendo no meio da plataforma: `vy0 = -sqrt(2·g·subida)` e `vx` = distância ÷ tempo total de voo.
  O `ATRITO_AR` entra na conta, ou o `vx` é corrigido; o teste garante que ele pousa no alvo.

### 5. Ciclo do evento

1. Começa (pelo sorteio) com o pet no chão: gera as plataformas, mostra e pula pra primeira.
2. Ao pousar na plataforma `i`, a `i-2` some (o chão não conta como plataforma). Depois de ~0,5 s,
   pula pra `i+1`.
3. **No topo:** acena (~1,5 s), senta (3 a 5 s) e então todas as plataformas que restam somem.
   Ele cai até o chão de verdade.
4. **Errou o pulo**, ou pousou em outro lugar: o evento termina, as plataformas que sobraram somem
   e ele cai, se for o caso.

### 6. Clique numa plataforma

- A plataforma clicada some na hora (clique sem arrastar; arrastar não faz nada).
- Se o pet estava em cima, cai, pela regra existente de chão que sumiu.
- Se era o próximo alvo, o evento termina como no "errou o pulo".

### 7. Interrupções

Todas encerram o evento e fazem as plataformas sumirem:

- pegar o pet com o mouse;
- o Claude começar a trabalhar (ele cai e trabalha no chão);
- dormir;
- mudar o tamanho do pet;
- desligar "Plataformas" no menu.

Música não interrompe.

### 8. Menu e config

Item **"Plataformas"** no menu da bandeja, ao lado de "Bola". Fica salvo no `config.ini` e vem
**ligado** por padrão.

### 9. Visual

Sprite de tábua em pixel art com a paleta existente: contorno `D`, miolo `O` e linha de brilho `L`
no topo. Fica em `sprites.h`.

## Testes (em `tests/test_pet.c`)

- **Sorteio:** com `rnd` controlado, 20% calmo / 80% ativo, e as ações indisponíveis nunca saem.
- **Geração:** tudo dentro do monitor, contagem de 3 a 6, degraus dentro dos limites de subida e
  deslocamento, zigue-zague, e 0 plataformas quando não cabem 3.
- **Pulo:** simulando os ticks, o pet sai do chão (ou da plataforma `i`) e pousa na `i+1`, para
  degraus nos extremos dos limites.
- **Ciclo:** pousar em `i` remove a `i-2`; no topo, tudo some no fim; clique no alvo encerra o
  evento; pegar o pet encerra o evento.
- **Superfície:** `superficie_abaixo` considera as plataformas e ignora as removidas.

## Fica a cargo de quem implementar

- Onde guardar o estado do evento (dentro de `Pet` ou num `Plataformas` separado).
- Detalhes do sprite e dos tempos exatos, dentro dos valores acima.
- Atualizar `README.md`/`DESIGN.md` com o comportamento novo.
