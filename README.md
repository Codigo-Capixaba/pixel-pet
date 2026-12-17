# pixel-pet

Um bichinho de desktop em pixel art laranja que vive na sua tela do Windows: anda por cima das
janelas, escala as bordas da tela, pode ser pego e arremessado com o mouse, digita num mini
notebook enquanto o Claude Code trabalha e põe fone de ouvido quando você toca música.

![O pet: parado, andando, pensando, no notebook, acenando, pousando, escalando e sendo pego](docs/preview.png)
![Com música: o mesmo pet de fone roxo em cada pose, e a dancinha com notinhas](docs/preview-fone.png)

Todas as poses, com e sem fone, os balões, a bola e a plataforma: [docs/variantes.png](docs/variantes.png).
As folhas saem de `python tools/gerar_variantes.py` (precisa de Pillow), lendo `src/sprites.h` e `src/bichos.h`; rode de novo ao mexer em sprite ou balão.

Além do original, dá pra trocar o bicho pelo menu **Bichinho**: **gato**, sapo, **fantasminha**,
**pinguim**, **Bender** (o antigo robozinho, agora em versão Futurama com charuto aceso e fumaça,
cerveja, sono binário `0`/`1`, bordões sarcásticos no clique e arroto de fogo enquanto você digita ou
pelo menu **Arrotar fogo**), **gotinha**, o Chico (cachorro salsicha), **Gemini** (estrelinha de 4 cores),
**gatinho laranja** (malhado), a bola de basquete (de gorro de Natal), **capivara**, **Shih Tzu**,
**Jinbe** (homem-peixe de quimono, com cama, marmita, carta, soco e espreguiçada só dele) e o
**Dr. Domm**, um vilão caricato de máscara de metal, capuz e capa verde, que fala de si mesmo na
terceira pessoa. Os 10 bichos destacados acima (gato, fantasminha, pinguim, Bender, gotinha,
Gemini, gatinho laranja, capivara, Shih Tzu e Jinbe) usam sprites **HD** em ilustração 2D pintada
com o Motor HD v2. Todos fazem as mesmas coisas (o Dr. Domm voa parede acima em vez de escalar, voa
em vez de subir a escada de tábuas, enquanto você digita dispara o Raio Domm no lugar da cesta e,
pelo menu, luta contra o Tór, recebe a Chegada em Wakanda ou assiste à Cena do martelo); as poses de
cada um:
[gato](docs/variantes-gato.png), [sapo](docs/variantes-sapo.png),
[fantasminha](docs/variantes-fantasminha.png), [pinguim](docs/variantes-pinguim.png),
[Bender](docs/variantes-robozinho.png), [gotinha](docs/variantes-gotinha.png),
[Chico](docs/variantes-chico.png), [Gemini](docs/variantes-gemini.png),
[gatinho laranja](docs/variantes-gato-laranja.png), [basquete](docs/variantes-basquete.png), [Dr. Domm](docs/variantes-domm.png), [capivara](docs/variantes-capivara.png), [Shih Tzu](docs/variantes-shih-tzu.png), [Jinbe](docs/variantes-jinbe.png).

> **Projeto de fã, não oficial.** Inspirado no mascote do Claude Code, mas com personagem e sprites
> desenhados do zero. Não é afiliado, patrocinado nem endossado pela Anthropic. "Claude" e
> "Claude Code" são marcas da Anthropic. O bichinho Jinbe é homenagem de fã ao personagem de One Piece,
> que pertence aos seus donos; o desenho foi feito do zero.

## O que ele faz

- **Passeia sozinho:** em 8 de cada 10 decisões faz alguma coisa (anda, brinca, sobe plataformas,
  dança); no resto para ou senta. Cochila quando o PC fica 5 min sem uso, soltando letrinhas Z.
- **Usa as janelas como chão:** anda e pousa na borda de cima das janelas visíveis; se a janela
  embaixo dele some ou se move, ele cai até a próxima superfície. Janela maximizada não conta.
- **Clique:** sorteia uma animação: pensando (estrelinha girando e balão "Cerebrando…"), pulinho
  ou aceno.
