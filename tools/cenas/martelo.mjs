// Cena do martelo (Dr. Domm): atores, martelo e portal. Não são bichos.
import { TOR, TOR_ERGUE_BASE } from './luta.mjs';
import { W, espelhar, girar90, por, vazio } from '../bichos/comum.mjs';

// Tanus, paródia própria de vilão gigante de quadrinho (não é bicho). Maior que os outros: 30x24, no mesmo tamanho
// de pixel (não ampliar na integração). Capacete dourado com abas que sobem dos lados, rosto roxo de testa pesada e
// queixo grande com dois sulcos verticais, ombreiras e peitoral dourados por cima da armadura azul-escura, cinto
// dourado, botas douradas e uma luva dourada grande na mão da frente (a da direita) com 6 pedrinhas de 1 pixel:
// roxa no dorso, azul no polegar e vermelha, laranja, amarela e verde nos nós dos dedos (entre elas o dourado escuro
// j, pra cada pedra se destacar). Letras: D contorno, K/W olhos e dentes, U/u pele roxa e sulco, I/J/j ouro (brilho,
// meio, sombra), N/n armadura, e as pedras V vermelha, F laranja, i amarela, v verde, c azul, X roxa.
export const TANUS_CORES = {
  D: 0x1E1530, K: 0x120C1A, W: 0xFFFFFF, U: 0x9472B8, u: 0x624790,
  I: 0xFFE07A, J: 0xE0A830, j: 0x9C6A18, N: 0x2B3A7A, n: 0x182452,
  V: 0xE8383D, F: 0xFF8C1A, i: 0xF8F43A, v: 0x3FD15A, c: 0x3A8BFF, X: 0xC04BE8,
};
// cabeça (16x10): capacete e rosto; o queixo (10x3) vai à parte pras poses em que a cabeça muda de lugar
export const TN_CAB = [
  '.D..DDDDDDDD..D.',
  'DJD.DJJIIJJD.DJD',
  'DJJDJIJJJJJJDJJD',
  'DjJJIJJJJJJJJJjD',
  'DjJDDDDDDDDDDJjD',
  'DJJuuUUUUUUuuJJD',
  'DJjUuKKuuKKuUjJD',
  'DJjUUWKUUWKUUjJD',
  'DjjUUUUuuUUUUjjD',
  '.DjUUuuuuuuUUjD.',
];
export const TN_QUEIXO = ['DUUuUUuUUD', '.DUuUUuUD.', '..DDDDDD..'];
export const TN_OMBRO = ['..DDDDD.', '.DJIIJJD', 'DJIJJJjD', 'DJJJJjjD', 'DjjjjjjD', '.DDDDDD.'];
// luva pendurada (9x7): punho, dorso com a pedra roxa, polegar com a azul, os 4 nós com as outras, dedos
export const TN_LUVA = ['DIJJJJJjD', 'DjjjjjjjD', 'DJJJXJJjD', 'DcJJJJJjD', 'DVjFjijvD', 'DJJJJJJjD', '.DDDDDDD.'];
export const TN_LUVA_CIMA = [...TN_LUVA].reverse();                              // dedos pra cima (defesa, armando o soco)
export const TN_LUVA_SOCO = girar90(girar90(girar90(TN_LUVA)));                  // 7x9, os nós (pedras) virados pra direita
// corpo de pé sem o braço da luva (28 colunas; o quadro tem 30 e ele entra na coluna 1)
export const TN_CORPO = [
  '.......D..DDDDDDDD..D.......',
  '......DJD.DJJIIJJD.DJD......',
  '......DJJDJIJJJJJJDJJD......',
  '......DjJJIJJJJJJJJJjD......',
  '......DjJDDDDDDDDDDJjD......',
  '......DJJuuUUUUUUuuJJD......',
  '......DJjUuKKuuKKuUjJD......',
  '......DJjUUWKUUWKUUjJD......',
  '......DjjUUUUuuUUUUjjD......',
  '.......DjUUuuuuuuUUjD.......',
  '..DDDDDNNDUUuUUuUUDNNDDDDD..',
  '.DJIIJJDNNDUuUUuUDNNDJJIIJD.',
  'DJIJJJjDNJJDDDDDDJJNDjJJJIJD',
  'DJJJJjjDNJIJJJJJJJjNDjjJJJJD',
  'DjjjjjjDNjJJJJJJJJjNDjjjjjjD',
  '.DNNNnDDNNjjjjjjjjNNDDDDDDD.',
  '.DNNNnDDNNNNNNNNNNNND.......',
  '.DNNNnDDjJJJJIIJJJJjD.......',
  '.DUUUuDDNNNNnDDnNNNND.......',
  '.DUUUuDDNNNnD..DnNNND.......',
  '..DDDD.DNNNnD..DnNNND.......',
  '.......DJIJjD..DJIJjD.......',
  '.......DJJJjD..DJJJjD.......',
  '.......DDDDDD..DDDDDD.......',
];
export const tn = (q, dx = 1) => por(vazio(30, 24), q, dx, 0);
// troca as 10 colunas do rosto (9-18 do TN_CORPO) nas linhas dadas
export const tn_rosto = (q, linhas) => q.map((l, y) => (linhas[y] ? l.slice(0, 9) + linhas[y] + l.slice(19) : l));
export const TANUS_PARADO = tn(por(por(TN_CORPO, ['DDnNNND'], 20, 15), TN_LUVA, 19, 16));
// empurrando o cabo do machado (o Tór preso no TORC_PRESO*): curvado, a cabeça afundada entre as ombreiras, dentes
// trincados, a luva espalmada por cima do cabo e a mão roxa logo atrás. A base da luva (contorno) fica na linha 17
// no 1 e na 18 no 2, colada no cabo do TORC_PRESO1/2 (linha 10/11 dele) quando os pés dos dois estão no mesmo chão;
// o TORC fica 23 pixels à direita do quadro do Tanus. No 2 tudo desce 1 linha e os olhos fecham com a força.
export const tn_empurra = (olhos, dy) => {
  let q = vazio(30, 24);
  q = por(q, [
    '......DDDDDDDDDDDD..........',
    '.....DNNNNNNNNNNNNND........',
    '....DNNNNNNNNNNNNNNND.......',
    '....DNNNNNNNNNNNNNNND.......',
    ...Array(7).fill('...DNNNNNNNNNNNNNNNNND......'),
    '...DjJJJJJIIJJJJJJJjD.......',
    '...DNNNNNNnDDDnNNNNND.......',
    '..DNNNNnD.......DnNNND......',
    '.DNNNnD..........DnNNND.....',
    '.DJIJjD...........DJIJjD....',
    '.DJJJjD...........DJJJjD....',
    '.DDDDDD...........DDDDDD....',
  ], 0, 6);
  q = por(q, TN_OMBRO, 0, 4 + dy);
  q = por(q, espelhar(TN_OMBRO), 17, 4 + dy);
  q = por(q, TN_CAB.map((l, y) => (y === 9 ? '.DjUKWWWWWWKUjD.' : y === 6 ? `DJj${olhos}jJD` : l)), 4, 6 + dy);
  q = por(q, TN_QUEIXO, 7, 16 + dy);
  q = por(q, ['DNNNND', 'DNNNND', 'DNNNND', 'DNNNND'].slice(0, 3 + dy), 20, 9 + dy);
  q = por(q, ['DDD', 'DUU', 'DUU', 'DDD'], 16, 14 + dy);
  return por(q, TN_LUVA, 19, 11 + dy);
};
export const TANUS_EMPURRA1 = tn_empurra('UuKKuuKKuU', 0);
export const TANUS_EMPURRA2 = tn_empurra('UuDDuuDDuU', 1);
// atingido pelo martelo: jogado pra trás (a cabeça vai pra esquerda, o pé da frente sai do chão), olhos apertados,
// boca aberta, a luva voando pra cima e o estalo branco do golpe no queixo
export const TANUS_ATINGIDO = (() => {
  let q = vazio(30, 24);
  q = por(q, [
    '.......DjJJJJIIJJJJjD.........',
    '.......DNNNNNNNNNNNNND........',
    '........DNNNNnDDnNNNNNDD......',
    '.........DNNNnD..DnNNNNNDD....',
    '.........DNNNnD...DDnNNNDJD...',
    '........DJIJjD......DDDJIJD...',
    '........DJJJjD........DJJjD...',
    '........DDDDDD.........DDD....',
  ], 0, 16);
  q = por(q, TN_CORPO.slice(10, 16).map((l) => l.slice(0, 21) + '.......'), 0, 10);
  q = por(q, ['.DNNNNND', 'DNNNNNND'], 7, 15);
  q = por(q, espelhar(TN_OMBRO), 19, 10);
  q = por(q, TN_CAB.map((l, y) => (y === 6 ? 'DJjUKUuuuuUKUjJD' : y === 7 ? 'DJjUUKUuuUKUUjJD' : y === 9 ? '.DjUUuKKKKuUUjD.' : l)), 2, 1);
  q = por(q, ['DUUuKKuUUD', '.DUuUUuUD.', '..DDDDDD..'], 5, 11);
  q = por(q, ['DnNND', 'DnNND', 'DnNND', 'DnNND'], 22, 7);
  q = por(q, TN_LUVA_CIMA, 20, 0);
  return por(q, ['W.W', '.W.', 'W.W'], 15, 11);
})();
// soco: 1 arma (a luva de dedos pra cima ao lado do capacete, boca aberta), 2 o braço estica na horizontal e a
// luva sai pela borda direita com as pedras na frente (o corpo vai 1 coluna pra trás pra caber o braço)
export const TANUS_SOCO1 = tn(por(por(tn_rosto(TN_CORPO, { 9: 'UUuKKKKuUU' }), ['DnNNND', 'DnNNND', 'DnNNND'], 21, 8), TN_LUVA_CIMA, 19, 1));
export const TANUS_SOCO2 = por(por(tn(tn_rosto(TN_CORPO, { 9: 'UUuKKKKuUU' }).map((l, y) => (y >= 10 && y <= 15 ? l.slice(0, 21) + '.......' : l)), 0),
  ['DDDDDDD', 'NNNNNNN', 'NNNNNNN', 'nnnnnnn', 'DDDDDDD'], 19, 11), TN_LUVA_SOCO, 23, 9);
