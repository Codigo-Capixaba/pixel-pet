import { escalada, subir } from './comum.mjs';

export default {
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
};
