# pixel-pet

Um bichinho de desktop em pixel art laranja que vive na sua tela do Windows: anda por cima das
janelas, escala as bordas da tela, pode ser pego e arremessado com o mouse, digita num mini
notebook enquanto o Claude Code trabalha e põe fone de ouvido quando você toca música.

![O pet: parado, andando, pensando, no notebook, acenando, pousando, escalando e sendo pego](docs/preview.png)
![Com música: o mesmo pet de fone roxo em cada pose, e a dancinha com notinhas](docs/preview-fone.png)

Todas as poses, com e sem fone, a bola e a plataforma: [docs/variantes.png](docs/variantes.png).

Além do original, dá pra trocar o bicho pelo menu **Bichinho**: gato, sapo, fantasminha, pinguim,
robozinho, gotinha, o Chico (cachorro salsicha) e a bola de basquete (de gorro de Natal). Todos fazem as mesmas coisas; as poses de cada um:
[gato](docs/variantes-gato.png), [sapo](docs/variantes-sapo.png),
[fantasminha](docs/variantes-fantasminha.png), [pinguim](docs/variantes-pinguim.png),
[robozinho](docs/variantes-robozinho.png), [gotinha](docs/variantes-gotinha.png),
[Chico](docs/variantes-chico.png).

> **Projeto de fã, não oficial.** Inspirado no mascote do Claude Code, mas com personagem e sprites
> desenhados do zero. Não é afiliado, patrocinado nem endossado pela Anthropic. "Claude" e
> "Claude Code" são marcas da Anthropic.

## O que ele faz

- **Passeia sozinho:** em 8 de cada 10 decisões faz alguma coisa (anda, brinca, sobe plataformas,
  dança); no resto para ou senta. Cochila quando o PC fica 5 min sem uso, soltando letrinhas Z.
- **Usa as janelas como chão:** anda e pousa na borda de cima das janelas visíveis; se a janela
  embaixo dele some ou se move, ele cai até a próxima superfície. Janela maximizada não conta.
- **Clique:** sorteia uma animação: pensando (estrelinha girando e balão "Cerebrando…"), pulinho
  ou aceno.
- **Arrastar e arremessar:** pega pelo mouse; ao soltar ele voa na direção e na velocidade do
  movimento, quica nas bordas e pousa.
- **Escala parede:** quase sempre (80%), ao chegar na borda da tela, sobe por ela, fica pendurado no topo e
  depois se solta.