// defesa: a luva sobe na frente do rosto, dedos pra cima e pedras viradas pra fora; o antebraço cruza o peito e só o
// olho esquerdo aparece
export const TANUS_DEFENDE = tn(por(por(TN_CORPO, ['.DNNNND', 'DNNNNND', 'DNNNNND', 'DNNNND.'], 15, 11), TN_LUVA_CIMA, 13, 4));
// rindo: ombros 1 linha acima (encostam no capacete), olhos fechados em arco, boca aberta com os dentes de cima
export const TANUS_RI = tn(por(por(por(por(tn_rosto(TN_CORPO, { 6: 'UUKKuuKKUU', 7: 'UKuuKKuuKU', 9: 'UKWWWWWWKU' }).map((l, y) =>
  (y === 10 ? l.slice(0, 9) + 'DUKKKKKKUD' + l.slice(19) : y === 11 ? l.slice(0, 10) + 'DUKKKKUD' + l.slice(18) : l)),
TN_OMBRO, 0, 9), espelhar(TN_OMBRO), 20, 9), ['DDnNNND'], 20, 15), TN_LUVA, 19, 15));
export const TANUS = {
  // ordem sugerida pros TNQ_* (pet.h)
  quadros: [TANUS_PARADO, TANUS_EMPURRA1, TANUS_EMPURRA2, TANUS_ATINGIDO, TANUS_SOCO1, TANUS_SOCO2, TANUS_DEFENDE, TANUS_RI],
  cores: TANUS_CORES,
};

