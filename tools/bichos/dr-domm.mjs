import { W, espelhar, por, tirar_linhas } from './comum.mjs';

// sem os braços; o capuz desce até a linha 10, a capa aparece dos lados até o chão
export const DOMM_CORPO = [
  '....................', '.......DDDDDD.......', '.....DDhHHHHhDD.....', '....DhHHHHHHHHhD....',
  '...DhHDDDDDDDDHhD...', '...DHDLLLLLLLLDHD...', '..DhHDKKMLLMKKDHhD..', '..DhHDWKOLLOKWDHhD..',
  '..DhHDLOOMMOOLDHhD..', '..DhHDODMDDMDODHhD..', '.DhhHDDOMOOMODDHhhD.', '...DhHHDDDDDDHHhD...',
  '...DhHHbbBBbbHHhD...', '..DhhHHHHHHHHHHhhD..', '.DhhhDDOODDOODDhhhD.', '..DDDDDDD..DDDDDDD..',
];
// manopla de lado do corpo (linhas y0 a y0+2); a direita é o espelho
export const MANOPLA = ['DOOD', 'DLOD', '.DD.'];
export const domm_bracos = (q, ye = 11, yd = 11) => por(por(q, MANOPLA, 0, ye), espelhar(MANOPLA), 16, yd);
export const DOMM = domm_bracos(DOMM_CORPO);
// passada imponente: um pé no ar (a sola some), a barra da capa balança pro lado dele (estica 1 pixel
// de um lado e encolhe do outro) e as manoplas sobem e descem trocadas. Linhas 13-15, sem os braços.
export const DOMM_PASSO = {
  juntos: ['..DhhHHHHHHHHHHhhD..', '.DhhhDDOODDOODDhhhD.', '..DDDDDDD..DDDDDDD..'],
  esq: ['.DhhhHHHHHHHHHHhD...', 'DhhhhDDDDDDOODDhhD..', '.DDDDD.....DDDDDD...'],
  dir: ['...DhhHHHHHHHHHHhhD.', '..DhhDDOODDDDDDhhhhD', '...DDDDDD.....DDDDD.'],
};
export const domm_passo = (pe, ye, yd) => domm_bracos(DOMM_CORPO.slice(0, 13).concat(DOMM_PASSO[pe]), ye, yd);
export const DOMM_CABECA = DOMM_CORPO.slice(0, 11); // capuz e máscara, linhas 0-10

// caindo: braços abertos, olhos arregalados e a barra da capa aberta e levantada pelo vento
export const DOMM_CAINDO = [
  '....................', '.......DDDDDD.......', '.....DDhHHHHhDD.....', '....DhHHHHHHHHhD....',
  '...DhHDDDDDDDDHhD...', '...DHDLLLLLLLLDHD...', '..DhHDKWMLLMKWDHhD..', '..DhHDWKOLLOKWDHhD..',
  '..DhHDLOOMMOOLDHhD..', 'DDDhHDODMDDMDODHhDDD', 'DOODhDDOMOOMODDhDOOD', 'DLOOhHHDDDDDDHHhOOLD',
  'DDDhhHHbbBBbbHHhhDDD', 'DhhhhHHHHHHHHHHhhhhD', 'DhDhDDOODDDDOODDhDhD', '.D.D..DDD..DDD..D.D.',
];
// sem a manopla direita, que vai noutro lugar. Nas poses de braço erguido o fone é posto antes (montar),
// no corpo sem o braço, pra as conchas não pularem de lugar; o braço passa na frente delas.
export const SO_ESQUERDA = domm_bracos(DOMM_CORPO, 11, 99);
// pulo: agacha; no ar, manoplas pra cima dos dois lados e a capa
// aberta como asa embaixo dos braços; subindo, o punho direito pra cima e a capa escorrendo atrás
export const DOMM_VOO = DOMM_CABECA.concat([
  '...DhHHDDDDDDHHhD...', '..DhhHHbbBBbbHHhhD..', '.DhhhHHHHHHHHHHhhhD.', 'DhDhhhDOODDOODhhhDhD',
  'D.DDD.DDDD.DDDD.DDD.',
]);
export const MANOPLA_ALTA = ['.DD.', 'DOOD', 'DLOD', 'DOD.', 'DOD.', '.DD.'];
export const PUNHO_ALTO = ['.DDD', 'DOOD', 'DOLD', '.DOD', '.DOD', '.DOD', '.DOD', '.DOD', '.DOD', '.DOD', '.DD.'];
export const domm_pulo = (f) => [
  f(tirar_linhas(DOMM, [11, 12]), 2),
  por(por(f(DOMM_VOO), MANOPLA_ALTA, 0, 5), espelhar(MANOPLA_ALTA), 16, 5),
  por(f(SO_ESQUERDA), PUNHO_ALTO, 16, 0),
];
// aceno solene: a manopla aberta sobe ao lado do capuz (palma clara virada pra frente) e desce no fim
export const PALMA = ['.DDD', 'DLLD', 'DLLD', 'DOOD', '.DOD'];
export const braco_ate = (y0) => [...PALMA, ...Array(Math.max(0, 10 - y0 - PALMA.length)).fill('.DOD'), '.DD.'];
export const domm_aceno = (f) => [2, 1, 6].map((y0) => por(f(SO_ESQUERDA), braco_ate(y0), 16, y0));

