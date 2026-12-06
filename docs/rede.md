# Pets conversando entre si — protocolo e modelo de ameaças

Status: **em implementação**. Pronto: codec e selo (`src/rede.c`), relay (`servidor/`) e cliente com o boneco do colega (`src/rede_cli.c`). Como o repositório é público, o protocolo também é:
a segurança não pode depender de ninguém desconhecer o código.

## Objetivo

Dois amigos, cada um no seu PC, e **os dois pets aparecem nos dois PCs**. Na sua tela ficam o seu
pet (real) e o do colega (um boneco comandado pela rede); na dele é igual. Daí saem as brincadeiras:
seguir um ao outro, bola de futebol, vôlei e um jogo de bombinha. **Só diversão**: a rede nunca
carrega dado do usuário.

## Como funciona

- **Boneco do colega:** desenhado com o bicho que ele escolheu, a partir de estado e posição em
  fração da tela. Parado, andando ou sentado, gruda no chão da sua tela. Pego, pulando ou caindo,
  usa a altura que ele mandou, então se ele levanta o pet dele, o boneco levanta aqui também.
  É transparente ao clique, e ninguém pega o pet do outro.
- **Bola compartilhada:** uma só, nas duas telas, e só aparece se cada um estiver com "Bola" ligada.
  O *dono* é quem chutou ou pegou por último (sem ninguém, o menor slot presente) e só ele transmite:
  ~15/s em movimento, ~1/s parada. Quem recebe adota posição (fração da área de trabalho) e
  velocidade (1/16 de diâmetro por tick) e segue a física local entre as mensagens. Chute é detectado
  pela transição do pet para "chutando" com a bola.
- **Bombinha (jogo por turnos):** menu *Pets em dupla > Jogar bombinha* (cada um liga o seu; só
  aparece conectado). Na sua vez, arraste a partir do pet e solte: a direção e o tamanho do arrasto
  viram a velocidade da bomba (5 px por unidade, de -64 a 64; arrasto curto cancela). O vento (-10 a 10,
  em "km/h" = 3x) muda a cada turno e aparece no painel do topo. Só o *tiro* trafega: mensagem `TIRO`
  com a origem (pés de quem atirou), a velocidade e o vento (`acao` = vento + 10).
  Os dois PCs simulam o mesmo arco em coordenadas relativas (`src/bomba.c`: gravidade, vento e
  elipse de acerto fixos). Quem decide o acerto é o PC do alvo; o atirador vê a bomba terminar no
  boneco do colega, e o pet alvo ganha estrelinhas e dorme 3 s. Nada força isso no pet de fora:
  sem "Jogar bombinha" ligado o tiro é ignorado.
  Regras de turno (`Jogo`): depois de atirar espera o colega; cada colega só atira de novo depois de
  mim (e no mínimo 800 ms entre tiros); sem resposta em 20 s o tiro é liberado; quem sai ou entra
  recomeça do zero. O arco é desenhado numa janela transparente sobre a tela principal, sem clique.
  **Solo:** *Bombinha sozinho (contra o robô)* funciona sem rede. O robô (`bot_mirar` em `bomba.c`)
  resolve a velocidade que faz a bomba cair no seu pet e erra de propósito até 3 unidades; fica longe de
  você, dorme 3 s quando é acertado e o painel mostra o placar. Não manda nada pela rede.
  **Explosão:** clarão, bola de fogo irregular, onda de choque, faíscas com gravidade e fumaça, tudo
  desenhado na mesma janela transparente (26 quadros a 30 fps).

## Roteiro

| # | Entrega | Estado |
|---|---|---|
| 1 | codec da mensagem + relay com sala por convite | feito |
| 2 | cliente: conexão (`winhttp`), convite no menu, boneco do colega na tela | feito |
| 3 | convite com segredo e mensagens seladas (HMAC) | feito |
| 4 | bola compartilhada e chute | feito |
| 5 | seguir um ao outro (pet visita o colega e acena) | feito |
| 6 | bombinha (mira com o mouse, vento, tiro pela rede, tonto) | feito |
| 7 | vôlei (animação nova de pulo e cortada) | a fazer |
| 8 | LAN por UDP, só com assinatura | opcional |

## Princípios

1. **Sem segredo no exe.** Nenhum token, chave ou senha embutida. Qualquer um pode escrever um
   cliente falso, então o servidor e os peers tratam todo cliente como não confiável.
2. **Opt-in.** Desligado por padrão, ligado por item de menu. Nada sai do PC antes disso.
3. **Remoto só sugere.** Mensagem recebida vira, no máximo, uma *sugestão de estado* que o pet
   local decide aceitar. Não existe mensagem que execute, abra, baixe ou grave algo.
