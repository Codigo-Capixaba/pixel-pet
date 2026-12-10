import { escalada, passada } from './comum.mjs';

// de lado, virada pra direita: corpo de barril, focinho escuro quadrado, orelha pequena e laranja na cabeça; as pernas vêm da passada
const LADO = [
  '....................', '..............V.....', '.............AAA....', '............DAAADD..',
  '.....DDDDDDDEEOOOD..', '....DOOOOOOOOOOOOODD', '...DOOOOOOOOOOOKOONN', '..DOOOOOOOOOOOOKOONN',
  '..DOOOOOOsOOOOOOOONN', '..DOOOOOOOOOOOOOODDD', '..DOOOOsOOOOOOOODD..', '...DOOOOOOOOOOOD....',
  '....DDDDDDDDDDD.....', '', '', '',
];
const COSTAS = [
  '....................', '.........V..........', '......D.AAAA.D......', '.....DODAAAADOD.....',
  '.....DOODDDDOOD.....', '....DOOOOOOOOOOD....', '...DOOOOOOOOOOOOD...', '..DOOOOOOOOOOOOOOD..',
  '.DOOOOOOOOOOOOOOOOD.', '.DOOOOOsOOOOOOOOsOOD', '.DOOOOOOOOOOOOOOOOD.', '.DOOOOOOOOOOOOOOOOD.',
  '..DOOOOOOOOOOOOOOD..', '...DDDOOOOOODDD.....', '....DD........DD....', '....................',
];

const V = '.'.repeat(20);
const CORPO = LADO.map((l) => l || V);

// corpo de lado deslocado dy linhas, com as pernas que o chamador pintar
function de_lado(dy, patas) {
  const g = (dy >= 0 ? [...Array(dy).fill(V), ...CORPO] : [...CORPO.slice(-dy), ...Array(-dy).fill(V)]).slice(0, 16).map((l) => [...l]);
  patas((x, y, forma) => [...forma].forEach((c, i) => { if (c !== '.') g[y][x + i] = c; }));
  return g.map((l) => l.join(''));
}
const NO_CHAO = de_lado(0, (p) => { p(5, 13, 'DOD'); p(5, 14, 'DOD'); p(5, 15, 'DDD'); p(14, 13, 'DOD'); p(14, 14, 'DOD'); p(14, 15, 'DDD'); });
const AGACHADA = de_lado(1, (p) => { p(5, 14, 'DOD'); p(5, 15, 'DDD'); p(14, 14, 'DOD'); p(14, 15, 'DDD'); });
// no ar: pernas esticadas, as de trás pra trás e as da frente pra frente (não é o abre-e-fecha do sapo)
const NO_AR = de_lado(-1, (p) => { p(1, 12, 'DOOD'); p(0, 13, 'DOOD'); p(15, 12, 'DOOD'); p(16, 13, 'DOOD'); });
const POUSANDO = de_lado(0, (p) => { p(5, 13, 'DOD'); p(5, 14, 'DDD'); p(14, 13, 'DOD'); p(14, 14, 'DDD'); });

// enrolada numa bola (laranja em cima): gira 90° por vez em volta do centro, como o Basquete
function bola() {
  const g = Array.from({ length: 16 }, () => Array(20).fill('.'));
  const dentro = (x, y) => (x - 9) ** 2 + (y - 8) ** 2 <= 36;
  for (let y = 0; y < 16; y++) for (let x = 0; x < 20; x++) {
    if (!dentro(x, y)) continue;
    const borda = !dentro(x - 1, y) || !dentro(x + 1, y) || !dentro(x, y - 1) || !dentro(x, y + 1);
    g[y][x] = borda ? 'D' : 'O';
  }
  [[12, 6, 'K'], [13, 6, 'K'], [12, 7, 'K'], [13, 7, 'K'], [8, 5, 's'], [6, 9, 's'], [9, 0, 'V'], [8, 1, 'A'], [9, 1, 'A'], [10, 1, 'A'], [7, 2, 'E'], [11, 2, 'E']]
    .forEach(([x, y, c]) => { g[y][x] = c; });
  return g.map((l) => l.join(''));
}
function girar(q, k) {
  return Array.from({ length: 16 }, (_, y) => Array.from({ length: 20 }, (_, x) => {
    let sx = x, sy = y;
    for (let i = 0; i < k; i++) [sx, sy] = [sy + 1, 17 - sx];
    return q[sy]?.[sx] ?? '.';
  }).join(''));
}
// ordem dos ARQ_* do pet.h: mira, sobe, giro 0/90/180/270, festa x2, errou
const CESTA = [AGACHADA, NO_AR, ...[0, 1, 2, 3].map((k) => girar(bola(), k)), NO_CHAO, POUSANDO, AGACHADA];
const LADO_FONE = { olhos: [6, 7], cabeca: [12, 19] };

export default {
  id: 'CAPIVARA', nome: 'Capivara', olhos: [6, 7], olho: 'K', pes: 13,
  manual: {
    ANDAR: { olhos: [6, 7], cabeca: [12, 19], quadros: passada(LADO, [13, 14, 15], 5, 14) },
    PULO: { ...LADO_FONE, quadros: [AGACHADA, NO_AR, POUSANDO] },
    CAINDO: { ...LADO_FONE, quadros: [NO_AR] },
    ARREMESSO: { ...LADO_FONE, quadros: CESTA },
    ESCALANDO: { olhos: [4], cabeca: [5, 14], quadros: escalada(COSTAS, 2, 15) },
  },
  cores: { O: 0xD08F52, D: 0x3A2418, E: 0x8A5A32, N: 0x7A5640, s: 0xB87A42, L: 0xEBC596, T: 0x40464C, K: 0x24262B, W: 0xFFFFFF, r: 0xE8A08A, A: 0xFF8A2A, V: 0x4CC44A },
  px: NO_CHAO,
  cabeca_base: LADO_FONE,
  // no notebook ela fica de frente
  frente: [
    '.........V..........', '.....DD.AAAA.DD.....', '....DEEDAAAADEED....', '...DOOOODDDDOOOOD...',
    '..DOOOOOOOOOOOOOOD..', '..DOOOKKOOOOKKOOOD..', '..DOOOKKOOOOKKOOOD..', '.DOOOOOOOONNOOOOOOD.',
    '.DOOOOOOONNNNOOOOOD.', 'DOOOOOsOOOOOOOOsOOOD', 'DOOOOOOOOOOOOOOOOOOD', 'DOOOOOOOOOOOsOOOOOOD',
    '.DOOOOOOOOOOOOOOOOD.', '..DOOOOOOOOOOOOOOD..', '...DOOD......DOOD...', '...DDDD......DDDD...',
  ],
};