// Tór caído: o mesmo Tór (capacete com asinhas, cabelo e barba loiros, capa vermelha, armadura azul) e a MESMA
// paleta TOR.cores, sem letra nova. 20x16. Deitado de costas com os pés à esquerda e a cabeça à direita, de perfil
// (rosto pra cima: barba e boca à esquerda, nariz em cima, olho, capacete com a asinha à direita, cabelo espalhado
// no chão), a capa embaixo do corpo. O machado atravessado por cima do peito: a cabeça do machado em pé por cima do
// rosto, gume pra direita (o MACHADO espelhado), e o cabo descendo em diagonal até a ponta na coluna 0, linha 10;
// é essa ponta que o Tanus empurra. Os dois punhos no meio do cabo, os antebraços descendo até o peito.
export const TORC_PERFIL = (olho, boca) => [
  '.............D......',
  '...........DDODDDD..',
  `DY${boca}O${olho}sSD.`,
  'YYYOOOsSLD',
  'YYOOOOsSLL',
  'YYYYYYsSSD',
  'DYYYYYYYD.',
  'DyYyYyYyD.',
];
export const torc = (cabeca) => [
  ...vazio(W, 8), ...cabeca.slice(0, 2),
  `.....DDDDD${cabeca[2]}`, `DD..DAASAD${cabeca[3]}`, `DbDDaAAAAD${cabeca[4]}`,
  `DbaaaAAAAA${cabeca[5]}`, `DDaaaaAAAA${cabeca[6]}`, `.DRRRRRRRR${cabeca[7]}`,
];
export const MACHADO_CAB_D = ['......DD.', '..D..DMLD', 'DDsDDMMLD', 'DMsMMMMLD', 'DMsMMMmLD', 'DmsDDMMLD', 'DDD..DMLD', '.DD...DD.'];
// cabo: 3 colunas por linha, do encaixe (coluna 12, linha 7) até a ponta (coluna 0, linha 10); dy desce tudo
export const torc_machado = (q, dy) => {
  for (const [x, y] of [[10, 7], [7, 8], [4, 9], [1, 10]]) q = por(q, ['DDD', 'BBB', 'DDD'], x, y + dy - 1);
  q = por(por(q, ['D', 'B', 'D'], 0, 9 + dy), ['D', 'D'], 13, 7 + dy);
  return por(q, MACHADO_CAB_D, 11, dy);
};
export const torc_punhos = (q, dy) => por(por(q, ['DD.', 'OOD', 'OoD', 'DOD'], 8, 7 + dy), ['DD.', 'OOD', 'OoD', 'DOD'], 5, 8 + dy);
// preso 1 e 2: o 2 é o Tanus vencendo, o machado desce 1 linha (o metal encosta no nariz) e ele aperta o olho
export const TORC_PRESO1 = torc_punhos(torc_machado(torc(TORC_PERFIL('OK', 'K')), 0), 0);
export const TORC_PRESO2 = torc_punhos(torc_machado(torc(TORC_PERFIL('OD', 'K')), 1), 1);
// surpreso: ainda deitado com o machado frouxo nas mãos, olho arregalado pra cima (o martelo passando) e boca aberta
export const TORC_SURPRESO = torc_punhos(torc_machado(torc(TORC_PERFIL('WK', 'K')), 0), 0);
// sabia: sentado de frente (como o SENTADO dos bichos: a cabeça 1 linha abaixo, pés pros lados), o braço direito
// erguido com o indicador pra cima (o mesmo caminho do braço do TOR_ERGUE) e a boca aberta: "Eu sabia!"
export const TORC_SABIA = por(['....................', ...TOR_ERGUE_BASE.slice(0, 13),
  'DRrDaaaaaaaaaaaDDD..', '.DDbbDDDDDDDDbbDD...'],
['...D.', '..DOD', '..DOD', '.DOOD', '.DOOD', '..DOD', '..DOD', '..DOD', '..DAD', '..DAD', '..DAD'], 15, 1);
export const TORC = {
  // ordem sugerida pros TCQ_* (pet.h)
  quadros: [TORC_PRESO1, TORC_PRESO2, TORC_SURPRESO, TORC_SABIA],
  cores: TOR.cores,
};