4. **Nada de conteúdo.** Nunca se recebe imagem, sprite, arquivo, URL ou texto livre. O desenho
   do pet remoto vem sempre dos sprites locais, a partir de um índice.
5. **Privacidade por construção.** Não trafegam: título ou nome de janela, processo, música,
   estado do Claude Code, nome de usuário ou da máquina, caminho de arquivo. Só vai estado
   genérico (ver abaixo).

## Mensagem

Binária, tamanho fixo (38 bytes com o selo), little-endian. O receptor confere o tamanho e o selo
**antes** de ler qualquer campo e descarta o resto em silêncio.

```
offset  tam  campo
0       1    versao      (1)
1       1    tipo        (0=estado, 1=bola, 2=tchau, 3=tiro)
2       1    slot        (0..3: o de quem mandou; tem que bater com o que o relay diz)
3       1    reservado   (0; descarta se diferente)
4       4    seq         (cresce a cada mensagem do emissor)
8       1    bicho       (índice; valida contra N_BICHOS)
9       1    acao        (enum de whitelist, ver abaixo)
10      2    x_rel       (0..10000, fração da largura da tela)
12      2    y_rel       (0..10000, fração da altura da tela)
14      2    vx          (px/tick, com sinal, limitado)
16      2    vy
18      4    ts_ms       (relógio do emissor, só pra ordenar/descartar velhas)
22      16   selo        (HMAC-SHA256(segredo, sala || 22 bytes acima), cortado em 16 bytes)
```

- Posição em **fração da tela**, não em pixel: as telas dos peers têm tamanhos diferentes.
- `acao` aceita só: parado, andando, sentado, dormindo, dançando, acenando, correndo, chutando, pego,
  no ar. Valor fora da lista = descarta a mensagem inteira.
  Não saem do processo: `E_TRABALHANDO` (revelaria que o Claude está em uso) e `E_OUVINDO` (revelaria
  a música). Por isso o emissor **não** manda `dançando`, que só acontece com música tocando; o
  receptor aceita o valor, mas ele só sai se o usuário ligar essa opção.
- Todo número é validado contra o intervalo (`x_rel` e `y_rel` de 0 a 10000, `vx` e `vy` de -64 a 64).
  Fora dele, a mensagem inteira é descartada, e o que passa recodifica byte a byte igual (testado com fuzz).
- `seq` menor ou igual ao último visto daquele peer = descarta (anti-replay e reordenação).

## Modelo de ameaças

| Ameaça | Mitigação |
|---|---|
| Pacote malformado explora o parser (C, memória) | tamanho fixo, checa tamanho antes de ler, sem ponteiro nem tamanho vindo da rede, sem string, fuzz test do parser no CI, `-fstack-protector` |
| Peer falso se passa por amigo | só quem tem o convite tem o segredo; mensagem sem selo válido é descartada antes de qualquer outra checagem |
| Adivinhar sala alheia | código de convite com 128 bits ou mais, nunca nome escolhido |
| Replay de mensagem antiga | `seq` monotônico por peer; o selo amarra a mensagem à sala e o `slot` vai dentro dele, então não dá pra reaproveitar a de um peer como se fosse de outro |
| Flood de mensagens (DoS no cliente) | limite de taxa por peer (60 msg/s, no cliente e no relay), descarta o excesso, desconecta reincidente |
| Peer manda o pet fazer algo ruim | não existe comando; só estados da whitelist, e o pet local decide |
| Vazamento de atividade do usuário | campos proibidos (princípio 5), revisão obrigatória em PR que mexa no protocolo |
| Vazamento de IP (dado pessoal, LGPD) | aviso no opt-in; relay sem log de IP; só entre quem trocou convite |
| Relay malicioso ou comprometido | só vê estado genérico; não tem o segredo (vai depois do `#`, que nunca sai do PC), então não forja nem troca o `slot` de ninguém; é self-hostable, quem não confia sobe o seu |
| Atacante na LAN (UDP, opcional) | só aceita mensagem assinada de peer conhecido; desliga em rede pública |
| Peer incomoda o usuário | bloquear peer no menu, limite de peers por sala (4), timeout de quem some |

## Relay (`servidor/`)

Burro de propósito: não interpreta a mensagem, não guarda nada e não loga IP. Node + `ws`.

- Conexão: `ws://host/?sala=<32 hex>` (o código tem 128 bits, só quem recebeu o convite acha a sala).
  Código fora do formato = 400; sala cheia = 409; relay lotado = 503.
- Quadros do relay pro cliente, todos binários:

  | primeiro byte | conteúdo |
  |---|---|
  | 0 dado | `[0, slot, ...38 bytes]`, repassado aos outros da sala (nunca ecoa pra quem mandou) |
  | 1 entrou | `[1, slot]` |
  | 2 saiu | `[2, slot]` |
  | 3 bem-vindo | `[3, meu_slot]`, o primeiro quadro que o cliente recebe |

