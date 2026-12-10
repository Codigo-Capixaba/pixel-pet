import { W } from './comum.mjs';

export default {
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
};