// Capitão Estrela, paródia própria de herói de escudo (não é bicho). PAL_TOR inteira, sem letra nova: uniforme e
// capacete no azul da armadura do Tór (A/a), estrela e listras brancas no L, vermelho da capa (R), luvas e botas no
// marrom do cabo (B), pele O/o, olhos K/W; o martelo é o do Tór (M/m/L/B) e as faíscas, as dele (Z/z/W).
// Capacete azul com estrela branca de 5 pixels na testa (..L.. / LLLLL / .L.L., nunca a letra A), sem asinhas; estrela no peito, listras vermelhas e brancas
// na barriga. Quadro de 24x16 (4 colunas a mais que o Tór): o escudo redondo tem 11x11 (anel vermelho, branco e
// vermelho, centro azul com estrela) e em 20 colunas cobriria o olho; com 24 ele fica do lado do rosto. A cabeça e o
// corpo são os de 20 colunas colados a partir da coluna 4 (cap_q), virado pra direita.
export const CAP_CAB = [
  '......DDDDDDDD......',
  '....DDAAALAAAADD....',
  '...DAAALLLLLAAAAD...',
  '...DAAAALALAAAAAD...',
  '...DaaaaaaaaaaaaD...',
  '...DAOOOOOOOOOOAD...',
  '...DAOKKOOOOKKOAD...',
  '...DAOWKOOOOWKOAD...',
  '...DAOOOOooOOOOAD...',
  '....DAOOOOOOOOAD....',
];
export const CAP_TRONCO = [
  '..DDDAAAALAAAADDD...',
  '....DAALLLLLAAD.....',
  '....DAAALALAAAD.....',
  '....DRLRLRLRLRD.....',
  '....DBBBBDBBBBD.....',
  '....DDDDD.DDDDD.....',
];
export const CAP_BRACO = ['DAAD', 'DAAD', 'DBBD', 'DDDD'];
export const ESCUDO_CAP = [
  '...DDDDD...',
  '.DDRRRRRDD.',
  '.DRLLLLLRD.',
  'DRLLRRRLLRD',
  'DRLRAAARLRD',
  'DRLRALARLRD',
  'DRLRAAARLRD',
  'DRLLRRRLLRD',
  '.DRLLLLLRD.',
  '.DDRRRRRDD.',
  '...DDDDD...',
];
// boca = as 8 colunas do queixo (linha 9); olhos = { linha: 8 colunas } nas linhas 6-7
export const cap_cab = (boca = 'OOOOOOOO', olhos = {}) =>
  CAP_CAB.map((l, y) => (y === 9 ? `....DA${boca}AD....` : olhos[y] ? `...DAO${olhos[y]}OAD...` : l));
