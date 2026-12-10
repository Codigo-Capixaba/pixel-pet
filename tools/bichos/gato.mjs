import { escalada, passada } from './comum.mjs';

// gato: o mesmo desenho serve pro cinza e pro laranja (que ganha listras 'T' por cima)
export const GATO_LADO = [
  '....................', '....................', '.............D....D.', '.D..........DOD..DOD',
  'DOD.........DOODDOOD', 'DOD.........DOOOOKOD', '.DOD........DOOOOOrD', '..DOD.......DOOOOOOD',
  '...DODDDDDDDDOOOOOD.', '....DOOOOOOOOOOOOD..', '....DOOOOOOOOOOOOD..', '....DOOLLLLLLLOOOD..',
  '....DDDDDDDDDDDDDD..', '', '', '',
];
export const GATO_COSTAS = [
  '....................', '......D......D......', '.....DOD....DOD.....', '.....DOODDDDOOD.....',
  '.....DOOOOOOOOD.....', '.....DOOOOOOOOD.....', '......DOOOOOOD......', '.....DOOOOOOOOD.....',
  '....DOOOOOOOOOOD....', '....DOOOOOOOOOOD....', '....DOOOOOOOOOOD....', '....DOOOOOOOOOOD....',
  '....DDOOOOOOOODD....', '...DOD..DOD...DOD...', '...DD...DOD....DD...', '.........DD.........',
];
export const GATO_FRENTE = [
  '....................', '...D..........D.....', '..DOD........DOD....', '..DOOD......DOOD....',
  '..DOOODDDDDDOOOD....', '..DOOOOOOOOOOOOD....', '..DOKKOOOOOOKKOD....', '..DOKWOOOOOOKWOD....',
  'bbDOOOOOrrOOOOODbb..', '..DOOOOOOOOOOOOD...D', '...DOOLLLLLLOOD...DO', '..DOOLLLLLLLLOOD.DOD',
  '..DOOLLLLLLLLOODDOD.', '..DOOOLLLLLLOOODOD..', '...DDOODDDDOODDD....', '....DDD....DDD......',
];

// pinta 'T' nos pontos [y, x] que ainda são corpo ('O')
export const listras = (linhas, pontos) => linhas.map((l, y) =>
  [...l].map((c, x) => (c === 'O' && pontos.some(([py, px]) => py === y && px === x) ? 'T' : c)).join(''));

export function gato(id, nome, cores, riscos = { lado: [], costas: [], frente: [] }) {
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


export default gato('GATO', 'Gato', { O: 0x7C8190, D: 0x3A3D48, L: 0xDCDFE6, K: 0x1E1E24, W: 0xFFFFFF, r: 0xF29BB5, b: 0xB8BCC6 });
