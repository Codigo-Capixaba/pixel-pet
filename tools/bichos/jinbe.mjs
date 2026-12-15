import { escalada } from './comum.mjs';

// Jinbe: homem-peixe azul de coque, presas pra cima, costeletas creme, quimono laranja e capa vermelha. No app ele
// aparece em alta definição (tools/gerar_jinbe.py); este desenho é a reserva. De costas: cabelo solto e a capa.
const COSTAS = [
  '.........DD.........', '.......DDYYDD.......', '.....DDDSDDSDDD.....', '....DDDDSDDSDDDD....',
  '...DDDDDSDDSDDDDD...', '..DDDDDDSDDSDDDDDD..', '..DDDDDDSDDSDDDDDD..', '..DDDDDDDDDDDDDDDD..',
  '..DDDDDRRRRRRDDDDD..', '...DDRRRRRRRRRRDD...', '...DRRRRRRRRRRRRD...', '...DRRrRRrrRRrRRD...',
  '..DRRRrRRrrRRrRRRD..', '..DRRRrRRrrRRrRRRD..', '..DDDDDDDDDDDDDDDD..', '....DDDD............',
];

export default {
  id: 'JINBE', nome: 'Jinbe', olhos: [6], olho: 'K', pes: 15, ritmo: 5,
  manual: { ESCALANDO: { quadros: escalada(COSTAS, 1, 16) } },
  cores: {
    D: 0x141418, S: 0xA4A4AC, Y: 0xF5B82E, B: 0x41C4FF, b: 0x0E9BE8, C: 0xFFEBB0, W: 0xFFFFFF, K: 0x141419,
    O: 0xFF980A, R: 0xF2453A, r: 0xB8302A, V: 0x6C3BBA,
  },
  px: [
    '.........DD.........', '.......DDYYDD.......', '.....DDDSDDSDDD.....', '....DDDDSDDSDDDD....',
    '...DDBBBBBBBBBBDD...', '..DDBCCBBBBBBCCBDD..', '..DBBBKBBBBBBKBBBD..', '.DDCBBBBBBBBBBBBCDD.',
    '.DCCBWBbbbbbbBWBCCD.', '.DDCBWbBBBBBBbWBCDD.', '..DRBBBBBDDBBBBBRD..', '..DOODDBRBBRBDDOOD..',
    '..DOOOODDRRDDOOOOD..', '..DBVVVVVWWVVVVVBD..', '...DOOWOOOOOOWOOD...', '....DDDD....DDDD....',
  ],
};
