import { escalada, ginga } from './comum.mjs';

export default {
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
};
