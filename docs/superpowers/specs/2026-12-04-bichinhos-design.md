# Bichinhos novos

## Intenção

Dar ao usuário outros personagens além do bicho laranja: gato, sapo, fantasminha, pinguim,
robozinho, gotinha e o **Chico** (cachorro salsicha de verdade, desenhado a partir de uma
foto: caramelo, faixa branca da testa ao focinho, peito branco, orelhas caídas mais escuras, rabo
em pé atrás da cabeça), escolhidos pelo menu. Nesta leva muda só o visual; o comportamento é o mesmo
para todos. Jeitinho próprio (sapo pulando, fantasma flutuando…) fica para depois, um por vez.

## Objetivos e limites

- **Objetivo:** os 7 bichos fazendo tudo que o atual faz (andar, sentar, dormir, ser pego, cair,
  pousar, pular, acenar, digitar, escalar, ouvir música, chutar), com e sem fone.
- **Não-objetivos:** comportamento por bicho; trocar cor; acessórios; bicho no ícone do `.exe`.
- **Anti-objetivos:** RAM/CPU perceptivelmente maiores; pose faltando (quadro vazio ou do bicho
  errado); o bicho atual mudando de aparência.

## Abordagens

1. **Gerador que monta as poses a partir do desenho base de cada bicho** (escolhida): cada bicho é
   descrito uma vez (corpo, pés, olhos, onde fica a cabeça, cores) e um script em `tools/` aplica as
   mesmas transformações a todos — piscar, alternar pés, agachar, amassar, fone por cima, notebook
   na frente, aceno. A saída (`src/bichos.h`) é commitada; o build não roda o gerador.
2. Desenhar os ~340 quadros à mão: descartada, lento e cada pose sairia com um traço.
3. Desenhar só o corpo e montar fone/notebook na hora de renderizar: economiza quadros, mas
   espalha lógica de desenho no `main.c` e foge do padrão atual de quadros prontos.

## Design (aprovado)

- Submenu **"Bichinho"** no menu principal: Original, Gato, Sapo, Fantasminha, Pinguim,
  Robozinho, Gotinha, Chico; o atual marcado. Troca na hora e fica salvo no `config.ini` (`bicho=`).
- Desenhos base: os do preview aprovado e o do Chico (20×16, mesmo traço do original).
- Cada bicho tem a própria paleta para o corpo; bola, tábua, notinha, `Z`, estrela e balão
  continuam com as cores atuais.
- O ícone da bandeja acompanha o bicho escolhido; o do `.exe` continua o original.

## Decisões minhas (para conferir)

- Bicho sem pé (fantasminha, gotinha) usa a base ondulada/arredondada no lugar dos pés: anda
  "deslizando" com um leve balanço, sentado = base achatada.
- Escalando mostra o bicho de costas (sem rosto), como o original faz hoje.
- O bicho original fica intacto em `sprites.h`; os novos vão em `src/bichos.h`.
- Gerador em Node (`tools/gerar_bichos.mjs`), rodado à mão quando um desenho mudar.

## Fica a cargo de quem implementar

- Estrutura que liga cada pose aos quadros do bicho escolhido, mantendo `render()` com o mesmo
  `switch` de hoje.
- Detalhe de cada transformação, desde que todo quadro tenha 20×16 e o rosto continue legível.
- README e DESIGN atualizados.
