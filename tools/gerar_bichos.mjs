// Gera src/bichos.h: cada bicho é descrito uma vez e as poses saem das mesmas regras do original.
// Uso: node tools/gerar_bichos.mjs [--json saida.json]  (o json alimenta uma folha de conferência)
import { readFileSync, writeFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';

const W = 20, H = 16;
const raiz = fileURLToPath(new URL('..', import.meta.url));

// ---------- poses desenhadas à mão (de lado e de costas) ----------

// passada de lado: perna de trás e da frente avançam alternadas
function passada(corpo, linhas_perna, x_tras, x_frente) {
  return [[0, 0], [1, -1], [0, 0], [-1, 1]].map(([tras, frente]) => {
    const q = [...corpo];
    linhas_perna.forEach((y, j) => {
      const l = Array(W).fill('.'), pe = j === linhas_perna.length - 1 ? 'DDD' : 'DOD';
      [...pe].forEach((c, i) => { l[x_tras + tras + i] = c; l[x_frente + frente + i] = c; });
      q[y] = l.join('');
    });
    return q;
  });
}

const subir = (q, dy) => [...q.slice(-dy), ...Array(-dy).fill('.'.repeat(W))].slice(0, H);

// ginga: o corpo pende pro lado e um pé sai do chão
function ginga(q, pes) {
  return [0, 1, 0, -1].map((dx) => q.map((l, y) => {
    if (y >= pes) {
      if (dx === 0 || y < H - 1) return l;
      return [...l].map((c, x) => ((dx > 0) === (x < W / 2) ? '.' : c)).join('');
    }
    return dx > 0 ? '.' + l.slice(0, -1) : dx < 0 ? l.slice(1) + '.' : l;
  }));
}

// de costas na parede: uma pata da frente alta, a outra baixa, trocando
function escalada(q, xe, xd) {
  const esq = ['DD.', 'DOD', '.DO'], dir = ['.DD', 'DOD', 'OD.'];
  return [[0, 3], [3, 0]].map(([ye, yd]) => {
    const g = q.map((l) => [...l]);
    const pata = (forma, x0, y0) => forma.forEach((l, j) => [...l].forEach((c, i) => {
      if (c !== '.' && g[y0 + j][x0 + i] === '.') g[y0 + j][x0 + i] = c;
    }));
    pata(esq, xe, ye); pata(dir, xd, yd);
    return g.map((l) => l.join(''));
  });
}

// gato: o mesmo desenho serve pro cinza e pro laranja (que ganha listras 'T' por cima)
const GATO_LADO = [
  '....................', '....................', '.............D....D.', '.D..........DOD..DOD',
  'DOD.........DOODDOOD', 'DOD.........DOOOOKOD', '.DOD........DOOOOOrD', '..DOD.......DOOOOOOD',
  '...DODDDDDDDDOOOOOD.', '....DOOOOOOOOOOOOD..', '....DOOOOOOOOOOOOD..', '....DOOLLLLLLLOOOD..',
  '....DDDDDDDDDDDDDD..', '', '', '',
];
const GATO_COSTAS = [
  '....................', '......D......D......', '.....DOD....DOD.....', '.....DOODDDDOOD.....',
  '.....DOOOOOOOOD.....', '.....DOOOOOOOOD.....', '......DOOOOOOD......', '.....DOOOOOOOOD.....',
  '....DOOOOOOOOOOD....', '....DOOOOOOOOOOD....', '....DOOOOOOOOOOD....', '....DOOOOOOOOOOD....',
  '....DDOOOOOOOODD....', '...DOD..DOD...DOD...', '...DD...DOD....DD...', '.........DD.........',
];
const GATO_FRENTE = [
  '....................', '...D..........D.....', '..DOD........DOD....', '..DOOD......DOOD....',
  '..DOOODDDDDDOOOD....', '..DOOOOOOOOOOOOD....', '..DOKKOOOOOOKKOD....', '..DOKWOOOOOOKWOD....',
  'bbDOOOOOrrOOOOODbb..', '..DOOOOOOOOOOOOD...D', '...DOOLLLLLLOOD...DO', '..DOOLLLLLLLLOOD.DOD',
  '..DOOLLLLLLLLOODDOD.', '..DOOOLLLLLLOOODOD..', '...DDOODDDDOODDD....', '....DDD....DDD......',
];

// pinta 'T' nos pontos [y, x] que ainda são corpo ('O')
const listras = (linhas, pontos) => linhas.map((l, y) =>
  [...l].map((c, x) => (c === 'O' && pontos.some(([py, px]) => py === y && px === x) ? 'T' : c)).join(''));

function gato(id, nome, cores, riscos = { lado: [], costas: [], frente: [] }) {
  return {
    id, nome, olhos: [6, 7], olho: 'KW', pes: 14,
    manual: {
      ANDAR: { olhos: [5], cabeca: [12, 19], quadros: passada(listras(GATO_LADO, riscos.lado), [13, 14, 15], 4, 14) },
      ESCALANDO: { olhos: [4], cabeca: [5, 14], quadros: escalada(listras(GATO_COSTAS, riscos.costas), 2, 15) },
    },
    cores,
    px: listras(GATO_FRENTE, riscos.frente),
  };
}

// olho: letras do olho; fechado: letra da pálpebra; pes: 1ª linha dos pés; passo 'onda' = sem pé
const BICHOS = [
  gato('GATO', 'Gato', { O: 0x7C8190, D: 0x3A3D48, L: 0xDCDFE6, K: 0x1E1E24, W: 0xFFFFFF, r: 0xF29BB5, b: 0xB8BCC6 }),
  {
    id: 'SAPO', nome: 'Sapo', olhos: [4, 5], olho: 'K', pes: 14,
    manual: {
      ANDAR: {
        olhos: [5], cabeca: [11, 16], dys: [0, -1, -2, -1],
        quadros: [0, -1, -2, -1].map((dy) => subir(['....................', '....................', '....................', '....................', '............DDDD....', '...........DWWKWD...', '...........DWWKWD...', '.....DDDDDDDDOOOODD.', '....DOOOOOOOOOOOOOOD', '...DOOOOOOOOOOOOKKKD', '...DOOOOOOOOOOOOOOD.', '..DOOOODDDOOOLLLLD..', '..DOOODOOODLLLLLD...', '..DOODOOOOODDDDD....', '...DDOOOOODOD.DOD...', '....DDDDDDDD..DDD...'], dy)),
      },
      ESCALANDO: {
        olhos: [3], cabeca: [3, 16],
        quadros: escalada([
          '....................', '....................', '....DDDD....DDDD....', '...DOOOOD..DOOOOD...',
          '...DOOOODDDDOOOOD...', '..DOOOOOOOOOOOOOOD..', '.DOOOOOOOOOOOOOOOOD.', '.DOOOOOOOOOOOOOOOOD.',
          '.DOOOOOOOOOOOOOOOOD.', '..DOOOOOOOOOOOOOOD..', '..DOOOOOOOOOOOOOOD..', '.DOODOOOOOOOOOODOOD.',
          'DOOD.DOOOOOOOOD.DOOD', 'DOD...DOOOOOOD...DOD', 'DD.....DDDDDD.....DD', '....................',
        ], 1, 16),
      },
    },
    cores: { O: 0x5BAF63, D: 0x2F6B37, L: 0xCDEBB4, K: 0x1E2A1F, W: 0xFFFFFF },
    px: [
      '....................', '....................', '...DDDD......DDDD...', '..DWWWWD....DWWWWD..',
      '..DWKKWD....DWKKWD..', '..DWKKWDDDDDDWKKWD..', '.DOOOOOOOOOOOOOOOOD.', '.DOOOOOOOOOOOOOOOOD.',
      '.DOOKOOOOOOOOOOKOOD.', '.DOOOKKKKKKKKKKOOOD.', '..DOOOOOOOOOOOOOOD..', '.DOOOLLLLLLLLLLOOOD.',
      '.DOOLLLLLLLLLLLLOOD.', '..DOOLLLLLLLLLLOOD..', '.DOODDDDDDDDDDDDOOD.', 'DOOD............DOOD',
    ],
  },
  {
    id: 'FANTASMA', nome: 'Fantasminha', olhos: [5, 6], olho: 'K', pes: 13, passo: 'onda',
    cores: { O: 0xF4F1FA, D: 0x8C80A8, K: 0x2E2840, r: 0xF2B4C8 },
    px: [
      '....................', '......DDDDDDD.......', '....DDOOOOOOODD.....', '...DOOOOOOOOOOOD....',
      '..DOOOOOOOOOOOOOD...', '..DOOKKOOOOOKKOOD...', '..DOOKKOOOOOKKOOD...', '.DOOOOOOOOOOOOOOOD..',
      '.DOrrOOOOKOOOOrrOD..', '.DOOOOOOOOOOOOOOOD..', '.DOOOOOOOOOOOOOOOD..', '.DOOOOOOOOOOOOOOOD..',
      '.DOOOOOOOOOOOOOOOD..', '.DOOODOOOODOOOODOD..', '.DOD.DOOD.DOOD.DOD..', '..D...DD...DD...D...',
    ],
  },
  {
    id: 'PINGUIM', nome: 'Pinguim', olhos: [5], olho: 'KW', pes: 14, pe: 'Y',
    manual: {
      ANDAR: {
        olhos: [3], cabeca: [6, 14],
        quadros: ginga([
          '....................', '........DDDDD.......', '.......DOOOOOD......', '......DOOOOOWKD.....',
          '......DOOOOOOLYY....', '......DOOOOOLLD.....', '.....DOOOOOLLLD.....', '.....DOODOOLLLLD....',
          '.....DOODOOLLLLD....', '.....DOODOOLLLLD....', '.....DOOODOLLLLD....', '.....DOOOOOLLLLD....',
          '......DOOOOLLLD.....', '......DDOOOOODD.....', '.......YYY.YYY......', '......YYYY.YYYY.....',
        ], 14),
      },
      ESCALANDO: {
        olhos: [4], cabeca: [3, 15],
        quadros: escalada([
          '....................', '......DDDDDDD.......', '.....DOOOOOOOD......', '....DOOOOOOOOOD.....',
          '....DOOOOOOOOOD.....', '...DOOOOOOOOOOOD....', '...DOOOOOOOOOOOD....', '...DOOOOOOOOOOOD....',
          '...DOOOOOOOOOOOD....', '...DOOOOOOOOOOOD....', '...DOOOOOOOOOOOD....', '....DOOOOOOOOOD.....',
          '....DOOOOOOOOOD.....', '.....DDDDDDDDD......', '....YYYY...YYYY.....', '....................',
        ], 1, 15),
      },
    },
    cores: { O: 0x2B3442, D: 0x10151C, L: 0xF4F4F0, K: 0x10151C, W: 0xFFFFFF, Y: 0xF5A623 },
    px: [
      '....................', '.....DDDDDDDDD......', '....DOOOOOOOOOD.....', '...DOOOOOOOOOOOD....',
      '...DOOLLLOLLLOOD....', '...DOLWKLOLWKLOD....', '...DOLLLLYLLLLOD....', '..DOOLLLYYYLLLOOD...',
      '..DOLLLLLLLLLLLOD...', '.DOOLLLLLLLLLLLOOD..', 'DOODLLLLLLLLLLLDOOD.', 'DD.DOLLLLLLLLLOD.DD.',
      '...DOLLLLLLLLLOD....', '...DOOLLLLLLLOOD....', '....DDOOOOOOODD.....', '...YYYY.....YYYY....',
    ],
  },
  {
    id: 'ROBO', nome: 'Robozinho', olhos: [5, 6], olho: 'C', fechado: 'C', pes: 14, costas: 'Y',
    cores: { O: 0xA9B4C2, D: 0x3B4250, L: 0xDDE3EA, K: 0x1F2733, C: 0x5FE3E0, Y: 0xF5C26B, R: 0xE5534B },
    px: [
      '.........Y..........', '.........D..........', '.....DDDDDDDDDD.....', '....DLLLLLLLLLLD....',
      '...DOKKKKKKKKKKOD...', '..DDOKCCKKKKCCKODD..', '..DOOKCCKKKKCCKOOD..', '..DDOKKKCCCCKKKODD..',
      '...DOOOOOOOOOOOOD...', '....DDDDDDDDDDDD....', '...DOLLLLLLLLLLOD...', '..DOOLLYLLLLRLLOOD..',
      '..DOOLLLLLLLLLLOOD..', '...DOOOOOOOOOOOOD...', '....DDOODDDDOODD....', '....DDDD....DDDD....',
    ],
  },
  {
    id: 'GOTA', nome: 'Gotinha', olhos: [8, 9], olho: 'KW', pes: 14, passo: 'onda',
    cores: { O: 0x5DA9E9, D: 0x2C6CA8, L: 0xBFE1FA, K: 0x14304A, W: 0xFFFFFF, r: 0xF2A7C0 },
    px: [
      '....................', '....................', '.........DD.........', '........DLOD........',
      '.......DLOOOD.......', '......DLOOOOOD......', '.....DLLOOOOOOD.....', '....DLOOOOOOOOOD....',
      '...DOOKKOOOOKKOOD...', '..DOOOKWOOOOKWOOOD..', '.DOOOOOOOKKOOOOOOOD.', '.DOrrOOOOOOOOOOrrOD.',
      'DOOOOOOOOOOOOOOOOOOD', 'DOOOOOOOOOOOOOOOOOOD', '.DDOOOOOOOOOOOOOODD.', '...DDDDDDDDDDDDDD...',
    ],
  },
  {
    id: 'CHICO', nome: 'Chico', olhos: [5, 6], olho: 'KW', pes: 14, costas: 'E',
    // salsicha: anda de lado (corpo comprido) e escala de costas; cabeca = onde o fone vai
    manual: {
      ANDAR: {
        olhos: [5], cabeca: [11, 19],
        quadros: [[0, 0], [1, -1], [0, 0], [-1, 1]].map(([tras, frente]) => {
          const pernas = (y) => {
            const l = Array(W).fill('.');
            const pe = y === 14 ? 'DOD' : 'DDD';
            [...pe].forEach((c, i) => { l[4 + tras + i] = c; l[13 + frente + i] = c; });
            return l.join('');
          };
          return [
            '....................', '....................', '....................', '.............DDDD...',
            '............DOOOOD..', '............DOOKWOD.', '..D........DEEOOOODD', '.DOD.......DEEOOOONN',
            '.DOD..DDDDDDEEOOOODD', '..DODDOOOOOOEEDOOD..', '...DOOOOOOOOEEDDD...', '...DOOOOOOOOOOLLD...',
            '...DOOOOOOOOOOLLD...', '....DDDDDDDDDDDD....', pernas(14), pernas(15),
          ];
        }),
      },
      ESCALANDO: {
        olhos: [3, 4], cabeca: [5, 14],
        quadros: [
          ['...DD...............', '...DOD..DDDD........', '....DODDOOOODD..DD..', '....DEDOOOOOODEDOD..',
           '...DEEDOOOOOODEED...', '...DEEDOOOOOODEED...', '....DDDOOOOOODDD....', '......DOOOOOOD......',
           '.....DOOOOOOOOD.....', '.....DOOOOOOOOD.....', '.....DOOOOOOOOD.....', '.....DOOOOOOOOD.....',
           '....DDOOOOOOOODD....', '...DOD.DOOOOD.DD....', '...DD....DOD........', '.........DD.........'],
          ['...............DD...', '........DDDD..DOD...', '..DD..DDOOOODDOD....', '..DODEDOOOOOODED....',
           '...DEEDOOOOOODEED...', '...DEEDOOOOOODEED...', '....DDDOOOOOODDD....', '......DOOOOOOD......',
           '.....DOOOOOOOOD.....', '.....DOOOOOOOOD.....', '.....DOOOOOOOOD.....', '.....DOOOOOOOOD.....',
           '....DDOOOOOOOODD....', '....DD.DOOOOD.DOD...', '........DOD....DD...', '.........DD.........'],
        ],
      },
    },
    cores: { O: 0xB8642F, D: 0x5E2E14, L: 0xF6EEE6, E: 0x874220, K: 0x2A160C, W: 0xFFFFFF, N: 0x161214 },
    px: [
      '..............DD....', '......DDDDDDDDOD....', '.....DOOOLOOOOOD....', '..DDDOOOOLOOOOODDD..',
      '.DEEDOOOOLOOOOODEED.', '.DEEDOKWOLOOKWODEED.', '.DEEDOKKOLOOKKODEED.', '.DEEDOOOOLLOOOODEED.',
      '.DEEDOOOLLLLOOODEED.', '..DEDOOOLNNLOOODED..', '..DEDOLOONNOOLODED..', '...DOOLLLLLLLLOOD...',
      '...DOOLLLLLLLLOOD...', '...DOOOLLLLLLOOOD...', '....DDOODDDDOODD....', '.....DDD....DDD.....',
    ],
  },
  {
    id: 'GEMINI', nome: 'Gemini', olhos: [6, 7], olho: 'KW', pes: 13, passo: 'onda',
    cores: { O: 0x4A8BF5, M: 0x6F7FE6, V: 0x9B6FD8, D: 0x232C6B, L: 0xC2DBFF, K: 0x14183A, W: 0xFFFFFF, r: 0xF29BB8 },
    px: [
      '.........OO.........', '.........LO.........', '........OLOO........', '........OLOO........',
      '.......OOLOOO.......', '......OOOOOMMM......', '....OOOKWOMKWMMM....', 'OLLLLOOKKMMKKMVVVVVV',
      'OOOOOOrMMMMMMrVVVVVV', '....OMMMMKKVVVVV....', '......MMMMVVVV......', '.......MVVVVV.......',
      '........VVVV........', '........VVVV........', '.........VV.........', '.........VV.........'
    ],
  },
  // no fim da lista: o config.ini guarda o índice, então quem já escolheu um bicho não muda
  gato('GATO_LARANJA', 'Gatinho laranja',
    { O: 0xF29A3E, D: 0x7A3A12, T: 0xC4621C, L: 0xFFE9CF, K: 0x2B1A0E, W: 0xFFFFFF, r: 0xF29BB5, b: 0xF5D7B0 },
    {
      // listras de malhado: costas e rabo de lado; faixas nas costas de quem escala; "M" na testa
      lado: [[9, 6], [10, 6], [9, 9], [10, 9], [9, 12], [5, 1], [7, 3]],
      costas: [[4, 9], [4, 10], [5, 9], [5, 10], [8, 5], [8, 14], [10, 5], [10, 14], [14, 9]],
      frente: [[5, 6], [5, 8], [5, 9], [5, 11], [12, 3], [12, 14], [11, 18], [13, 16]],
    }),
];

const POSES = ['PARADO', 'ANDAR', 'SENTADO', 'DORMINDO', 'PEGO', 'CAINDO', 'POUSO', 'PULO',
  'ACENO', 'TRABALHANDO', 'ESCALANDO', 'CHUTANDO', 'OUVINDO'];
const QUADROS = [2, 4, 1, 2, 2, 1, 1, 3, 3, 3, 2, 1, 2];
const RESERVADAS = 'PpGg'; // fone e notebook usam a PALETA global

// ---------- grade ----------

const grade = (linhas) => linhas.map((l) => [...l]);
const copia = (g) => g.map((l) => [...l]);
const vazia = () => Array.from({ length: H }, () => Array(W).fill('.'));
const pintar = (g, x, y, c, so_vazio = false) => {
  if (x < 0 || x >= W || y < 0 || y >= H) return;
  if (so_vazio && g[y][x] !== '.') return;
  g[y][x] = c;
};
const bordas = (linha) => {
  let l = -1, r = -1;
  linha.forEach((c, x) => { if (c !== '.') { if (l < 0) l = x; r = x; } });
  return [l, r];
};
const cheios = (linha) => linha.filter((c) => c !== '.').length;

function deslocar_x(g, linhas, dx, coluna_min = 0) {
  for (const y of linhas) {
    const velha = [...g[y]];
    for (let x = coluna_min; x < W; x++) g[y][x] = '.';
    for (let x = coluna_min; x < W; x++) if (velha[x] !== '.') pintar(g, x + dx, y, velha[x]);
  }
}

// ---------- rosto ----------

function piscar(b, g, dy = 0) {
  const ultima = b.olhos[b.olhos.length - 1] + dy;
  for (const y0 of b.olhos) {
    const y = y0 + dy, l = [...g[y]];
    for (let x = 0; x < W; x++) {
      if (!b.olho.includes(l[x])) continue;
      if (y === ultima) { g[y][x] = b.fechado ?? 'K'; continue; }
      let v = 'O';
      for (let d = 1; d < W; d++) {
        const e = l[x - d], f = l[x + d];
        if (e && !b.olho.includes(e)) { v = e; break; }
        if (f && !b.olho.includes(f)) { v = f; break; }
      }
      g[y][x] = v;
    }
  }
  return g;
}

// olho arregalado: brilho no canto de cada olho escuro da 1ª linha
function surpreso(b, g, dy = 0) {
  const y = b.olhos[0] + dy;
  for (let x = 0; x < W; x++) {
    if (g[y][x] !== 'K' || !b.olho.includes('W')) continue;
    const ini = x;
    while (x + 1 < W && 'KW'.includes(g[y][x + 1])) x++;
    const corrida = g[y].slice(ini, x + 1);
    if (corrida.length >= 2 && !corrida.includes('W')) g[y][x] = 'W';
  }
  return g;
}

// ---------- corpo ----------

const linhas_pe = (b) => Array.from({ length: H - b.pes }, (_, i) => b.pes + i);

function levantar_pe(b, g, esquerdo) {
  for (const y of linhas_pe(b))
    for (let x = esquerdo ? 0 : W / 2; x < (esquerdo ? W / 2 : W); x++) {
      if (g[y][x] === '.') continue;
      g[y][x] = y === H - 1 ? '.' : 'D';
    }
  return g;
}

function andar(b) {
  const base = grade(b.px);
  if (b.passo === 'onda') {
    const q = [0, 1, 0, -1].map((dx) => { const g = copia(base); deslocar_x(g, linhas_pe(b), dx); return g; });
    return q;
  }
  return [copia(base), levantar_pe(b, copia(base), true), copia(base), levantar_pe(b, copia(base), false)];
}

function sentar(b) {
  const base = grade(b.px), g = vazia();
  if (b.passo === 'onda') {
    for (let y = 0; y < H - 1; y++) g[y + 1] = [...base[y]];
    g[H - 1] = g[H - 1].map((c) => (c === '.' ? '.' : 'D'));
    return g;
  }
  for (let y = 0; y < b.pes; y++) g[y + 1] = [...base[y]];
  g[b.pes] = g[b.pes].map((c) => (c === '.' ? '.' : 'D'));
  const [l, r] = bordas(g[b.pes]), pe = b.pe ?? 'O';
  for (let y = b.pes + 1; y < H; y++) {
    ['D', pe, pe, 'D'].forEach((c, i) => { pintar(g, l - 1 + i, y, c); pintar(g, r - 2 + i, y, c); });
  }
  return g;
}

function pego(b) {
  const f0 = surpreso(b, grade(b.px)), f1 = copia(f0);
  deslocar_x(f1, linhas_pe(b), -1);
  return [f0, f1];
}

// amassa tirando 2 linhas do corpo abaixo dos olhos (repetidas primeiro); a cabeça desce 2
function amassar(b) {
  const base = grade(b.px), ini = b.olhos[b.olhos.length - 1] + 1;
  const cand = [];
  for (let y = b.pes - 2; y >= ini; y--) if (base[y].join('') === base[y + 1].join('')) cand.push(y);
  for (let y = b.pes - 2; y >= ini && cand.length < 2; y--) if (!cand.includes(y)) cand.push(y);
  const fica = base.filter((_, y) => !cand.slice(0, 2).includes(y));
  while (fica.length < H) fica.unshift(Array(W).fill('.'));
  return fica;
}

function acenar(b) {
  const base = grade(b.px), [, r] = bordas(base[b.olhos[0]]);
  const x0 = Math.min(r + 1, W - 3), pata = ['.D.', 'DOD', 'DOD'];
  return [-2, -3, -1].map((dy) => {
    const g = copia(base), y0 = Math.max(0, b.olhos[0] + dy);
    pata.forEach((l, j) => [...l].forEach((c, i) => { if (c !== '.') pintar(g, x0 + i, y0 + j, c); }));
    return g;
  });
}

function trabalhar(b, notebook) {
  return notebook.map((nb) => {
    const g = sentar(b);
    nb.forEach((l, y) => [...l].forEach((c, x) => { if ('gGW'.includes(c) && y >= 10) g[y][x] = c; }));
    return g;
  });
}

// de costas: só contorno, corpo e o que ainda aparece por trás (orelha, antena)
function escalar(b) {
  const costas = grade(b.px);
  for (let y = 0; y < b.pes; y++)
    for (let x = 0; x < W; x++) {
      const c = costas[y][x];
      if (c !== '.' && c !== 'D' && !(b.costas ?? '').includes(c)) costas[y][x] = 'O';
    }
  let topo = 0;
  while (topo < H && cheios(costas[topo]) < 6) topo++;
  const y0 = Math.max(0, topo - 2);
  const esq = ['DD.', 'DOD', '.DO'], dir = ['.DD', 'DOD', 'OD.'];
  return [[esq, 1, true], [dir, W - 4, false]].map(([pata, x0, pe_esq]) => {
    const g = copia(costas);
    pata.forEach((l, j) => [...l].forEach((c, i) => { if (c !== '.') pintar(g, x0 + i, y0 + j, c); }));
    if (b.passo === 'onda') deslocar_x(g, linhas_pe(b), pe_esq ? 1 : -1);
    else levantar_pe(b, g, pe_esq);
    return g;
  });
}

function chutar(b) {
  const g = grade(b.px);
  deslocar_x(g, linhas_pe(b), b.passo === 'onda' ? 1 : 2, W / 2);
  return g;
}

// balanço da música: corpo desce 1, pés ficam
function balancar(b) {
  const base = grade(b.px), g = copia(base);
  for (let y = b.pes - 1; y >= 1; y--) g[y] = [...base[y - 1]];
  g[0] = Array(W).fill('.');
  return g;
}

// ---------- fone ----------

// cab (poses desenhadas à mão): olhos e colunas da cabeça, pra não abraçar o corpo de lado
function fone(b, g0, dy, cab) {
  const olhos = cab?.olhos ?? b.olhos, x0 = cab?.cabeca[0] ?? 0, x1 = cab?.cabeca[1] ?? W - 1;
  const g = copia(g0), e0 = olhos[0] + dy, e1 = olhos[olhos.length - 1] + dy;
  const bordas = (linha) => {
    let l = -1, r = -1;
    for (let x = x0; x <= x1; x++) if (linha[x] !== '.') { if (l < 0) l = x; r = x; }
    return [l, r];
  };
  const cheios = (linha) => linha.slice(x0, x1 + 1).filter((c) => c !== '.').length;
  let topo = 0;
  while (topo < H && cheios(g[topo]) < (cab ? 3 : 6)) topo++;
  const arco = topo - 1;
  if (arco >= 0) {
    const [l, r] = bordas(g[topo]);
    for (let x = l - 1; x <= r + 1; x++) pintar(g, x, arco, 'P', true);
  }
  for (let y = topo; y < e0 - 1; y++) {
    const [l, r] = bordas(g[y]);
    for (const x of [l - 2, l - 1, r + 1, r + 2]) pintar(g, x, y, 'P', true);
  }
  const [l, r] = bordas(g0[e0]);
  for (let y = e0 - 1; y <= e1 + 1; y++) {
    pintar(g, l - 2, y, 'P'); pintar(g, l - 1, y, 'P'); pintar(g, l, y, 'p');
    pintar(g, r, y, 'p'); pintar(g, r + 1, y, 'P'); pintar(g, r + 2, y, 'P');
  }
  return g;
}

// ---------- montagem ----------

function notebook_do_original() {
  const s = readFileSync(`${raiz}src/sprites.h`, 'utf8');
  const bloco = s.match(/SPR_TRABALHANDO\[\]\[SPR_H\] = \{([\s\S]*?)\n\};/)[1];
  return bloco.split(/\n    \},?/).map((q) => [...q.matchAll(/"([^"]+)"/g)].map((m) => m[1])).filter((q) => q.length);
}

function poses(b, notebook) {
  const base = grade(b.px), pulo_meio = pego(b)[0];
  const lista = {
    PARADO: [[base, 0], [piscar(b, copia(base)), 0]],
    ANDAR: andar(b).map((g) => [g, 0]),
    SENTADO: [[sentar(b), 1]],
    DORMINDO: [[piscar(b, sentar(b), 1), 1], [piscar(b, sentar(b), 1), 1]],
    PEGO: pego(b).map((g) => [g, 0]),
    CAINDO: [[pulo_meio, 0]],
    POUSO: [[amassar(b), 2]],
    PULO: [[amassar(b), 2], [pulo_meio, 0], [copia(base), 0]],
    ACENO: acenar(b).map((g) => [g, 0]),
    TRABALHANDO: trabalhar(b, notebook).map((g) => [g, 1]),
    ESCALANDO: escalar(b).map((g) => [g, 0]),
    CHUTANDO: [[chutar(b), 0]],
    OUVINDO: [[base, 0], [balancar(b), 1]],
  };
  for (const [p, m] of Object.entries(b.manual ?? {})) lista[p] = m.quadros.map((q, i) => [grade(q), m.dys?.[i] ?? 0, m]);
  const sem = {}, com = {};
  for (const p of POSES) {
    sem[p] = lista[p].map(([g]) => g.map((l) => l.join('')));
    com[p] = lista[p].map(([g, dy, cab]) => fone(b, g, dy, cab).map((l) => l.join('')));
  }
  sem.OUVINDO = com.OUVINDO;
  return { sem, com };
}

function validar(b, quadros) {
  const ok = new Set([...Object.keys(b.cores), ...RESERVADAS, 'W', '.']);
  for (const c of RESERVADAS) if (c in b.cores) throw new Error(`${b.nome}: '${c}' é reservada`);
  for (const [p, qs] of Object.entries(quadros))
    qs.forEach((q, i) => {
      if (q.length !== H) throw new Error(`${b.nome} ${p}[${i}]: ${q.length} linhas`);
      q.forEach((l, y) => {
        if (l.length !== W) throw new Error(`${b.nome} ${p}[${i}] linha ${y}: ${l.length} colunas`);
        for (const c of l) if (!ok.has(c)) throw new Error(`${b.nome} ${p}[${i}]: letra '${c}' sem cor`);
      });
    });
}

const hex = (n) => `0x${n.toString(16).toUpperCase().padStart(6, '0')}`;
const matriz = (nome, qs) =>
  `static const char *const ${nome}[][SPR_H] = {\n` +
  qs.map((q) => `    {\n${q.map((l) => `        "${l}",`).join('\n')}\n    }`).join(',\n') + '\n};\n';

const notebook = notebook_do_original();
let saida = `/* Gerado por tools/gerar_bichos.mjs; não editar à mão. Incluir depois de sprites.h. */
#ifndef BICHOS_H
#define BICHOS_H

#include <stddef.h>

enum { ${POSES.map((p) => `P_${p}`).join(', ')}, N_POSES };
typedef struct { const char *const (*q)[SPR_H]; int n; } Pose;
typedef struct { const wchar_t *nome; const Cor *paleta; int ncores; Pose pose[N_POSES], fone[N_POSES]; } Bicho;

`;
const json = [];
const linhas_tabela = [];
const orig = (p) => `SPR_${p === 'OUVINDO' ? 'OUVINDO' : p}`;
linhas_tabela.push(`    { L"Original", PALETA, NQ(PALETA),\n      { ${POSES.map((p) => `{ ${orig(p)}, NQ(${orig(p)}) }`).join(', ')} },\n      { ${POSES.map((p) => { const n = p === 'OUVINDO' ? 'SPR_OUVINDO' : `SPR_${p}_FONE`; return `{ ${n}, NQ(${n}) }`; }).join(', ')} } }`);

for (const b of BICHOS) {
  const { sem, com } = poses(b, notebook);
  validar(b, sem); validar(b, com);
  POSES.forEach((p, i) => {
    if (sem[p].length !== QUADROS[i]) throw new Error(`${b.nome} ${p}: ${sem[p].length} quadros`);
  });
  saida += `static const Cor PAL_${b.id}[] = { ${Object.entries(b.cores).map(([c, v]) => `{ '${c}', ${hex(v)} }`).join(', ')} };\n`;
  for (const p of POSES) {
    saida += matriz(`B_${b.id}_${p}`, sem[p]);
    if (p !== 'OUVINDO') saida += matriz(`B_${b.id}_${p}_FONE`, com[p]);
  }
  const nome = b.nome.replace(/[^\x20-\x7e]/g, (c) => `\\x${c.charCodeAt(0).toString(16).padStart(4, '0')}`);
  linhas_tabela.push(`    { L"${nome}", PAL_${b.id}, NQ(PAL_${b.id}),\n      { ${POSES.map((p) => `{ B_${b.id}_${p}, NQ(B_${b.id}_${p}) }`).join(', ')} },\n      { ${POSES.map((p) => { const n = p === 'OUVINDO' ? `B_${b.id}_OUVINDO` : `B_${b.id}_${p}_FONE`; return `{ ${n}, NQ(${n}) }`; }).join(', ')} } }`);
  json.push({ nome: b.nome, cores: Object.fromEntries(Object.entries(b.cores).map(([c, v]) => [c, `#${hex(v).slice(2)}`])), sem, com });
}

saida += `\nstatic const Bicho BICHOS[] = {\n${linhas_tabela.join(',\n')}\n};\n#define N_BICHOS NQ(BICHOS)\n\n#endif\n`;
writeFileSync(`${raiz}src/bichos.h`, saida);
const i = process.argv.indexOf('--json');
if (i > 0) writeFileSync(process.argv[i + 1], JSON.stringify(json));
console.log(`src/bichos.h: ${BICHOS.length} bichos, ${(saida.length / 1024).toFixed(0)} KB`);