export const cap_corpo = (c, esq = true, dir = true) => {
  let q = [...c, ...CAP_TRONCO];
  if (esq) q = por(q, CAP_BRACO, 1, 11);
  return dir ? por(q, CAP_BRACO, 14, 11) : q;
};
export const cap_q = (q, dx = 4) => por(vazio(24, 16), q, dx, 0);
export const GRITO = 'OOOKKOOO';
// martelo erguido na mão direita, como no tor_ergue (luva marrom, manga azul): cabeça nas colunas 18-23
export const MARTELO_CAB = ['.DDDD.', 'DMMMLD', 'DMMMMD', 'DmmmmD'];
export const MARTELO_CAB_RAIO = ['.DDDD.', 'DMzMLD', 'DzMMzD', 'DmmzmD'];
export const cap_erguido = (cabeca) => [...cabeca, '.DDBD.', '..DBD.', '..DBBD', '..DBBD', '...DAD', '...DAD', '...DAD', '..DAD.'];
export const CAP_FAISCAS = ['W.....Z', '.z...W.', '.......', 'Z......'];
// parado: escudo no braço esquerdo, na frente do corpo, sem cobrir o rosto
export const CAP_PARADO = por(cap_q(cap_corpo(cap_cab())), ESCUDO_CAP, 0, 5);
// pega: a mão aberta lá em cima (dedos abertos) e o martelo batendo nela, com dois estalos brancos no contato
export const CAP_PEGA = por(por(cap_q(cap_corpo(cap_cab(GRITO), true, false)), ESCUDO_CAP, 0, 5),
  [...MARTELO_CAB, '.DDBD.', 'WDBDBW', 'DBBBBD', '.DBBD.', '..DAD.', '..DAD.', '...DAD', '..DAD.'], 18, 0);
