# pixel-pet

Um bichinho de desktop em pixel art laranja que vive na sua tela do Windows: anda por cima das
janelas, escala as bordas da tela, pode ser pego e arremessado com o mouse, digita num mini
notebook enquanto o Claude Code trabalha e põe fone de ouvido quando você toca música.

![O pet: parado, andando, pensando, no notebook, acenando, pousando, escalando e sendo pego](docs/preview.png)
![Com música: o mesmo pet de fone roxo em cada pose, e a dancinha com notinhas](docs/preview-fone.png)

Todas as poses, com e sem fone, os balões, a bola e a plataforma: [docs/variantes.png](docs/variantes.png).
As folhas saem de `python tools/gerar_variantes.py` (precisa de Pillow), lendo `src/sprites.h` e `src/bichos.h`; rode de novo ao mexer em sprite ou balão.

Além do original, dá pra trocar o bicho pelo menu **Bichinho**: gato, sapo, fantasminha, pinguim,
robozinho, gotinha, o Chico (cachorro salsicha), o Gemini (estrelinha) e o gatinho laranja (malhado).
Todos fazem as mesmas coisas; as poses de cada um:
[gato](docs/variantes-gato.png), [sapo](docs/variantes-sapo.png),
[fantasminha](docs/variantes-fantasminha.png), [pinguim](docs/variantes-pinguim.png),
[robozinho](docs/variantes-robozinho.png), [gotinha](docs/variantes-gotinha.png),
[Chico](docs/variantes-chico.png), [Gemini](docs/variantes-gemini.png),
[gatinho laranja](docs/variantes-gato-laranja.png).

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
- **Música:** quando sai som contínuo do PC ele põe fone e segue a vida normal (anda, escala, senta,
  digita), com uma dancinha e notinhas de vez em quando. Som curto (o "plim" de uma notificação)
  não conta.
- **Bola:** liga pelo menu. Você pega a bola com o mouse e arremessa (ou clica pra dar um toquinho);
  ela quica, rola e para. De vez em quando ele corre atrás e fica chutando, até cansar depois de
  alguns chutes. Se a bola parar em cima de outra janela, ele desiste.
- **Bola de vôlei:** no estilo Mikasa (gomos amarelos e azuis em espiral), no lugar da de futebol
  (as duas ficam no menu, uma de cada vez). Quando alcança a bola ele agacha e pega com as mãos,
  levanta acima da cabeça, joga pro alto e um pouco pra frente, corre, agacha pro impulso e salta pro
  **saque viagem**: arma o braço com o corpo em arco, acerta a bola no ar, o braço desce na frente e
  ele pousa agachado. Quem corre de lado (gato, sapo, pinguim, Chico) faz tudo de lado; os outros,
  de frente, inclinando o corpo. Vale pra todos os bichinhos (poses no fim de cada folha de variantes).
- **Plataformas:** de vez em quando ele sobe uma escada de 3 a 6 tábuas em zigue-zague, pulando de
  uma pra outra: cada tábua surge quando ele pousa na anterior, e a de duas etapas atrás some. Lá no alto acena, senta um pouco e tudo
  some, e ele cai. Clicar numa tábua quebra ela em pedaços que caem até bater em algo e somem (se ele
  estiver nela, cai). Desliga pelo menu.
- **Sua plataforma:** "Criar plataforma" no menu põe uma tábua embaixo do mouse (até 4; a quinta
  substitui a mais antiga). Segure e arraste pra mover, e se o pet estiver em cima ele vai junto;
  num puxão bem rápido (de lado ou pra baixo) a tábua escapa e ele cai. Em cima dela ele anda de
  ponta a ponta sem cair nem escalar, e não puxa a escada de plataformas. Um clique quebra a tábua em pedaços. Coloque o pet lá pegando e soltando ele em cima.
- **Clique passa através:** fora dos pixels do bicho, o clique vai pra janela de trás.

## Leve de verdade

C puro com Win32/GDI e janela layered com transparência por pixel, sem runtime, sem framework e
sem dependência:

| | |
|---|---|
| Executável | ~175 KB, um arquivo só (com o ícone) |
| Memória privada | ~2 MB |
| CPU parado | 0%: o timer desliga e o processo só acorda pra decidir a próxima ação |
| CPU animando | timer de 10 fps; 30 fps só enquanto ele ou a bola está no ar ou na mão |

## Baixar pronto