- **Várias telas:** anda e é arremessado entre monitores; cada tela tem o seu chão.
- **Claude Code trabalhando:** senta e digita num mini notebook enquanto alguma sessão do Claude
  Code está processando (veja [Integração com o Claude Code](#integração-com-o-claude-code)).
- **Arremesso na cesta enquanto você digita:** aparece uma cesta do lado que tiver espaço e ele se
  joga nela em arco, girando, de novo e de novo; umas entram (a rede segura e solta), outras batem
  no aro da frente ou no de trás e espirram pra fora, nunca três erros seguidos. Parou de digitar,
  ele termina o arremesso, a cesta some e ele volta ao que fazia (ao notebook, se o Claude ainda
  estiver trabalhando). A bola de basquete tem os quadros dela; os outros bichos fazem o mesmo com
  as poses que já têm (agacha, pula, dá cambalhota, acena). Como ele sabe que você digita sem ler
  o teclado: [Digitação](#digitação-sem-ler-o-teclado).
- **Música:** quando sai som contínuo do PC ele põe fone e segue a vida normal (anda, escala, senta,
  digita), com uma dancinha e notinhas de vez em quando. Som curto (o "plim" de uma notificação)
  não conta.
- **Bola:** liga pelo menu. Você pega a bola com o mouse e arremessa (ou clica pra dar um toquinho);
  ela quica, rola e para. De vez em quando ele corre atrás e fica chutando, até cansar depois de
  alguns chutes. Se a bola parar em cima de outra janela, ele desiste.
- **Plataformas:** de vez em quando ele sobe uma escada de 3 a 6 tábuas em zigue-zague, pulando de
  uma pra outra: cada tábua surge quando ele pousa na anterior, e a de duas etapas atrás some. Lá no alto acena, senta um pouco e tudo
  some, e ele cai. Clicar numa tábua quebra ela em pedaços que caem até bater em algo e somem (se ele
  estiver nela, cai). Desliga pelo menu.
- **Sua plataforma:** "Criar plataforma" no menu põe uma tábua embaixo do mouse (até 4; a quinta
  substitui a mais antiga). Segure e arraste pra mover, e se o pet estiver em cima ele vai junto.
  Um clique quebra a tábua em pedaços. Coloque o pet lá pegando e soltando ele em cima.
- **Clique passa através:** fora dos pixels do bicho, o clique vai pra janela de trás.

## Leve de verdade

C puro com Win32/GDI e janela layered com transparência por pixel, sem runtime, sem framework e
sem dependência:

| | |
|---|---|
| Executável | ~280 KB, um arquivo só (com o ícone) |
| Memória privada | ~2 MB |
| CPU parado | 0%: o timer desliga e o processo só acorda pra decidir a próxima ação |
| CPU animando | timer de 10 fps; 30 fps só enquanto ele ou a bola está no ar (inclusive no voo do arremesso) ou na mão |

## Baixar pronto

Pegue o `pixel-pet.exe` da [última release](https://github.com/Codigo-Capixaba/pixel-pet/releases/latest)
e rode. Não precisa instalar nada: é um arquivo só, Windows 10 ou 11 de 64 bits.

O exe não é assinado, então na primeira vez o Windows pode mostrar "O Windows protegeu o
computador": clique em **Mais informações → Executar assim mesmo**. Quem preferir pode compilar
do código, como abaixo; a release é gerada pelo GitHub Actions a partir da tag
(`.github/workflows/release.yml`).

## Requisitos pra compilar

- Windows 10 ou 11, 64 bits.
- [Zig](https://ziglang.org/) (usado só como compilador C).

## Compilar e rodar

```powershell
winget install -e --id zig.zig
.\build.ps1          # gera pixel-pet.exe
.\build.ps1 test     # roda os testes da lógica
.\pixel-pet.exe
.\build.ps1 install  # compila, copia pra %USERPROFILE%\tools\pixel-pet e reinicia o pet
```

Ele aparece caindo do topo da tela onde está o mouse. Só uma instância roda por vez.

## Menu

Clique com o botão direito no bicho ou no ícone dele na bandeja do sistema (no ícone, o clique
esquerdo abre o mesmo menu):

- **Desligar / Ligar:** Desligar esconde tudo (bicho, bola, tábuas, cesta e balão), para os timers
  e passa a ignorar digitação, Claude Code e música; o processo continua aberto, só com o ícone
  cinza na bandeja ("Pixel Pet (desligado)"). Desligado, o menu tem só **Ligar** e **Fechar**.
  Ligar traz ele de volta caindo de onde estava (ou no meio da tela do mouse, se abriu desligado),
  com as suas tábuas, e tudo volta a funcionar. Fica salvo: se fechar desligado, abre desligado.
- **Dormir / Acordar**
- **Chamar aqui:** traz o pet pra tela onde está o mouse
- **Criar plataforma:** uma tábua sua, embaixo do mouse (veja "Sua plataforma" acima)
- **Tamanho:** pequeno, médio ou grande
- **Bichinho:** o original ou um dos 8 bichos novos; troca na hora
- **Ações automáticas:** liga/desliga cada coisa que ele faz sozinho: andar, escalar a borda,
  plataformas, bola, dançar com música, dormir sozinho, reagir ao Claude Code, reagir a música e
  **arremessar enquanto digito** (ligado de fábrica; desligado, a digitação não muda nada).
  O sorteio só escolhe entre as ligadas; desligando tudo, ele fica parado ou sentado.
- **Fechar:** encerra o processo de verdade (ligado ou desligado)

As escolhas ficam em `%LOCALAPPDATA%\pixel-pet\config.ini` (`arremessar` e `ligado` entre elas).

O menu segue o tema do Windows (escuro ou claro) e troca junto quando você muda o tema.

## Integração com o Claude Code

O próprio executável funciona como hook do Claude Code. Cada sessão marca o início e o fim do
trabalho em `%LOCALAPPDATA%\pixel-pet\ativo\`, e o pet vigia essa pasta pelo Windows, sem
polling. Adicione ao seu `~/.claude/settings.json`, trocando `<voce>` pelo seu usuário (é onde o
`.\build.ps1 install` coloca o exe; se usar outro lugar, troque o caminho):

```json
"hooks": {
  "UserPromptSubmit": [{ "hooks": [{ "type": "command", "command": "C:/Users/<voce>/tools/pixel-pet/pixel-pet.exe --hook start" }] }],
  "PreToolUse":       [{ "matcher": "*", "hooks": [{ "type": "command", "command": "C:/Users/<voce>/tools/pixel-pet/pixel-pet.exe --hook start" }] }],
  "Stop":             [{ "hooks": [{ "type": "command", "command": "C:/Users/<voce>/tools/pixel-pet/pixel-pet.exe --hook stop" }] }],
  "SessionEnd":       [{ "hooks": [{ "type": "command", "command": "C:/Users/<voce>/tools/pixel-pet/pixel-pet.exe --hook stop" }] }]
}
```

- O hook roda em ~10 ms e nunca falha a sessão.
- Se você fechar o chat no meio de um turno, o pet percebe em até ~1 min (o hook grava o PID do
  `claude.exe` e o pet confere se ele ainda existe).
- Se você interromper o Claude com Esc, o `Stop` não dispara: o sinal expira sozinho em 15 min
  sem atividade.
- Se apagar ou mover o executável, remova os hooks; senão cada sessão mostra um erro de hook (não
  bloqueia nada).
- Desligado pela bandeja, o pet ignora os hooks; ao Ligar ele relê a pasta e volta ao notebook se
  alguma sessão estiver trabalhando.

## Digitação (sem ler o teclado)

O pet **não lê tecla nenhuma**: não instala hook de teclado nem consulta o estado das teclas. Ele
usa só duas perguntas que o Windows responde a qualquer programa, uma vez por segundo, no mesmo
timer que já existia para o áudio:

- `GetLastInputInfo`: **quando** foi a última entrada (teclado ou mouse, sem dizer qual nem o quê);
- `GetCursorPos`: onde está o cursor.

Houve entrada desde a leitura anterior e o cursor não andou (até 6 px de tremida): é uma leitura
"digitando". Clique e roda do mouse também mexem nesse relógio sem mover o cursor, por isso ele
pede leituras seguidas e tem histerese pra não piscar:

- **entra** com 2 leituras seguidas assim (1 a 2 s digitando com o mouse parado);
- **sai** com 4 leituras seguidas sem isso (3 a 4 s depois da última tecla), ou **na hora** se o
  mouse andar 60 px ou mais numa leitura, ou se você arrastar o pet;
- distâncias em px lógicos, iguais em qualquer escala de tela.

Prioridades: arrastar vence tudo; dormindo, quem acorda é a lógica do sono (com o PC em uso ele
acorda em até 1 s, a não ser que você tenha mandado dormir pelo menu) e então arremessa; digitar
vence o notebook, a bola e a dancinha; caindo, escalando ou numa escada de plataformas, ele termina
o que fazia (a escada some, como no sinal do Claude) e arremessa quando voltar ao chão. A cesta só
aparece onde cabe inteira na tela, com o arco, e onde o chão continua embaixo dela (na beira de uma
janela ou numa tábua estreita ele não arremessa e tenta de novo quando mudar de lugar).

## Como o código é organizado

| Arquivo | Papel |
|---|---|
| `src/pet.c`, `src/pet.h` | Lógica pura, sem Win32: estados, física, escolha de superfície, telas, detectores de música e de digitação, arremesso |
| `src/main.c` | Janela layered, render, timers, mouse, bandeja (Ligar/Desligar), hooks, leitura do pico de áudio e da digitação, janela da cesta |
| `src/sprites.h` | Quadros em texto (um caractere por pixel) e paleta |
| `tools/gerar_icone.c` | Gera o `.ico` do exe a partir do sprite, no build |
| `tests/test_pet.c` | Testes da lógica (`.\build.ps1 test`) |

## Licença

[GPL-3.0](LICENSE).