// voando parede acima, de costas: capuz por trás, capa inteira aberta, manoplas dos lados e a
// propulsão verde embaixo das botas. Dois quadros: a barra da capa e o fogo trocam de forma.
export const DOMM_COSTAS = [
  '....................', '.......DDDDDD.......', '.....DDhHHHHhDD.....', '....DhHHHHHHHHhD....',
  '...DhHHHHHHHHHHhD...', '...DhHHHHHHHHHHhD...', '..DhHHHHHHHHHHHHhD..', '..DhHHHHHHHHHHHHhD..',
  '.DhhhhhhhhhhhhhhhhD.', 'DOODhHHHhHHhHHHhDOOD', 'DLODhhHHhHHhHHhhDOLD', '.DDhhhHHhHHhHhhhhDD.',
  '.DhhhhhHhHHhHhhhhhD.', '.DhDhhhhhhhhhhhhDhD.',
];
export const DOMM_VOANDO = [
  DOMM_COSTAS.concat(['..D.DDOODDOODD.D....', '......eQe..eQe......']),
  DOMM_COSTAS.slice(0, 13).concat(['.DhhhDhhhhhhhhDhhhD.', '..DD.DOODDOOD.DD....', '.....eEQEeeEQEe.....']).slice(0, 16),
];

// raio (P_RAIO; a ordem é a dos RQ_* em src/pet.h): a manopla direita sobe esticada até a borda do
// quadro, com a mão nas linhas 9-11 (o raio sai da coluna 20, na linha 10 = RAIO_MAO_Y); a bola de
// energia que cresce na mão é desenhada na janela do raio. 0 ergue, 1-2 mira (a mão acende e apaga),
// 3 disparo (clarão na palma), 4 tranco (o corpo vai pra trás e a mão sobe), 5 pausa dramática
// (braços cruzados).
export const BRACO_ERGUE = ['..DD', '.DOD', 'DOOD', 'DOD.', '.D..'];
export const BRACO_MIRA = ['..DDD', '.DDOD', 'DOOOL', 'DOOOD', '.DDDD'];
export const BRACO_MIRA_ACESO = ['..DDD', '.DDOe', 'DOOOE', 'DOOOe', '.DDDD'];
export const BRACO_DISPARO = ['..DDE', '.DDOQ', 'DOOQQ', 'DOOOQ', '.DDDE'];
export const BRACO_TRANCO = ['..DDD', '.DDOq', 'DOOOq', 'DOOOD', '.DDDD']; // fumaça na palma
export const BRACOS_CRUZADOS = ['.DDDDDDDDDDDD.', 'DOOOOOLLOOOOOD', 'DLOOODDDDOOOLD', '.DDDD....DDDD.'];
export function domm_raio(f) {
  const mira = (braco, y0 = 8) => por(f(SO_ESQUERDA), braco, 15, y0);
  return [
    mira(BRACO_ERGUE, 9), mira(BRACO_MIRA), mira(BRACO_MIRA_ACESO), mira(BRACO_DISPARO),
    // tranco: o corpo 1 pixel pra trás; a mão fica na borda e sobe 1 linha
    por(f(SO_ESQUERDA.map((l) => l.slice(1) + '.')), BRACO_TRANCO, 15, 7),
    por(f(domm_bracos(DOMM_CORPO, 99, 99)), BRACOS_CRUZADOS, 3, 10),
  ];
}