// golpe: 1 o martelo lá atrás, por cima do capacete (o corpo 1 coluna pra trás); 2 o martelo na frente, na
// horizontal, na altura do rosto (o corpo 1 coluna pra frente), como o TOR_AVANCO
export const CAP_MARTELO1 = por(por(cap_q(cap_corpo(cap_cab(GRITO), true, false), 3), ESCUDO_CAP, -1, 5),
  ['.DDDD.....', 'DMMMLD....', 'DMMMMDD...', 'DmmmmDBD..', '.DDDD.DBD.', '.......DBBD', '.......DBBD', '........DAD',
    '........DAD', '.......DAD.'], 12, 0);
export const CAP_MARTELO2 = por(por(cap_q(cap_corpo(cap_cab(GRITO), true, false), 5), ESCUDO_CAP, 1, 5),
  ['..DDDD', 'DBMMLD', 'BBMMMD', 'DBmmmD', '..DDDD'], 18, 8);
// raio: o martelo erguido; no 2 o metal pisca com a carga e saltam faíscas azuis e brancas em volta
export const CAP_RAIO1 = por(por(cap_q(cap_corpo(cap_cab(GRITO), true, false)), ESCUDO_CAP, 0, 5), cap_erguido(MARTELO_CAB), 18, 0);
export const CAP_RAIO2 = por(por(por(cap_q(cap_corpo(cap_cab(GRITO), true, false)), ESCUDO_CAP, 0, 5), cap_erguido(MARTELO_CAB_RAIO), 18, 0),
  CAP_FAISCAS, 16, 0);
// defesa: agachado (some a linha 12 do tronco), atrás do escudo erguido na frente, à direita; só o olho esquerdo aparece
export const CAP_ESCUDO = por(cap_q(['....................', ...cap_corpo(cap_cab()).filter((_, y) => y !== 12)], 2), ESCUDO_CAP, 12, 4);
// empurrado: jogado pra trás (a cabeça mais à esquerda que os pés), olhos espremidos, boca aberta, o braço da frente
// pra cima, o escudo atrás e o estalo do soco
export const CAP_EMPURRADO = (() => {
  const c = cap_corpo(cap_cab(GRITO, { 6: 'OOOOOOOO', 7: 'KKOOOOKK' }), true, false);
  let q = por(vazio(24, 16), ESCUDO_CAP, 0, 3);
  c.forEach((l, y) => { q = por(q, [l], y < 10 ? 1 : y < 13 ? 3 : 5, y); });
  return por(por(q, ['.DD.', 'DBBD', 'DBBD', 'DAD.', 'DAD.'], 17, 5), ['W.W', '.W.', 'W.W'], 21, 9);
})();
// correndo: o escudo nas costas (atrás do corpo), o corpo 1 coluna à frente, pernas e braço da frente trocando
export const cap_corre = (pernas, braco) => {
  const c = [...cap_cab(GRITO), ...CAP_TRONCO.slice(0, 4), ...pernas];
  const q = por(por(vazio(24, 16), ESCUDO_CAP, 0, 4), por(c, CAP_BRACO.slice(0, 3), 1, 11), 5, 0);
  return por(q, braco, 18, 10);
};
export const CAP_CORRE1 = cap_corre(['...DBBBD...DBBBD....', '...DDDD.....DDDD....'], ['DAAD..', 'DAABBD', '.DDBBD', '...DD.']);
export const CAP_CORRE2 = cap_corre(['.....DBBBDBBBD......', '......DDDDDDD.......'], ['DAD', 'DAD', 'DBBD', 'DDD.']);
export const CAP = {
  // ordem sugerida pros CPQ_* (pet.h)
  quadros: [CAP_PARADO, CAP_PEGA, CAP_MARTELO1, CAP_MARTELO2, CAP_RAIO1, CAP_RAIO2, CAP_ESCUDO, CAP_EMPURRADO, CAP_CORRE1, CAP_CORRE2],
  cores: TOR.cores,
};

