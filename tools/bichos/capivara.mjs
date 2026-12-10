import { escalada, passada } from './comum.mjs';

// de lado, virada pra direita: corpo de barril, cabeça longa e focinho escuro; as pernas vêm da passada
const LADO = [
  '....................', '.............V......', '............AAAA....', '............AAAA.DD.',
  '......DDDDDDDDDODD..', '.....DOOOOOOOOOOKOOD', '....DOOOOOOOOOOOOOOD', '...DOOOOOOOOOOOOOOTT',
  '...DOOOOOOOOOOOOOOTT', '...DOOOOOOOOOOOOOODD', '...DOOOOOOOOOOOOOOD.', '...DOOLLLLLLLLOOOOD.',
  '....DDDDDDDDDDDDDD..', '', '', '',
];
const COSTAS = [
  '.........V..........', '......D.AAAA.D......', '.....DODAAAADOD.....', '.....DOODDDDOOD.....',
  '.....DOOOOOOOOD.....', '......DOOOOOOD......', '.....DOOOOOOOOD.....', '....DOOOOOOOOOOD....',
  '...DOOOOOOOOOOOOD...', '...DOOOOOOOOOOOOD...', '...DOOOOOOOOOOOOD...', '...DOOOOOOOOOOOOD...',
  '...DDOOOOOOOOOODD...', '....DDDOOOOOODDD....', '.....DD......DD.....', '....................',
];

export default {
  id: 'CAPIVARA', nome: 'Capivara', olhos: [5], olho: 'K', pes: 14,
  manual: {
    ANDAR: { olhos: [5], cabeca: [12, 19], quadros: passada(LADO, [13, 14, 15], 5, 14) },
    ESCALANDO: { olhos: [4], cabeca: [5, 14], quadros: escalada(COSTAS, 2, 15) },
  },
  cores: { O: 0xB07A4A, D: 0x5A3A22, L: 0xD9B98A, T: 0x3E2A1C, A: 0xFF8A2A, V: 0x4CC44A, K: 0x1B1008, W: 0xFFFFFF, r: 0xE8A08A },
  // de frente: cabeça alta e estreita, focinho escuro largo, ombros mais largos que a cabeça
  px: [
    '.........V..........', '.....DD.AAAA.DD.....', '....DOODAAAADOOD....', '....DOODDDDDDOOD....',
    '....DOOOOOOOOOOD....', '....DOOKOOOOKOOD....', '....DOOOOOOOOOOD....', '....DOOOTTTTOOOD....',
    '....DOOOTTTTOOOD....', '....DOOLLLLLLOOD....', '...DOOOOOOOOOOOOD...', '..DOOOOOOOOOOOOOOD..',
    '..DOOOOOOOOOOOOOOD..', '..DOOOLLLLLLLLOOOD..', '...DOOD......DOOD...', '...DDDD......DDDD...',
  ],
};
