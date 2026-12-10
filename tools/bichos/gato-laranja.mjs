import { gato } from './gato.mjs';

// no fim da lista: o config.ini guarda o índice, então quem já escolheu um bicho não muda
export default gato('GATO_LARANJA', 'Gatinho laranja',
  { O: 0xF29A3E, D: 0x7A3A12, T: 0xC4621C, L: 0xFFE9CF, K: 0x2B1A0E, W: 0xFFFFFF, r: 0xF29BB5, b: 0xF5D7B0 },
  {
    // listras de malhado: costas e rabo de lado; faixas nas costas de quem escala; "M" na testa
    lado: [[9, 6], [10, 6], [9, 9], [10, 9], [9, 12], [5, 1], [7, 3]],
    costas: [[4, 9], [4, 10], [5, 9], [5, 10], [8, 5], [8, 14], [10, 5], [10, 14], [14, 9]],
    frente: [[5, 6], [5, 8], [5, 9], [5, 11], [12, 3], [12, 14], [11, 18], [13, 16]],
  });
