# Plataforma criada pelo usuário

## Intenção

Dar ao usuário um jeito de criar uma plataforma onde colocar o pet, fora da escada automática.
Segurar e arrastar move a plataforma; clique simples quebra e ela some, como as tábuas da escada.

## Objetivos e limites

- **Objetivo:** um lugar fixo, posicionado por quem usa, onde o pet pousa e anda.
- **Não-objetivos:** pet pulando sozinho pra elas; salvar entre execuções; arremessar a plataforma.
- **Anti-objetivos:** roubar clique fora da tábua; CPU gasta com tudo parado; pet preso no ar.

## Abordagens

1. **Reaproveitar a janela e o sprite das tábuas da escada, num array próprio** (escolhida): o
   pouso já funciona com qualquer retângulo na lista de superfícies.
2. Colocar as do usuário dentro da `Escada`: descartada, o ciclo do evento apagaria as dele.
3. Plataforma de tamanho ajustável: fora do pedido.

## Design (aprovado pelo Mestre Antonio)

- Item **"Criar plataforma"** no menu principal, ao lado de "Chamar aqui".
- Nasce centrada embaixo do mouse, presa na área útil da tela (pela bandeja, sobe pra fora da
  barra de tarefas). Mesmo sprite e tamanho das tábuas da escada.
- **Máx. 4**; a quinta substitui a mais antiga.
- Mouse: arrastou mais de 4 px = move; soltou sem arrastar = quebra e some. Ao soltar ela fica
  parada (sem arremesso).
- Pet em cima quando ela é arrastada vai junto (elevador); quando ela some, ele cai.
- Independe do item "Plataformas" (que é só a escada). Somem ao mudar o tamanho do pet.

## Fica a cargo de quem implementar

- Lógica pura (criar, limitar, deslocar, pet junto) em `pet.c` com testes em `tests/test_pet.c`.
- README e DESIGN atualizados.
