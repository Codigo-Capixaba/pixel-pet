# Standby (DVD) — desenho

## Intenção
Item de menu parecido com o Sentar: o pet entra em "standby" e quica pelo monitor como o logo do DVD
antigo, com a pose de parado. A cada batida na borda o corpo muda de cor. Só diversão / tela parada.

## Objetivos
- Item "Standby (DVD)" / "Sair do standby" no menu, alternando como o Sentar.
- Quica em 45° nas quatro bordas da área útil do monitor onde está (acima da barra de tarefas).
- A cada batida na borda, o matiz do corpo gira ~60°; contorno, olho, branco e preto não mudam.
- Vale pra todos os bichos (pixel art, HD e skin), inclusive o Dr. Domm, que só quica, sem voar.

## Fora do escopo
- Tratar canto de forma especial (canto = qualquer borda da área útil).
- Persistir o modo no `config.ini`: reiniciar o pet sai do standby.
- Mudar paleta de bicho ou desenhar sprite novo.

## Abordagens
1. **Estado `E_STANDBY` no `pet.c` (escolhida).** Posição, velocidade e rebate na lógica do pet, como o
   `E_VOANDO`; o `main.c` roda o timer de 30 fps, gira o matiz e desenha a pose de parado. Testável em
   `tests/test_pet.c`.
2. **Só no `main.c`, movendo a janela.** Menos código, mas a decisão do pet (cair, andar, dormir) briga com
   o movimento e o rebate não é testável. Descartada.

Cor: giro de matiz do quadro pronto (vale pra todo tipo de bicho, mantém cinzas). Descartadas: trocar a
paleta por bicho (não pega o HD) e camada de cor por cima (lava a cor e suja o contorno).

## Decisões (do Mestre Antonio)
- Mesma pose do parado enquanto quica.
- Muda de cor a cada batida na borda da área de trabalho.

## Escolhas minhas (ajustáveis testando)
- Velocidade constante de ~2 pixels do sprite por tick de 30 fps; direção inicial sorteada.
- Passo de matiz fixo de ~60° por batida; ao sair do standby volta à cor normal.
- Sai com clique, arrasto ou "Sair do standby". Desliga gravidade, escalada, plataformas, sono e decisões
  sozinhas enquanto ativo; Claude trabalhando e Dormir do menu encerram o standby.
- Flag nova no `Pet` (`standby_fixo`, modelo `sentar_fixo`), `pet_standby(Pet*, int ativo)` e
  `IDM_STANDBY` no `menu.c`.

## Fica pro construtor
Nomes, constantes, onde aplicar o giro de matiz no desenho, integração com rede (pet de colega) e o
texto exato do item de menu.