- **Arrastar e arremessar:** pega pelo mouse; ao soltar ele voa na direção e na velocidade do
  movimento, quica nas bordas e pousa. O Dr. Domm não cai: fica voando um tempo antes de pousar (veja
  o voo dele, abaixo).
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
- **Raio Domm (só o Dr. Domm), no lugar da cesta:** ele se vira pro lado que tem tela livre na
  altura da mão (passa pro monitor vizinho se ele continua ali), ergue a manopla e carrega uma bola
  de energia verde que cresce e pulsa, e dispara um raio na horizontal, com rastro de faíscas, que
  explode numa chuva de faíscas no fim do alcance ou na borda da tela. O tranco empurra ele um
  pouquinho pra trás (só se atrás tiver chão), ele cruza os braços numa pausa dramática e carrega de
  novo, enquanto você digitar. Às vezes solta um bordão num balão ("Domm não erra!"; o primeiro
  disparo sempre fala). Parou de digitar: na carga ele larga na hora; com o raio no ar, espera a
  explosão. Depois volta ao que fazia (ao notebook, se o Claude estiver trabalhando). No clique, o
  balão dele é "Domm trama…" em vez de "Cerebrando…".
- **Luta contra o Tór (só o Dr. Domm), sob demanda:** só acontece quando você escolhe **Lutar agora**
  no menu; digitar nunca a dispara (digitando, é só o raio). O Tór (paródia baixinha de capacete
  alado, capa vermelha e martelo) chega voando, girando o martelo, para no ar de frente pro Domm e
  grita, num balão em cima dele: "Eu juro que você vai implorar pelo inferno antes que eu te mande
  pra lá!". Ergue o martelo cheio de raios azuis e brancos e, enquanto paira de martelo erguido,
  raios caem do céu na área de trabalho inteira (em todos os monitores). Ele avança com o martelo
  na frente e, no contato, os raios do céu somem: o Domm, de perfil e de capuz, ergue um dedo só e o
  martelo para encostado na ponta do indicador, com o Tór congelado no ar atrás dele e os raios
  estalando no contato. "O inferno responde a mim, pois eu sou Destino." Um peteleco (o único
  brilho verde da cena) manda o Tór girando pra longe, o Domm faz pose de vitória e volta ao normal.
  Com dois monitores lado a lado (encostados e na mesma escala), o Tór vem atravessando o outro
  monitor inteiro, desde a borda mais distante, passa pra tela do Domm e para ao lado dele (2 a
  2,5 s); o peteleco o manda girando de volta pelo mesmo caminho até sumir na mesma borda (1,5 a
  2 s). Uns 15 s no total. Com um monitor só, monitores empilhados ou de escala diferente, o Tór
  entra e sai pela borda do monitor do Domm, do lado com mais tela, uns 13 s. Cada balão fica no ar
  por 3,6 a 4 s. Os raios do céu não piscam a tela: não há clarão nem fundo escurecido, só os raios,
  e o desenho muda a cada ~130 ms, não a cada quadro. Sem espaço dos lados (o Tór precisa de uns
  190 px) ou acima dele (o Tór pairando mais o balão), ele solta um raio no lugar da luta. Digitar
  ou parar de digitar não muda a cena (ela vai até o fim, e depois, se você estiver digitando, volta
  ao raio); clique, arrastar, Desligar, trocar de bicho, mudança de monitor ou de resolução, dormir
  ou o Domm sair do lugar encerram a luta na hora.
- **Chegada em Wakanda (só o Dr. Domm), sob demanda:** só quando você escolhe **Chegada em Wakanda**
  no menu; digitar nunca a dispara. Um feixe de luz colorido desce do topo e bate no chão longe do
  Domm (no meio do outro monitor, com dois lado a lado; com um monitor só, na borda oposta), com
  impacto e muitos raios do céu nos monitores por 1 s. O Grut, o Tór de machado e o Roque aparecem no
  chão, virados pro Domm, e o feixe some. Numa pausa de 1,5 s o Roque dá um tiro pro alto e o Grut
  estica o galho. O Tór ergue o machado com um pulinho (os raios do céu voltam), voa rente por cima
  da cabeça do Domm, que se cobre com a capa, passa um pouco e volta pro grupo num arco alto. Um
  feixe mais largo desce, os três sobem dentro dele e somem no alto, e o Domm volta ao normal. Uns
  13 s, sem balões. Sem espaço pra cena, ele solta um raio no lugar. Nunca acontece junto com a luta.
  O feixe não tem branco puro e nada pisca a tela inteira. Encerram a cena as mesmas coisas que
  encerram a luta.