- O cliente manda só o pacote selado (38 bytes). Tamanho errado fecha a conexão (1009), texto fecha (1003)
  e passar de 60 msg/s fecha (1008). Máximo de 4 peers por sala; sala vazia some.
- Sem resposta ao ping a cada 30 s a conexão cai. Cliente lento (buffer cheio) é pulado, não trava a sala.
- TLS fica por conta de um proxy na frente (Caddy ou nginx), pra o pet usar `wss://`. O relay só
  ouve em `127.0.0.1` por padrão (`HOST` e `PORT` por variável de ambiente).
- O `slot` vem do relay, mas o `slot` de quem mandou também vai dentro da parte selada: o receptor
  descarta se os dois não baterem.

## Cliente (internet)

Já funciona: menu **Pets em dupla** com *Criar convite*, *Entrar com o convite copiado* e *Desconectar*.

- O convite é a URL completa, `wss://host/?sala=<32 hex>#<32 hex>` (`ws://` só pra `127.0.0.1` e
  `localhost`). O que vem depois do `#` é o **segredo da sala**: nunca vai pra rede, o relay não o
  conhece, e quem tem o convite tem a chave, então só se manda pra quem vai entrar. Quem entra vê o
  endereço e confirma antes de conectar, porque o convite escolhe pra onde o pet conecta e o IP fica
  visível pra esse servidor.
- O relay vem do `config.ini` (`[rede]`, `relay=ws://127.0.0.1:8080` por padrão). Nada conecta sozinho:
  só depois de *Criar* ou *Entrar*, e não reconecta ao reabrir o pet.
- Conexão, parser e fila rodam numa thread própria; a janela só recebe um aviso. Cair a conexão
  desliga tudo e some com os bonecos.
- O estado do pet sai uns 15 vezes por segundo, só enquanto há alguém na sala. O boneco do colega
  some se ficar 10 s sem mensagem.

### Como testar sem um amigo

```
cd servidor && npm install && node relay.mjs            # relay em 127.0.0.1:8080
# no pet: Pets em dupla > Criar convite; depois, com o convite copiado:
node pet-falso.mjs "<convite>" 3                          # finge um colega (bicho 3) andando, levantado e dormindo
node intruso.mjs "<convite>"                              # entra sem o segredo; o pet tem que ignorar
```

### Na mesma rede (sem hospedagem)

Menu **Pets em dupla > Criar sala neste PC (mesma rede)**: o próprio pet vira o servidor da sala
(`src/rede_srv.c`, mesmo protocolo do relay em Node), escolhe uma porta livre, descobre o IP da rede
local e já copia o convite pronto (`ws://192.168.x.x:porta/?sala=...#segredo`). Quem entra usa
*Entrar com o convite copiado*. Nada de config nem comando.

- Na primeira vez o Windows pergunta sobre o firewall: é preciso permitir (a rede precisa estar marcada
  como privada, ou marcar "Redes públicas" no aviso).
- O servidor atende só a sala do convite, só aceita IP de rede local (10/8, 172.16/12, 192.168/16, 127/8),
  no máximo 4 pets e 8 conexões, 60 msg/s por pet, e só quadros binários de 38 bytes. Para ao desconectar.
- O cliente aceita `ws://` sem TLS apenas para `127.0.0.1`, `localhost` e IPv4 privado literal; qualquer
  outro host exige `wss://`. O selo HMAC vale igual; só o conteúdo (posição de pet e bola) trafega sem cifra.
- Pela internet ainda precisa de um relay com `wss://` (menu *Criar convite em servidor externo*, com
  `[rede] relay=` no `config.ini`).

### Ainda não tem

- Padrão oficial do relay (hoje o padrão é a própria máquina).
- Revogar ou expirar convite: hoje o convite vale enquanto alguém usar aquela sala; pra "trocar a chave", crie outro.
- Distinguir um amigo do outro dentro da sala: todo mundo que tem o convite tem a mesma chave, então um
  amigo poderia se passar por outro. Aceitável entre amigos; chave por pessoa fica pra depois, se precisar.

## Fora de escopo

Chat, nomes, avatares customizados, troca de arquivo, voz, pegar o pet do outro com o mouse. Não entram: cada um deles abriria
exatamente a superfície que este desenho evita.

## Checklist de PR que mexe na rede

- [ ] Algum campo novo carrega dado do usuário? Se sim, não entra.
- [ ] O tamanho continua fixo e checado antes da leitura?
- [ ] Todo valor novo tem limite e whitelist?
- [ ] O fuzz test cobre o campo novo?
- [ ] O padrão continua desligado?
