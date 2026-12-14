import { escalada, passada } from './comum.mjs';

// Shih Tzu caramelo: topete preso com presilha âmbar (A/a), orelhas peludas mais escuras (E) caindo dos
// lados, barba e focinho creme (L), nariz marrom (N), olhos grandes. De frente parado; anda de lado, com
// o rabo de pluma pra cima e a franja do pelo cobrindo as pernas; escala de costas com o topete aparecendo.

// de lado, virado pra direita; as pernas (curtinhas, embaixo da franja) vêm da passada
const LADO = [
  '....................', '..............DD....', '.............DOOD...', '...........DDAaADD..',
  '..........DOOOOOOOD.', '..DD.....DEEOOOOKKOD', '.DOOD....DEEOOOOKWON', '.DOEOD...DEEEOOOLLLD',
  '..DOEOD..DEEEOLLLLD.', '...DOOODDDEEEDLLLD..', '...DOOOOOOEEEDLLD...', '...DOOOOOOOOOOLD....',
  '...DOOOOOOOOOOOOD...', '...DLLLLLLLLLLLLD...', '', '',
];

// de costas na parede: topete com a presilha, orelhas, e a pluma do rabo embaixo
const COSTAS = [
  '........DDDD........', '.......DAaaAD.......', '....DDDDOOOODDDD....', '...DOOOOOOOOOOOOD...',
  '..DEOOOOOOOOOOOOED..', '.DEEOOOOOOOOOOOOEED.', '.DEEOOOOOOOOOOOOEED.', '.DEEDOOOOOOOOOODEED.',
  '..DDDOOOOOOOOOODDD..', '....DOOOOOOOOOOD....', '....DOOOOOOOOOOD....', '....DOOOEEEEOOOD....',
  '....DOOEEEEEEOOD....', '....DDOOEEEEOODD....', '.....DD.DEED.DD.....', '.........DD.........',
];

export default {
  id: 'SHIH_TZU', nome: 'Shih Tzu', olhos: [5, 6], olho: 'KW', pes: 14, costas: 'EAa',
  manual: {
    ANDAR: { olhos: [5, 6], cabeca: [9, 19], quadros: passada(LADO, [14, 15], 4, 13) },
    ESCALANDO: { olhos: [5], cabeca: [4, 15], quadros: escalada(COSTAS, 2, 15) },
  },
  cores: {
    O: 0xD9A066, D: 0x6B4122, E: 0xB0743E, L: 0xF3D7AE, K: 0x1E140E, W: 0xFFFFFF, N: 0x5A3426,
    A: 0xF2B44A, a: 0xB8742A,
  },
  px: [
    '.........DD.........', '........DOOD........', '.....DDDAaaADDD.....', '...DDOOOOOOOOOODD...',
    '..DEOOOOOOOOOOOOED..', '.DEEOOKKOOOOKKOOEED.', '.DEEOOKWOOOOKWOOEED.', '.DEEOOOOLNNLOOOOEED.',
    '.DEEEOOLLLLLLOOEEED.', '.DEEEOLLLLLLLLOEEED.', '..DEEDLLLLLLLLDEED..', '..DEEDOLLLLLLODEED..',
    '...DDOOOLLLLOOODD...', '...DOOOOOOOOOOOOD...', '....DDOODDDDOODD....', '.....DDD....DDD.....',
  ],
};