- **Cena do martelo (só o Dr. Domm), sob demanda:** só quando você escolhe **Cena do martelo** no
  menu; digitar nunca a dispara. Longe do Domm (no outro monitor, com dois lado a lado; com um
  monitor só, na ponta oposta), um portal roxo abre e saem o Tanus e o Tór brigando. Um soco joga o
  Tór num arco (o martelo voa da mão dele e cai mais longe) e o Tanus o prende no chão. O martelo
  treme, levanta girando, acerta o queixo do Tanus e volta num arco alto pra mão do Capitão Estrela,
  que chega correndo; o Tór, sentado, diz "Eu sabia!" (balão de 2 s). O Capitão troca golpes com o
  Tanus e ergue o martelo: raios do céu nos monitores por 1,2 s, alguns caindo no Tanus. Um soco do
  Tanus joga o Capitão pra trás, ele recua pra perto do Tór e o feixe da Chegada em Wakanda leva os
  dois pra cima. O Tanus ri pro Domm e volta pelo portal, que fecha. O Domm assiste de braços
  cruzados. Uns 20 s. Sem espaço pra cena, ele solta um raio no lugar. Nunca acontece junto com a
  luta nem com a Chegada em Wakanda; encerram a cena as mesmas coisas que encerram a luta.
- **Música:** quando sai som contínuo do PC ele põe fone e segue a vida normal (anda, escala, senta,
  digita), com uma dancinha e notinhas de vez em quando. Som curto (o "plim" de uma notificação)
  não conta, nem voz de chamada: com o microfone em uso (Teams, Zoom, navegador) o fone sai.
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
- **Voo do Dr. Domm, no lugar da escada:** ele não sobe tábuas (nenhuma aparece): decola na pose do
  voo parede acima, sobe 4 a 8 alturas dele (o que couber no monitor, com folga no topo), paira uns
  2 s derivando pro lado, sem sair do monitor, e desce flutuando devagar, sem cair, até pousar no
  que estiver embaixo: o chão, uma janela ou uma tábua sua. Uns 5 a 9 s no total. Se acima dele não
  houver pelo menos 2 alturas livres, não voa e sai andando. Começou a digitar, o Claude começou a
  trabalhar, mandaram dormir ou desligaram **Plataformas** no menu: ele desce na hora e, no chão, faz
  o que tiver de fazer (o raio, e a luta pedida no menu, só começam depois de pousar). Arrastar no
  ar pega na hora; clique no ar não faz nada, como em qualquer pulo. O item **Plataformas** do menu
  liga e desliga esse voo, o que ele faz sozinho.
- **Dr. Domm solto no ar:** arraste ele e solte longe do chão, e ele não cai: fica voando, na pose do
  voo, por um tempo sorteado de 3 a 10 s (outro sorteio a cada vez que você solta), derivando pro lado
  e subindo e descendo 1 pixel, e então desce flutuando até pousar no que estiver embaixo (o chão, uma
  janela ou uma tábua sua). Se você soltou com o mouse andando (arremessou), antes ele desliza nessa
  direção e freia até parar em 0,3 a 0,6 s, sem cair e sem sair das telas (encosta na borda; pra baixo,
  pousa no que encontrar). Solto encostado no chão, numa janela ou numa tábua, fica ali. Vale com
  **Plataformas** ligada ou desligada. No ar, valem as regras do voo de cima: digitar, o Claude
  começar a trabalhar, Dormir, **Lutar agora**, **Chegada em Wakanda** e **Cena do martelo** fazem ele
  descer (e o que foi
  pedido começa no chão); Desligar e trocar de bicho tiram ele do voo na hora; arrastar de novo pega,
  e solto, sorteia outro tempo; clique no ar não faz nada.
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
| Executável | ~300 KB, um arquivo só (com o ícone) |
| Memória privada | ~2 MB (mais uns 16 MB por 1 s, na luta do Dr. Domm com dois monitores Full HD, pros raios do céu) |
| CPU parado | 0%: o timer desliga e o processo só acorda pra decidir a próxima ação |
| CPU animando | timer de 10 fps; 30 fps só enquanto ele ou a bola está no ar (inclusive no voo do arremesso e no voo do Dr. Domm, que está sempre se mexendo) ou na mão, enquanto o raio do Dr. Domm voa e explode (a carga e a pausa ficam nos 10 fps) e, na luta, enquanto o Tór voa, na investida (com os raios do céu, que trocam de desenho a cada ~130 ms) e no impacto (as falas, o martelo erguido e o triunfo ficam nos 10 fps) |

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

Clique com o botão direito no bicho ou no ícone dele na bandeja do sistema (no ícone, o clique
esquerdo também serve) e abre a janela do pet, com tudo à vista. Escolhas e chaves valem na hora, ficam
salvas e a janela continua aberta; botão faz o que diz e fecha ela. Tab, setas e espaço também servem, e
Esc ou clicar fora fecha:

