# Tábua quebrando em pedaços

## Intenção

Quando o usuário clica numa tábua (dele ou da escada), ela racha em pedaços que caem até bater em
algo, em vez de sumir de uma vez. Só no clique: as que somem sozinhas (escada avançando, fim do
evento, troca de tamanho) continuam sumindo direto, pra não poluir a tela (decisão do Mestre Antonio).

## Objetivos e limites

- **Objetivo:** feedback visual do clique, com física coerente com a do pet e da bola.
- **Não-objetivos:** pedaços interagindo com o pet ou a bola; pedaços clicáveis; rotação.
- **Anti-objetivos:** pedaço que fica na tela pra sempre; CPU acima de 0% depois que todos somem;
  clique bloqueado fora do pixel do pedaço.

## Abordagens

1. **Uma janela layered por pedaço**, desenhada direto da DIB da tábua com deslocamento na origem
   (sem DIB nova). Escolhida: igual à bola, clique passa através, memória mínima.
2. Uma janela cobrindo da tábua até o chão: área grande e variável, e os pedaços se espalham em x.
3. Desenhar na janela do pet: inviável, a tábua pode estar longe dele.

## Design

- 5 pedaços por tábua, cortes verticais de larguras parecidas; cada um sai com `vx` pro lado em
  que está (±) e um pulinho pra cima.
- Física do pedaço igual à da bola (gravidade, um quique, atrito), colidindo com o chão da tela,
  topo das janelas e tábuas vivas (`superficie_abaixo`). Bate nas bordas da tela e volta.
- Pousou: fica ~1 s parado e some com fade (alpha caindo em ~0,5 s).
- Pool de 25 pedaços; sem espaço, os mais antigos somem na hora.
- Timer rápido (30 fps) só enquanto houver pedaço vivo; depois volta a parar.
- *Decisão minha:* sem rotação (pixel art não gira bem em 4 px de altura); o "quique" dá a vida.

## Fica a cargo de quem implementar

- Lógica pura em `pet.c` com testes; janela/render em `main.c`; README/DESIGN.