// Martelo sozinho: o mesmo martelo do Tór (cabeça M/m com brilho L, cabo B com a pega b), 8x8, PAL_TOR. No chão
// ele fica deitado (cabeça à esquerda apoiada no chão, cabo no meio da altura dela); no 2 ele dá um pulinho de 1
// pixel e solta faíscas, logo antes de levantar. Girando: cabeça pra cima, direita, baixo e esquerda (horário).
export const MARTELO_GIRA1 = [
  '..DDDD..',
  '.DMMMLD.',
  '.DMMMMD.',
  '.DmmmmD.',
  '..DDBD..',
  '...DBD..',
  '...DbD..',
  '...DDD..',
];
export const MARTELO_GIRA2 = girar90(MARTELO_GIRA1);
export const MARTELO_GIRA3 = girar90(MARTELO_GIRA2);
export const MARTELO_GIRA4 = girar90(MARTELO_GIRA3);
export const MARTELO_CHAO1 = ['........', ...MARTELO_GIRA4.slice(0, 7)];
export const MARTELO_CHAO2 = [
  'Z...W..z',
  '.DDD....',
  'DLzmDDDD',
  'DMMzBBbD',
  'DzMmDDDD',
  'DMMmD..Z',
  '.DDD....',
  '..W.....',
];
export const MARTELO = {
  // ordem sugerida pros MTQ_* (pet.h)
  quadros: [MARTELO_CHAO1, MARTELO_CHAO2, MARTELO_GIRA1, MARTELO_GIRA2, MARTELO_GIRA3, MARTELO_GIRA4],
  cores: TOR.cores,
};