- **Desligar / Ligar:** Desligar esconde tudo (bicho, bola, tábuas, cesta, raio, Tór e balão), para os timers
  e passa a ignorar digitação, Claude Code e música; o processo continua aberto, só com o ícone
  cinza na bandeja ("Pixel Pet (desligado)"). Desligado, a janela tem só **Ligar** e **Fechar o pet** (e,
  com o Dr. Domm, o **Lutar agora**, a **Chegada em Wakanda** e a **Cena do martelo** cinza).
  Ligar traz ele de volta caindo de onde estava (ou no meio da tela do mouse, se abriu desligado),
  com as suas tábuas, e tudo volta a funcionar. Fica salvo: se fechar desligado, abre desligado.
  Com **Avisos** ligados, desligado ele guarda o que chegar: a dica do ícone conta quantos ("Pixel Pet (desligado): 2 avisos
  guardados"), reunião e lembrete também viram uma notificação do Windows, sem som, e clicar nela liga o pet
- **Lutar agora** (só com o Dr. Domm): o único jeito de ver a luta com o Tór. Começa na hora, sem
  digitar, com **Raio ao digitar** marcado ou não, e não para quando você começa ou
  para de digitar. Voando, ele desce e luta ao pousar; dormindo, acorda e luta; sem espaço pra cena,
  solta um raio no lugar. Fica cinza desligado ou com o raio, a luta, a Chegada em Wakanda ou a Cena
  do martelo em cena.
- **Chegada em Wakanda** (só com o Dr. Domm): o único jeito de ver a cena do feixe. Os mesmos casos
  do **Lutar agora**: começa na hora, voando ele desce e começa ao pousar, dormindo acorda, sem
  espaço solta um raio; cinza desligado ou com o raio, a luta, a Cena do martelo ou ela mesma em cena.
- **Cena do martelo** (só com o Dr. Domm): o único jeito de ver a cena do portal, do Tanus e do
  Capitão. Os mesmos casos do **Lutar agora**: começa na hora, voando ele desce e começa ao pousar,
  dormindo acorda, sem espaço solta um raio; cinza desligado ou com o raio ou outra cena em cena.
- **Dormir / Acordar**
- **Sentar / Levantar:** fica sentado até você clicar nele, arrastar ou mandar levantar
- **Standby (DVD) / Sair do standby:** quica pela tela como o logo do DVD antigo, na pose de parado, e o corpo muda de cor a cada batida na borda; um clique, o arrasto, Dormir ou o Claude trabalhando encerram
- **Escalar:** vai até a borda mais perto e sobe, mesmo com a escalada automática desligada
- **Chamar aqui:** traz o pet pra tela onde está o mouse
- **Criar plataforma:** uma tábua sua, embaixo do mouse (veja "Sua plataforma" acima)
- **Iniciar com o Windows:** em *Ações automáticas*. Liga o pet sozinho quando você entra no Windows (atalho na pasta Inicializar do seu usuário, sem
  administrador); desligar apaga o atalho. Vale pro `.exe` que está rodando: se você mover o arquivo, ligue de novo
- **Tamanho:** mini, pequeno, médio ou grande. Com uma skin sua, aparecem também o **−** e o **+**, que mudam só o desenho
  dela, de 10 em 10%, de 50 a 300%; cada skin guarda o seu
- **Bichinho:** o original ou um dos 14 bichos (10 deles em HD); troca na hora (no meio da cesta, do raio,
  do arroto ou da luta, ele cai de onde está e recomeça com a ação do bicho novo)
- **Skins suas, em PNG:** em **Minhas skins...**, cada subpasta com um `skin.ini` vira um bichinho
  a mais no menu. A skin muda só o desenho; as brincadeiras são as do original, e quem joga com você vê o original:

  ```ini
  [skin]
  nome=Meu bicho
  altura_px=290
  fps=10
  ritmo=8
  [parado]
  pasta=parado
  arquivo=parado_%03d.png
  quadros=4
  largura=366
  altura=305
  chao=304
  loop=1
  ```

  `altura_px=` é a altura do personagem em pé no PNG, `fps=` é 10 ou 20, `ritmo=` (opcional) é quantas de cada 10 decisões
  são de agir, `chao=` (opcional) é a linha dos pés, por padrão a última, `assento=` (opcional, no `sentado`) é a linha que
  encosta na superfície quando ele senta na borda, com as pernas penduradas, e
  `grade=LxA` (opcional) diz a altura na tela: `A` é em meios pixels do pet, e sem ela a skin sai do tamanho do Jinbe (38). Só o `parado` é obrigatório.
  Os outros papéis são `piscar`, `andar`, `correndo`, `sentado`, `espreguicar`, `pensando`, `trabalhando`, `pego`,
  `caindo`, `pouso`, `pulo`, `dormindo`, `cama`, `almoco`, `escalando`, `chutando`, `aceno`, `carta`, `soco`, `ouvindo` e
  `costas`; o que faltar usa outro parecido. `espelha=1` vira com a direção, `inicio=` é o número do primeiro arquivo e
  `fone_pasta=`/`fone_arquivo=` são a mesma pose de fone. PNG de até 2048 px e 8 MB, nomes sem acento nem espaço
  - **Balão arredondado**, opcional, também no `[skin]`: com `balao=suave`, os avisos, as respostas e o "pensando" saem num
    balão com as cores e a fonte da skin. Cada chave é opcional, e valor errado fica no padrão:

    ```ini
    balao=suave
    balao_fundo=#FFFFFF
    balao_borda=#333333
    balao_texto=#222222
    balao_destaque=#FF8000
    balao_destaque_px=4
    balao_raio=10
    balao_borda_px=1.5
    balao_fonte=Segoe UI
    balao_fonte_pt=9
    balao_fonte_arquivo=minha.ttf
    fala=250,70
    ```

    `balao_destaque=` põe uma faixa à esquerda, `balao_fonte_arquivo=` é um `.ttf` ou `.otf` na pasta da skin (o nome da
    família vai em `balao_fonte=`) e `fala=` é o ponto da boca no PNG do parado, onde encosta a ponta do balão
- **Agente de IA:** perguntas respondidas pelo [Claude Code](https://claude.com/claude-code) que você já tem instalado e
  logado; o pet não traz IA nenhuma nem guarda chave. Vem desligado. Cada pergunta gasta do seu plano do Claude
  - **Dois cliques pergunta à IA:** dois cliques no pet (ou Ctrl+Alt+J) abrem uma caixinha; Enter envia e a resposta
    vem no balão. As perguntas do mesmo dia continuam a conversa. "Me lembra amanhã às 10h de..." vira uma linha no
    seu `lembretes.md` e liga o aviso de lembretes. Resposta longa abre inteira no Bloco de Notas com um clique no balão
  - **Resumir e-mails novos com o Claude:** no lugar do assunto, uma frase com o que a pessoa quer. O remetente, o assunto
    e até 4 KB do texto vão pra Anthropic, então o pet pergunta antes de ligar; e-mail de empresa, veja se ela permite.
    O marcado como particular, pessoal ou confidencial, cifrado ou com restrição de uso, nunca vai; chegando vários juntos,
    sai só a lista de nomes
  - **OpenCode ou Codex no lugar do Claude Code:** as perguntas vão pra ele em vez do Claude Code, se você já tiver um dos dois
    instalado e logado; o resumo de e-mail continua no Claude. O que você pergunta vai pro provedor do modelo, que pode
    guardar ou usar o que recebe, então o pet confirma antes de trocar. Cada um tem a sua conversa do dia. Nenhum dos dois
    lê as `pastas=`. O Codex precisa ser uma versão recente (testado com a 0.177) e ainda lê o seu `AGENTS.md` global, se
    existir. O OpenCode roda sem a sua configuração dele (só o login vale) e, na primeira vez, baixa uns 40 MB pra
    `%LOCALAPPDATA%\pixel-pet\agente`
  - A IA só responde: não roda comando, não grava arquivo, não abre a internet e não lê o seu `CLAUDE.md`. Pra ela consultar
    arquivos, diga quais pastas. No `config.ini`, tudo opcional:

    ```ini
    [agente]
    pastas=C:\notas;D:\manuais
    nome=Claude
    modelo=sonnet
    modelo_email=haiku
    timeout_s=120
    claude=C:\outro\claude.exe
    motor=claude
    modelo_opencode=provedor/modelo
    modelo_codex=
    opencode=C:\outro\opencode.exe
    codex=C:\outro\codex.exe
    ```

    `pastas=` é o que as perguntas podem ler (sem ela, nada), `nome=` aparece na caixinha, e `claude=` só se ele não estiver
    em `~\.local\bin` nem no PATH (tem que ser `.exe`). `motor=` é `claude`, `opencode` ou `codex`; sem `modelo_*=`, vale o
    padrão de cada um. `opencode=` e `codex=` só se eles não estiverem no PATH nem na pasta do npm
- **Pets simultâneos:** até mais 3 bichos na tela, 4 com o principal, cada um com a sua janela no botão direito.
  Em **Pets na tela**, escolha o pet e, na grade de bichinhos, o bicho dele (ou **Desligado**). São todos do mesmo
  processo, e fechar o principal fecha todos
- **Câmeras:** abre (ou fecha) um cartão com a foto de agora de uma câmera pública de Vitória: Enseada
  (Clima ao Vivo, a cada minuto), Noroeste e Jabour (Windy, a cada 10 min). Arraste pra mover, puxe a
  borda pra redimensionar e feche no ✕; posição e tamanho ficam salvos. Sem internet, fica a última
  foto com "sem conexão"; sem uso do PC por 5 min, não baixa nada. Só o pet principal tem essa parte, e
  **Desligar** fecha os cartões
  - **Terceira Ponte:** um cartão com as 4 fotos das câmeras da Ceturb (a cada minuto) e o trânsito nos
    dois sentidos. Um clique alterna entre o completo e o de bolso, com duas linhas. O trânsito vem da
    Google Routes API e precisa de uma chave sua: ponha ela num arquivo de texto e o caminho dele em
    `[ponte] chave_arquivo=` no `config.ini`. Sem chave, o trânsito fica "sem dados" e as fotos funcionam
    igual. O pet para em 150 consultas por dia
  - **Olhar a janela agora:** aparece uma janela com cortinas no chão do pet, ele anda até ela e fica de costas
    olhando a foto de uma das câmeras por 20 s (ocupado ou no ar, ela espera até 20 s). Um clique ou
    arrastar o pet encerra. Precisa de espaço ao lado dele; sem foto ou sem espaço, nada aparece
  - **Olhar a janela**, nas ações automáticas: o mesmo, sozinho, a cada 5 a 40 min de uso do PC; vem desligado
- **Avisos:** balões ao lado do pet, cada tipo com a sua chave e todos desligados de fábrica. Clique fecha; com jogo,
  vídeo em tela cheia ou apresentação eles esperam, e de noite só aparecem os que têm hora ou são seus
  - **Sessão do Claude terminou:** quando um turno de 20 s ou mais acaba ("A, B e C terminaram!")
  - **Pausa a cada 1h30 de uso:** água e alongamento; 5 min longe do PC zeram a conta
  - **Recados de outros programas:** qualquer script avisa pelo pet gravando um `.txt` em UTF-8 na pasta
    `%LOCALAPPDATA%\pixel-pet\recados`: a primeira linha é o título, até 12 linhas depois. O pet lê, mostra e apaga
    o arquivo. Ex. no PowerShell:

    ```powershell
    "Backup", "Terminou sem falhas" | Set-Content -Encoding utf8 "$env:LOCALAPPDATA\pixel-pet\recados\backup.txt"
    ```
  - **Meus lembretes:** você escreve no `%LOCALAPPDATA%\pixel-pet\lembretes.md` (**Editar meus lembretes...**),
    um por linha, e o balão fica até o clique. Só com a data, avisa de manhã; sem data, nunca; `[x]` é feito. O pet
    só lê o arquivo (quem anota nele é você, ou o **Agente de IA** quando você pede), e um lembrete que venceu com ele fechado aparece quando abrir:

    ```markdown
    - [ ] 2026-12-31 10:00 — ligar pro dentista
    - [ ] 2026-12-31 — renovar o seguro
    ```

    Com os lembretes ligados, a janela mostra os do dia e os atrasados (até 4)
  - **Versículos do dia:** até 10 por dia, entre 8h e 18h, com pelo menos 30 min entre um e outro e sem repetir até
    acabar a lista. Já vêm com o pet, da Bíblia Livre: a cada 10, 5 saem dos mais conhecidos, 4 de Salmos, Provérbios,
    evangelhos e cartas, e 1 de qualquer livro. Genealogia, guerra e frase que não se entende sozinha ficam fora.
    Pra usar só os seus, escreva no `versiculos.txt` (**Usar os meus versículos...**): um por linha,
    `texto — Livro 1:2`.
    **Versículo de agora** mostra o próximo na hora
  - **Reuniões do Outlook** (1 h antes, 3 min antes e na hora) e **E-mails novos do Outlook** (remetente e assunto):
    só com o Outlook clássico aberto; o novo Outlook não deixa outro programa ler. O pet só lê, não grava nada disso em
    disco nem manda pra fora, a não ser que você ligue o resumo do **Agente de IA**. `[avisos] ignorar_remetentes=boletim,noreply@` no `config.ini` pula remetentes
  - **Vai chover** e **O ar piorou:** tempo e qualidade do ar de Vitória, do Google, com a mesma chave do trânsito da
    ponte (ou outra em `[clima] chave_arquivo=`). Um aviso por chuva e um quando o ar piora de cor; nada de noite. A
    chave também libera **Tempo e ar no rodapé**, em **Câmeras**. Só as coordenadas fixas da cidade saem daqui, com teto de
    100 consultas de tempo e 30 de ar por dia
- **Ações automáticas:** liga/desliga cada coisa que ele faz sozinho: andar, escalar a borda,
  plataformas, bola, dançar com música, dormir sozinho, reagir ao Claude Code, reagir a música e
  **cesta ao digitar** (ligado de fábrica; desligado, a digitação não muda nada). Com o
  Dr. Domm o item se chama **Raio ao digitar**; é a mesma opção, e liga e desliga só o
  raio da digitação (a luta é só pelo **Lutar agora**).
  O sorteio só escolhe entre as ligadas; desligando tudo, ele fica parado ou sentado.
  - **Cama e almoço:** das 22h às 6h ele dorme na cama e das 11h30 às 12h30 almoça, depois de
    1 min sem ninguém clicar nele. Um clique o tira de lá; música tocando adia a cama. Vem desligado
- **Fechar o pet:** encerra o processo de verdade (ligado ou desligado)

As escolhas ficam em `%LOCALAPPDATA%\pixel-pet\config.ini` (`arremessar`, `janela` e `ligado` entre elas).
Se a luta do Dr. Domm com o Tór travar, o pet a encerra sozinho em até ~26 s (a Chegada em Wakanda
em até ~24 s e a Cena do martelo em até ~33 s) e anota o estado, com o nome da cena, em
`%LOCALAPPDATA%\pixel-pet\luta-trava.log` (só aparece se isso acontecer).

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
o que fazia (a escada some, como no sinal do Claude) e arremessa quando voltar ao chão; voando (o
Dr. Domm), ele desce na hora e só começa depois de pousar. A cesta só
aparece onde cabe inteira na tela, com o arco, e onde o chão continua embaixo dela (na beira de uma
janela ou numa tábua estreita ele não arremessa e tenta de novo quando mudar de lugar).

O Raio Domm segue as mesmas prioridades. Ele não precisa de chão na frente (o raio passa por cima
de tudo, numa janela própria que não pega clique nem foco), só de tela livre na altura da mão: se
nenhum lado tiver pelo menos 24 pixels do sprite, ele não atira dali e tenta de novo quando mudar
de lugar. Clique com o raio no ar não faz nada; na carga ou na pausa, ele reage como sempre e
volta a atirar. As faíscas que caem param na altura dos pés dele, sem descer por cima da barra de
tarefas.

A luta com o Tór também tem janela própria (sem clique nem foco, fora da lista de chão), pequena,
que anda com o Tór a cada quadro, criada quando ele entra e destruída quando ele sai ou a cena
acaba, cortada na área de trabalho: só a do monitor do Domm quando o Tór entra pela borda (ele não
aparece no monitor do lado), ou a dos dois monitores na travessia; nunca fora das áreas de
trabalho. Os raios do céu têm outra janela (também sem clique nem foco), do tamanho da área de
trabalho de todos os monitores, que só existe durante a investida (1 s) e some no contato ou se a
cena for interrompida. Clique no Domm no meio da luta encerra a cena, e ele reage como sempre.

A Chegada em Wakanda usa janelas do mesmo tipo (sem clique nem foco, fora da lista de chão): uma pro
feixe, estreita e parada, e uma pequena pra cada um dos três, que anda com ele; todas criadas quando
aparecem e destruídas quando somem, no fim ou se a cena for interrompida. Os raios do céu usam a
mesma janela da luta, uma vez no impacto e outra com o machado erguido.

A Cena do martelo também: uma janela pequena pra cada ator (portal, Tór, Tanus, Capitão e martelo),
que anda com ele, criadas no começo da cena e destruídas no fim ou se ela for interrompida; o balão do
"Eu sabia!" vai na janela do Tór. O feixe e os raios do céu usam as mesmas janelas da Chegada em
Wakanda e da luta.

## Como o código é organizado

| Arquivo | Papel |
|---|---|
| `src/pet.c`, `src/pet.h` | Lógica pura, sem Win32: estados, física, escolha de superfície, telas, detectores de música e de digitação, arremesso, raio (inclusive o desenho dele em grade de letras) e a quebra de linha dos balões |
| `src/cenas.c` | Lógica pura das cenas do Dr. Domm: luta com o Tór, raios do céu, Chegada em Wakanda, Cena do martelo e o Lutar agora (fases, caminhos da travessia e da investida, desenho dos raios e do feixe em grades de letras). `src/pet_interno.h` é o que ele divide com o `pet.c` |
| `src/main.c` | Janela layered, render, timers, mouse, leitura do pico de áudio e da digitação, janelas da cesta e do raio, balões |
| `src/cenas_tela.c` | Janelas das cenas do Dr. Domm (luta, raios do céu, feixe, atores da Wakanda e do martelo). É incluído pelo `main.c` (usa os `static` dele), não compila sozinho |
| `src/claude_sinal.c`, `src/rede_tela.c`, `src/menu.c`, `src/config_tela.c`, `src/camera_tela.c`, `src/casa_tela.c`, `src/ponte_tela.c` | Pedaços do `main.c`, incluídos por ele do mesmo jeito: hook e sinal do Claude Code; pets em dupla, vizinhos e bombinha; bandeja e menu; janela do pet; widgets das câmeras |
| `src/ponte.c`, `src/ponte_net.c` | Terceira Ponte: a lógica pura (resposta do Google, trechos, cota, agenda, geometria) e a rede numa thread; a chave é lida na hora e apagada da memória depois |
| `src/avisos.c`, `src/lembretes_md.c`, `src/versiculos.c`, `src/outlook.c`, `src/clima.c` | Avisos, só a lógica pura: fila e prioridade, textos, e o que cada fonte avisa. O balão fica no `src/avisos_tela.c`, e cada fonte tem o seu `*_tela.c` |
| `src/biblia.c`, `src/biblia.bin` | Versículos que vêm com o pet e o sorteio deles; o `.bin` sai do `tools/gerar_biblia.py` (o build não roda Python) |
| `src/agente.c`, `src/cli_proc.c` | Agente de IA: linha de comando, prompts e leitura da resposta (lógica pura), e o processo escondido do `claude.exe`, `opencode.exe` ou `codex.exe`. A caixinha e o balão ficam no `src/agente_tela.c` |
| `src/outlook_net.c` | Leitura do Outlook por COM, numa thread; `tests/outlook_falso.c` é um Outlook de mentira pros testes |
| `src/camera.c`, `src/camera_net.c` | Câmeras: a lógica pura (URL da foto, validade, geometria do widget e da janela de casa, fases e sorteio dela) e o download numa thread (WinHTTP, JPEG pelo WIC) |
| `src/skin.c`, `src/balao.c` | Skins em PNG do usuário: o `skin.ini`, os quadros e o balão arredondado (a parte com janela fica no `src/balao_tela.c`) |
| `src/sprites.h` | Quadros em texto (um caractere por pixel) e paleta |
| `src/versao.c`, `src/atualizar.c` | Versão gravada no build e atualização automática (WinHTTP, SHA-256, troca do exe) |
| `tools/gerar_original.mjs` | Gera `src/original_anim.h` (commitado): o Original abrindo o notebook, bocejando e dormindo, e dançando |
| `tools/gerar_bichos.mjs` | Gera `src/bichos.h` (commitado; o build não roda Node) com as regras comuns: as poses derivadas de cada bicho, fone, notebook, vôlei, ação de digitação, balão do clique e bordões |
| `tools/bichos/*.mjs` | Um arquivo por bicho (desenho base, poses à mão, paleta); `index.mjs` diz a ordem do menu e `comum.mjs` tem os helpers de desenho |
| `tools/cenas/*.mjs` | Atores das cenas do Dr. Domm, que não são bichos: luta (Tór e falas), Chegada em Wakanda e Cena do martelo |
| `tools/gerar_icone.c` | Gera o `.ico` do exe a partir do sprite, no build |
| `tests/test_pet.c` | Testes da lógica (`.\build.ps1 test`) |

## Licença

[GPL-3.0](LICENSE).

Os versículos são da **Bíblia Livre**, © Diego Santos, Mario Sérgio e Marco Teles
([site](http://sites.google.com/site/biblialivre/)), sob
[CC BY 3.0 BR](http://creativecommons.org/licenses/by/3.0/br/), com uma seleção dos versículos e sem os colchetes e
os títulos dos salmos.