Pegue o `pixel-pet.exe` da [última release](https://github.com/Codigo-Capixaba/pixel-pet/releases/latest)
e rode. Não precisa instalar nada: é um arquivo só, Windows 10 ou 11 de 64 bits.

O exe não é assinado, então na primeira vez o Windows pode mostrar "O Windows protegeu o
computador": clique em **Mais informações → Executar assim mesmo**. Quem preferir pode compilar
do código, como abaixo; a release é gerada pelo GitHub Actions a partir da tag
(`.github/workflows/release.yml`).

**Atualiza sozinho.** O exe da release confere a última versão no GitHub 1 minuto depois de abrir e
depois uma vez por dia. Achando uma nova, baixa, confere o SHA-256 publicado junto e, na próxima vez
que o pet estiver parado, sentado ou dormindo, troca o próprio arquivo e reabre. A versão aparece no
menu. Compilado na mão (`dev`) não se atualiza.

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
.\build.ps1 install -Versao v1.6.0  # grava a versão no exe; só assim ele se atualiza depois
```

Ele aparece caindo do topo da tela onde está o mouse. Só uma instância roda por vez.

## Menu

Clique com o botão direito no bicho ou no ícone dele na bandeja do sistema:

- **Dormir / Acordar**
- **Chamar aqui:** traz o pet pra tela onde está o mouse
- **Criar plataforma:** uma tábua sua, embaixo do mouse (veja "Sua plataforma" acima)
- **Tamanho:** pequeno, médio ou grande
- **Bichinho:** o original ou um dos 7 bichos novos; troca na hora
- **Ações automáticas:** liga/desliga cada coisa que ele faz sozinho: andar, escalar a borda,
  plataformas, bola, dançar com música, dormir sozinho, reagir ao Claude Code e reagir a música.
  O sorteio só escolhe entre as ligadas; desligando tudo, ele fica parado ou sentado.
- **Fechar**

As escolhas ficam em `%LOCALAPPDATA%\pixel-pet\config.ini`.

O menu segue o tema do Windows (escuro ou claro) e troca junto quando você muda o tema.

## Integração com o Claude Code e o Codex

**Claude Code: não precisa configurar nada.** O Claude Code grava o estado de cada sessão
(`ocupado` ou `ocioso`) em `~/.claude/sessions/<pid>.json`, e o pet vigia essa pasta pelo Windows,
sem polling. Ele só lê esses arquivos e só considera sessão cujo processo ainda existe, então
chat fechado no meio do turno e interrupção com Esc são percebidos na hora. Se você usa
`CLAUDE_CONFIG_DIR`, o pet respeita. Funciona no terminal e na extensão do VS Code.

Isso depende de um formato que o Claude Code não documenta. Se uma versão futura mudar, o pet
continua funcionando com os hooks abaixo.

### Hooks (Claude Code antigo, Codex ou quem quiser o sinal exato)

O próprio executável funciona como hook: `--hook start` marca o início do trabalho e `--hook stop`
o fim, em `%LOCALAPPDATA%\pixel-pet\ativo\`. Serve pro Claude Code (`~/.claude/settings.json`)
e pro Codex (`~/.codex/hooks.json`, o Codex pede pra você revisar e confiar no hook em `/hooks`).
Troque `<voce>` pelo seu usuário (é onde o `.uild.ps1 install` coloca o exe):

```json
"hooks": {
  "UserPromptSubmit": [{ "hooks": [{ "type": "command", "command": "C:/Users/<voce>/tools/pixel-pet/pixel-pet.exe --hook start" }] }],
  "PreToolUse":       [{ "matcher": "*", "hooks": [{ "type": "command", "command": "C:/Users/<voce>/tools/pixel-pet/pixel-pet.exe --hook start" }] }],
  "Stop":             [{ "hooks": [{ "type": "command", "command": "C:/Users/<voce>/tools/pixel-pet/pixel-pet.exe --hook stop" }] }]
}
```

No Claude Code, junte também o `SessionEnd` com `--hook stop`.

- O hook roda em ~10 ms e nunca falha a sessão.
- O hook grava o PID do `claude.exe` ou `codex.exe`, e o pet apaga o arquivo se o processo morreu.
- No Codex, se a sua versão tiver o evento `Interrupt`, aponte ele pra `--hook stop`; sem isso, o
  sinal expira sozinho em 15 min sem atividade.
- Quando o Claude Code informa o estado pelo `~/.claude/sessions`, ele vale mais que o hook.
- Se apagar ou mover o executável, remova os hooks; senão cada sessão mostra um erro de hook (não
  bloqueia nada).

## Como o código é organizado

| Arquivo | Papel |
|---|---|
| `src/pet.c`, `src/pet.h` | Lógica pura, sem Win32: estados, física, escolha de superfície, telas, detector de música |
| `src/main.c` | Janela layered, render, timers, mouse, bandeja, hooks e leitura do pico de áudio |
| `src/sprites.h` | Quadros em texto (um caractere por pixel) e paleta |
| `src/versao.c`, `src/atualizar.c` | Versão gravada no build e atualização automática (WinHTTP, SHA-256, troca do exe) |
| `tools/gerar_icone.c` | Gera o `.ico` do exe a partir do sprite, no build |
| `tests/test_pet.c` | Testes da lógica (`.\build.ps1 test`) |

## Licença

[GPL-3.0](LICENSE).