// luta com o Tór (P_LUTA; a ordem é a dos LQ_* em src/pet.h). Enquanto o Tór fala e ergue o martelo
// o Domm fica de braços cruzados (o quadro de pausa do raio). 0 dedo: calmo, de perfil pro Tór, capuz
// cobrindo a cabeça, a manopla erguida na frente do rosto com o indicador pra cima na borda do quadro
// (coluna 18, linhas 0-3: a cabeça do martelo encosta ali) e a palma virada pro martelo; sem brilho
// (a luz do contato é a dos raios do martelo, desenhada na janela da luta) e com a marca escura do
// pulso (linha 7). 1 peteleco: o indicador estala pra frente, com o único verde da cena. 2 triunfo:
// de frente, punhos na cintura, capa aberta e olhar satisfeito.
export const DOMM_PERFIL = [
  '....................', '....DDDDDD..........', '..DDhHHHHHDD........', '.DhHHHhHHHHHD.......',
  '.DhHHhHHHHHhDD......', 'DhHHhHHHHHhDLLD.....', 'DhHHhHHHHHhDKKD.....', 'DhHHhHHHHHhDWKD.....',
  'DhHhHHHHHHhDOMD.....', 'DhHhHHHHHhDDMDD.....', 'DhhhHHHHHhDOMD......', 'DhhhhHHHHHHDDHHD....',
  'DhhhhHHbbBBbHHD.....', 'DhhhhhHHHHHHHD......', '.DhhhhDDOODOOD......', '..DDDDDDDDDDDD......',
];
export const MAO_DEDO = ['...D.', '..DLD', '..DLD', 'DDDLD', 'DOOLD', 'DOOLD', 'DOOOD', 'DMDOD', 'DOOOD', 'DOOD.', 'DOOD.', 'DDD..'];
export const MAO_PETELECO = ['...eQ', '..eQE', 'DDDDe', 'DOOLD', 'DOOLD', 'DOOOD', 'DOOOD', 'DMDOD', 'DOOOD', 'DOOD.', 'DOOD.', 'DDD..'];
// de perfil o fone é uma concha só, do lado do capuz que aparece, com a faixa por cima da cabeça
export const FONE_PERFIL = ['....PPPP', '.......P', '.......P', '.......P', '.......P', '......PPP', '......PpP', '......PpP', '......PPP'];
export const DOMM_TRIUNFO = [
  '....................', '.......DDDDDD.......', '.....DDhHHHHhDD.....', '....DhHHHHHHHHhD....',
  '...DhHDDDDDDDDHhD...', '...DHDLLLLLLLLDHD...', '..DhHDDDMLLMDDDHhD..', '..DhHDWKOLLOKWDHhD..',
  '..DhHDLOOMMOOLDHhD..', '.DhhHDODMDDMDODHhhD.', 'DhhhHDDOMOOMODDHhhhD', 'DhDOODHHDDDDHHDOODhD',
  'DhDOLDHbbBBbbHDLODhD', 'DhhDDHHHHHHHHHHDDhhD', 'DhhhhDDOODDOODDhhhhD', '.DDDDDDDD..DDDDDDDD.',
];
// com: a versão de fone (de perfil, o fone geral abraçaria o rosto e a mão)
export function domm_luta(f, com) {
  const perfil = com ? por(DOMM_PERFIL, FONE_PERFIL, 0, 0) : DOMM_PERFIL;
  return [por(perfil, MAO_DEDO, 15, 0), por(perfil, MAO_PETELECO, 15, 0), f(DOMM_TRIUNFO)];
}


