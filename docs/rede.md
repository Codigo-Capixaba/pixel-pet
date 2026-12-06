# Pets conversando entre si — protocolo e modelo de ameaças

Status: **proposta**, nada implementado. Como o repositório é público, o protocolo também é:
a segurança não pode depender de ninguém desconhecer o código.

## Objetivo

Pets de instâncias diferentes se enxergam e interagem (visitar, passar a bola, dançar junto,
dormir junto). **Só diversão**: a rede nunca carrega dado do usuário.

## Fases

| Fase | Alcance | Transporte | Superfície de ataque |
|---|---|---|---|
| 1 | mesmo PC | named pipe local, ACL só pro usuário atual | mínima |
| 2 | internet, entre amigos | relay WebSocket sobre TLS, convite + mensagens assinadas | média |
| 3 | mesma rede (opcional) | UDP, só com assinatura | alta, nunca em rede pública |

A fase 1 valida o protocolo antes de qualquer exposição na rede. As fases 2 e 3 reaproveitam
as mesmas mensagens.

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

Binária, tamanho fixo, little-endian. O receptor confere o tamanho **antes** de ler qualquer campo
e descarta o resto em silêncio.

```
offset  tam  campo
0       1    versao      (1)
1       1    tipo        (0=estado, 1=bola, 2=tchau)
2       2    reservado   (0; descarta se diferente)
4       4    seq         (cresce a cada mensagem do emissor)
8       1    bicho       (índice; valida contra N_BICHOS)
9       1    acao        (enum de whitelist, ver abaixo)
10      2    x_rel       (0..10000, fração da largura da tela)
12      2    y_rel       (0..10000, fração da altura da tela)
14      2    vx          (px/tick, com sinal, limitado)
16      2    vy
18      4    ts_ms       (relógio do emissor, só pra ordenar/descartar velhas)
22      ...  assinatura  (fase 2 e 3: ECDSA P-256 sobre os 22 bytes acima + id da sala)
```

- Posição em **fração da tela**, não em pixel: as telas dos peers têm tamanhos diferentes.
- `acao` aceita só: parado, andando, sentado, dormindo, dançando, acenando, correndo, chutando.
  Valor fora da lista = descarta a mensagem inteira. Estados internos (`E_PEGO`, `E_CAINDO`,
  `E_TRABALHANDO`) **não saem do processo**: `E_TRABALHANDO` revelaria que o Claude está em uso.
- Todo número é limitado (clamp) ao intervalo válido antes de usar.
- `seq` menor ou igual ao último visto daquele peer = descarta (anti-replay e reordenação).

## Modelo de ameaças

| Ameaça | Mitigação |
|---|---|
| Pacote malformado explora o parser (C, memória) | tamanho fixo, checa tamanho antes de ler, sem ponteiro nem tamanho vindo da rede, sem string, fuzz test do parser no CI, `-fstack-protector` |
| Peer falso se passa por amigo | convite aleatório e assinatura por instalação; fingerprint confirmado na conversa entre os amigos |
| Adivinhar sala alheia | código de convite com 128 bits ou mais, nunca nome escolhido |
| Replay de mensagem antiga | `seq` monotônico por peer + janela de `ts_ms` |
| Flood de mensagens (DoS no cliente) | limite de taxa por peer (ex.: 30 msg/s), descarta o excesso, desconecta reincidente |
| Peer manda o pet fazer algo ruim | não existe comando; só estados da whitelist, e o pet local decide |
| Vazamento de atividade do usuário | campos proibidos (princípio 5), revisão obrigatória em PR que mexa no protocolo |
| Vazamento de IP (dado pessoal, LGPD) | aviso no opt-in; relay sem log persistente de IP; fase 2 só entre quem trocou convite |
| Relay malicioso ou comprometido | só vê estado genérico; não consegue forjar mensagem (assinada); é self-hostable, quem não confia sobe o seu |
| Atacante na LAN (fase 3) | só aceita mensagem assinada de peer conhecido; desliga em rede pública |
| Peer incomoda o usuário | bloquear peer no menu, limite de peers por sala (4), timeout de quem some |

## Fase 1 — detalhes (mesmo PC)

- Named pipe `\\.\pipe\pixel-pet-<sid-do-usuário>` com ACL só pro usuário atual (outros usuários
  do mesmo Windows não conectam).
- `PIPE_REJECT_REMOTE_CLIENTS` ligado: nunca aceita conexão de outra máquina.
- A primeira instância vira a "sala"; as demais conectam e trocam as mensagens acima.
- Sem assinatura na fase 1: o canal já é restrito ao usuário. A assinatura entra na fase 2.

## Fase 2 — detalhes (internet)

- Cada instalação gera um par de chaves ECDSA P-256 na primeira vez (`bcrypt`, já linkado) e
  guarda a privada no perfil do usuário. A pública é o id do peer.
- Convite: código aleatório de 128 bits, mostrado no menu e passado pelo próprio usuário.
  Expira e pode ser revogado.
- Relay: WebSocket sobre TLS (`winhttp`, já usado no auto-update). Servidor sem estado persistente,
  com limite de tamanho (mensagem fixa), taxa por conexão, peers por sala e salas por IP.
- Endereço do relay configurável no `config.ini`, com um padrão oficial; o código do servidor
  fica no repositório pra qualquer um subir o seu.

## Fora de escopo

Chat, nomes, avatares customizados, troca de arquivo, voz. Não entram: cada um deles abriria
exatamente a superfície que este desenho evita.

## Checklist de PR que mexe na rede

- [ ] Algum campo novo carrega dado do usuário? Se sim, não entra.
- [ ] O tamanho continua fixo e checado antes da leitura?
- [ ] Todo valor novo tem limite e whitelist?
- [ ] O fuzz test cobre o campo novo?
- [ ] O padrão continua desligado?