// Portal roxo (24x28, base na linha 27 = chão quando aberto em pé): oval de energia com a borda irregular. Da borda
// pro meio: T roxo escuro (faz o contorno), t violeta, C magenta, l rosa-magenta (o aro aceso), w lilás claro (um
// fio de brilho por dentro, sem branco puro) e o miolo f escuro com braços de espiral t/C. Abrindo: 1 um risco
// vertical sem aro, 2 e 3 o oval crescendo já com o aro; aberto, 1 e 2 pulsam (a borda e a espiral giram). Sem
// clarão: ele só cresce. Grades geradas pelo gerar_portal.mjs (apoio) e coladas aqui.
export const PORTAL_CORES = { T: 0x3B1466, t: 0x6A2BB0, C: 0xB43FD6, l: 0xE07CE8, w: 0xF0C2F2, f: 0x1F0A38 };
export const PORTAL_ABRE1 = [
  '........................',
  '........................',
  '........................',
  '........................',
  '........................',
  '........................',
  '............T...........',
  '...........TT...........',
  '...........TT...........',
  '..........TTTT..........',
  '..........TTTT..........',
  '..........TttT..........',
  '..........TttT..........',
  '..........TttT..........',
  '..........TttT..........',
  '..........TttT..........',
  '..........TttT..........',
  '..........TttT..........',
  '...........TTT..........',
  '...........TT...........',
  '...........TT...........',
  '........................',
  '........................',
  '........................',
  '........................',
  '........................',
  '........................',
  '........................',
];
export const PORTAL_ABRE2 = [
  '........................',
  '........................',
  '........................',
  '...........T............',
  '...........TTT..........',
  '.........TTtTTT.........',
  '.........TTttTTT........',
  '........TTtCttTT........',
  '.......TTttCCCtT........',
  '.......TttClCCCT........',
  '.......TtCCllCtTT.......',
  '........tCllllttT.......',
  '.......TtCwwwlCtT.......',
  '.......TtClfwlCtT.......',
  '.......TtClCwlCtT.......',
  '.......TtClwwlCtT.......',
  '.......TtCCwwlttT.......',
  '.......TtCCllCtTT.......',
  '.......TttClCCtT........',
  '.......TTttCtttT........',
  '.........ttCtttT........',
  '.........TttTtTT........',
  '.........TTTTTT.........',
  '..........TT.T..........',
  '...........T............',
  '........................',
  '........................',
  '........................',
];
export const PORTAL_ABRE3 = [
  '........................',
  '........................',
  '.........TTTT...........',
  '........TTTTTTTT........',
  '........TttttTTTT.......',
  '.......TttCCCtttTT......',
  '.....TTTtClllCCttT......',
  '.....TtttllllllCtTT.....',
  '.....TtCClwwwwllCtT.....',
  '....TTtlllCCffwlCtT.....',
  '....TtClwwtCtffwCtT.....',
  '....TtClwfffCffwCttT....',
  '....TtClffffCffwlCCTT...',
  '....TtClfffftffCwltT....',
  '....TtClwfCffftClCtT....',
  '.....TtlftCftCCwlCtT....',
  '....TtCwfttfftfwlCtT....',
  '....TtClwttfffflCtT.....',
  '....TttClwwfffflCtT.....',
  '.....TtCClwtwwlltTT.....',
  '.....TTtCCwlllClCT......',
  '......TTttlCCCCttT......',
  '.......TTtCCCttttT......',
  '.......TTTCtttTTTT......',
  '.........TtTTTT.........',
  '.........TT.T...........',
  '........................',
  '........................',
];
export const PORTAL1 = [
  '........................',
  '........T...............',
  '........TTTTTTT.........',
  '.......TttTtTTTTTT......',
  '.......TCCttttttttT.....',
  '.....TTTClCCCCCCCtT.....',
  '.....TttCwwlllllltT.....',
  '....TtCClCCtwfwfltTT....',
  '...TttClwCCCtffflCtTT...',
  '...TtClwffttCtffllCtT...',
  '..TttClfffffCtffflCtTT..',
  '..TtClwffffftCfffwlCTT..',
  '..TtCwffffffftfffwlCtT..',
  '...TtCwfftCCCffffCwCtT..',
  '...TtCwftCfffffftCwltTT.',
  '..TtClwfCtffCfftClCtTT..',
  '..TTtCwfCtfftCCCCwCtT...',
  '...TtCwtCtffftttflCtT...',
  '...TtClfCtffffffwlCtT...',
  '...TtClwlCfffwffllCTT...',
  '....TtCCCwtffwlwlCtT....',
  '....TtttCllwwlClCttT....',
  '....TTTTCCCllCttCtT.....',
  '.......TttCCCCTTtT......',
  '.......TTTttttT.TT......',
  '........TTTTTT..........',
  '........................',
  '........................',
];
export const PORTAL2 = [
  '........................',
  '........................',
  '.........TT.TTTT........',
  '......TTTttTTtttT.......',
  '......TtttCttCCtTT......',
  '.....TtCCClCCllCtTT.....',
  '.....TtCllwllwwCttT.....',
  '....TTtlwwtwwCfllCT.....',
  '...TTtClfffftCtwlCtTT...',
  '..TTttClfffffCCflCCtTT..',
  '..TtCllwffffftCfwwlCtT..',
  '...TClffffffftCffflCtT..',
  '..TtClwftCCtfttffflCtT..',
  '..TtCwftCtftfCfffwltT...',
  '..TtCltCtfftfffffwCtT...',
  '..TTtClCfffCffffftlCtT..',
  '...TtClCfffCtffftlCttT..',
  '...TtClCffftCtttCwCtT...',
  '...TtCwCfffftCCCCwCtT...',
  '...TtClltfffftwwwlCtT...',
  '...TttCCwlwffwwCCCttT...',
  '...TTTtClClwwllCtttTT...',
  '.....TtCttCllCCCTTT.....',
  '......TtTttCCtttT.......',
  '......TTTTttCTTT........',
  '..........TTtT.T........',
  '...........TT...........',
  '........................',
];
export const PORTAL = {
  // ordem sugerida pros PTQ_* (pet.h): abrindo 1-3, aberto 1-2 (pra fechar, o main toca o abrindo de trás pra frente)
  quadros: [PORTAL_ABRE1, PORTAL_ABRE2, PORTAL_ABRE3, PORTAL1, PORTAL2],
  cores: PORTAL_CORES,
};
// Tamanhos (pra pet.h, como WK_IMPACTO_H): Tanus 30x24, Tór caído 20x16 (SPR_W x SPR_H), Capitão 24x16, martelo 8x8,
// portal 24x28. Sugestão de saída no bichos.h, no mesmo molde do ATORES_WK: PAL_TANUS e PAL_PORTAL novas; TORC_Q,
// CAP_Q e MARTELO_Q com PAL_TOR; TANUS_Q[][TANUS_H], CAP_Q[][SPR_H], MARTELO_Q[][MARTELO_H], PORTAL_Q[][PORTAL_H].
// Fala da cena (texto do Davi, não mudar): o Tór sentado (TORC_SABIA) diz "Eu sabia!".
export const MARTELO_FALA_TOR = 'Eu sabia!';