// Domm se protegendo com a capa (pose nova do Domm, PAL_DOMM sem letra nova): a capa verde puxada na frente
// do corpo até a altura do nariz, a manopla direita fechada segurando o pano, e só a testa e os olhos da
// máscara aparecendo (olhos apertados). O capuz e os olhos ficam nas mesmas linhas do DOMM_CORPO (olhos
// 6-7), então o fone geral cai no lugar certo. No 2 a capa tremula com o vento da passagem: as dobras
// mudam e a barra sai em pontas pra direita (o main espelha se o Tór passar pro outro lado).
export const DOMM_CAPA1 = [
  '....................', '.......DDDDDD.......', '.....DDhHHHHhDD.....', '....DhHHHHHHHHhD....',
  '...DhHDDDDDDDDHhD...', '...DHDLLLLLLLLDHD...', '..DhHDDDMLLMDDDHhD..', '..DhHDKKOLLOKKDHhD..',
  '.DDDDDDDDDDDDDDDDDD.', 'DhHHHHHHHHHHHHDOODhD', 'DhhHHHHHHHHHHhDLODhD', 'DhhhHHHHHHHHhHHDDhhD',
  '.DhhhHHHHHHhHHHHHhD.', '.DhhhhHHHHhHHHHHhhD.', '..DhhhhHHhHHHHHhhD..', '..DDDDDDDDDDDDDDDD..',
];
export const DOMM_CAPA2 = [
  ...DOMM_CAPA1.slice(0, 8),
  '.DDDDDDDDDDDDDDDDDD.', 'DhHHHHHHHHHHHHDOODHD', 'DhHHHHHHHHHHHHDLODhD', 'DhhHHHHHHHHHhHHDDHhD',
  '.DhhhHHHHHHhHHHHHhhD', '..DhhHHHHHhHHHHHhhhD', '...DhhHHHhHHHHhhDhhD', '....DDDDDDDDDD.DD.DD',
];
// montar(f) como as outras poses do Domm: f põe ou não o fone (o geral, sem cabeca)
export const domm_capa = (f) => [f(DOMM_CAPA1), f(DOMM_CAPA2)];

export default {
  id: 'DOMM', nome: 'Dr. Domm', olhos: [6, 7], olho: 'KW', pes: 14,
  // ao digitar dispara o raio em vez de arremessar na cesta; a luta contra o Tór é só pelo Lutar agora
  // do menu (acao: 'raio' pede as poses RAIO e LUTA). Nas
  // poses à mão com braço longe do corpo, cabeca = colunas do capuz, pro fone não abraçar o braço.
  acao: 'raio',
  // no evento das plataformas ele não sobe a escada de tábuas: voa (pose ESCALANDO, a do voo de costas)
  subida: 'voo',
  pensando: 'Domm trama…',
  // bordões do raio, curtos: o balão é de uma linha só, centrado em cima da cabeça
  bordoes: [
    'Curvem-se diante de Domm!', 'Domm não erra!', 'Ninguém digita como Domm!', 'Domm ordena: digitem!',
    'Domm é implacável!', 'Domm não pede, Domm manda!', 'Admirem o poder de Domm!', 'Domm nunca perde!',
    'Cada tecla serve a Domm!', 'Tremam diante de Domm!',
  ],
  manual: {
    ANDAR: { cabeca: [2, 17], quadros: [domm_passo('juntos', 11, 11), domm_passo('esq', 10, 12), domm_passo('juntos', 11, 11), domm_passo('dir', 12, 10)] },
    CAINDO: { cabeca: [2, 17], quadros: [DOMM_CAINDO] },
    PULO: { montar: domm_pulo },
    ACENO: { montar: domm_aceno },
    ESCALANDO: { olhos: [6, 7], cabeca: [2, 17], quadros: DOMM_VOANDO },
    RAIO: { montar: domm_raio },
    LUTA: { montar: domm_luta },
    CAPA: { montar: domm_capa },
  },
  // no notebook, tramando: olhos apertados (some a linha de cima do olho) e a tampa com a marca verde
  retoque: {
    TRABALHANDO: (q) => q.map((l, y) => (y === 7 ? l.replace(/K/g, 'D') : y >= 10 ? l.replace(/W/g, 'E') : l)),
  },
  cores: {
    O: 0x9AA3AD, D: 0x1B2320, L: 0xD9DFE5, M: 0x5F6872, K: 0x0B0E0C, W: 0xF2F5EE,
    H: 0x2F7D3B, h: 0x1A4A24, b: 0x5A3C1C, B: 0xE0B640,
    E: 0x7CFF5A, e: 0x2BD14A, Q: 0xEFFFE0, q: 0x167A2C,
  },
  px: DOMM,
};
