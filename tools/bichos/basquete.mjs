import { H, W, colar, espelhar, subir, tirar_linhas } from './comum.mjs';

// bola de basquete: S = costura; braços curtos fora do círculo (colunas 0-1 e 17-18, linhas 8-11).
// Linhas 9 e 10 iguais de propósito: é delas que o amassar (pouso) tira uma, sem cortar o braço.
export const BOLA = [
  '....................', '.......DDDDD........', '.....DDLLSOODD......', '....DSOOOSOOOSD.....',
  '...DSOWWOSOWWOSD....', '...DSOWKOSOWKOSD....', '..DOSOWKOSOWKOSOD...', '..DOSOOOOSOOOOSOD...',
  '.DDSSSSSSSSSSSSSDD..', 'DODOSOOOOSOOOOSODOD.', 'DODOSOOOOSOOOOSODOD.', '.DDDSOOOOSOOOOSDDD..',
  '...DSOOOOSOOOOSD....', '....DSOOOSOOOSD.....', '.....DDOOSOODD......', '.......DDDDD........',
];

// gorro de Natal (só o Basquete): V vermelho, v contorno, B pelúcia, b sombra da pelúcia. Fica nas linhas
// 0-3, por cima do topo da bola; a pelúcia na linha 3 encosta nos olhos (4-6) sem cobrir. A ponta cai
// pra direita e o pompom fica pendurado fora da cabeça (colunas 16-19), longe dos olhos e das costuras.
export const GORRO = ['......vvvvvvv.......', '.....vVVVVVVVvvv....', '....vVVVVVVVVVVVvbb.', '...bBBBBBBBBBBBbbBBb', '.................bb.'];
// no quique em que a bola sobe o gorro fica pra trás: uma linha a menos
export const GORRO_ACHATADO = ['.....vvvvvvvvvvv....', '....vVVVVVVVVVVVvbb.', '...bBBBBBBBBBBBbbBBb', '.................bb.'];
// girando: o gorro abraça a cabeça e cabe no quadrado da bola (colunas 2-16, linhas 1-15) pra girar sem cortar
export const GORRO_GIRO = ['....................', '......vvvvvvv.......', '.....vVVVVVVVvvbb...', '....bBBBBBBBBbbBb...', '...............bb...'];
export const GORRO_LETRAS = 'VvBb';

// apaga um braço da BOLA e cola outra forma no lugar, só em célula vazia (o contorno da bola fica)
export function mudar_braco(q, lado, forma = [], x0 = 0, y0 = 0, por_cima = '') {
  const g = q.map((l, y) => [...l].map((c, x) => {
    if (y < 8 || y > 11) return c;
    const fora = lado === 'esq' ? x <= 1 || (x === 2 && y === 11) : x >= 17 || (x === 16 && y === 11);
    return fora ? '.' : c;
  }));
  // por_cima: letras que o braço cobre (o gorro visto de costas fica atrás da mão que sobe)
  forma.forEach((l, j) => [...l].forEach((c, i) => {
    const alvo = g[y0 + j][x0 + i];
    if (c !== '.' && (alvo === '.' || por_cima.includes(alvo))) g[y0 + j][x0 + i] = c;
  }));
  return g.map((l) => l.join(''));
}

// braço direito dobrado pra cima (cotovelo pra fora, mão no alto), longe da concha do fone
export const BRACO_ACENO = ['..D.', 'DDOD', 'DDOD', 'DOOD', 'DDD.'];
// braço direito esticado pro lado: o tapa na bola no lugar do chute
export const BRACO_TAPA = ['DDD.', 'DOOD', 'DDD.'];
export const BOLA_GORRO = colar(BOLA, GORRO);
// de costas na parede: um braço sobe pela lateral da bola (mão no alto), o outro fica embaixo, trocando.
// Sem rosto, e o gorro visto por trás: a ponta cai pro outro lado.
export const BOLA_COSTAS = colar(BOLA.map((l) => l.replace(/[WKL]/g, 'O')), espelhar(GORRO));
export const ESCALADA_BOLA = [
  mudar_braco(BOLA_COSTAS, 'esq', ['.D.', 'DOD', 'DOD', 'DOD', '.DD'], 1, 1, GORRO_LETRAS),
  mudar_braco(BOLA_COSTAS, 'dir', ['.D.', 'DOD', 'DOD', 'DOD', 'DD.'], 15, 1, GORRO_LETRAS),
];

// ---------- arremesso na cesta (P_ARREMESSO; a ordem é a dos ARQ_* em src/pet.h) ----------
// 0 mira (agachada, olhando pro aro), 1 sobe (braços pra cima), 2-5 girando no ar (0°, 90°, 180°, 270°
// no sentido horário; o pet passa por eles de trás pra frente e a bola gira com efeito pra trás),
// 6-7 comemora a cesta, 8 errou (bateu no aro).
export const BOLA_SEM_BRACO = mudar_braco(mudar_braco(BOLA, 'esq'), 'dir');
export const BRACO_ACENO_E = espelhar(BRACO_ACENO), BRACO_TAPA_E = espelhar(BRACO_TAPA);
export const dois_bracos = (q, forma, y0, forma_e = espelhar(forma), y0_e = y0) =>
  mudar_braco(mudar_braco(q, 'dir', forma, 16, y0), 'esq', forma_e, 0, y0_e);

// olhos da BOLA: colunas 6-7 e 11-12, linhas 4-6 (+dy)
export function olhos_bola(q, desenho, dy = 0) {
  return q.map((l, y) => {
    const k = y - 4 - dy;
    if (k < 0 || k > 2) return l;
    const g = [...l];
    for (const x0 of [5, 10]) [...desenho[k]].forEach((c, i) => { if (c !== '?') g[x0 + i] = c; });
    return g.join('');
  });
}
// 4 colunas a partir da 5 (e da 10): '?' mantém. Pupila no alto (mira), arco fechado (feliz), pálpebra (ué)
export const OLHO_CIMA = ['?WK?', '?WK?', '?WW?'];
export const OLHO_FELIZ = ['?KK?', 'KOOK', '?OO?'];
export const OLHO_UE = ['?KK?', '?WK?', '?WK?'];

// gira 90° k vezes no sentido horário em volta do meio da bola (9, 8); fora do quadrado da bola corta
export function girar(q, k) {
  return Array.from({ length: H }, (_, y) => Array.from({ length: W }, (_, x) => {
    let sx = x, sy = y;
    for (let i = 0; i < k; i++) [sx, sy] = [sy + 1, 17 - sx];
    return q[sy]?.[sx] ?? '.';
  }).join(''));
}

// f: põe (ou não) o fone; dy = quanto a cabeça desceu. O fone vai antes dos braços, que passam por trás das conchas.
export function arremesso_bola(f) {
  // girando, a concha de fora sairia do quadrado da bola: fica só a de dentro
  const giro = f(colar(BOLA_SEM_BRACO, GORRO_GIRO)).map((l) => [...l].map((c, x) => ((x === 1 || x === 17) && c === 'P' ? '.' : c)).join(''));
  const de_frente = (desenho) => f(olhos_bola(colar(BOLA_SEM_BRACO, GORRO), desenho));
  return [
    f(tirar_linhas(olhos_bola(BOLA_GORRO, OLHO_CIMA), [9, 12]), 2),
    dois_bracos(de_frente(OLHO_CIMA), BRACO_ACENO, 5),
    ...[0, 1, 2, 3].map((k) => girar(giro, k)),
    ...[5, 7].map((y0) => dois_bracos(de_frente(OLHO_FELIZ), BRACO_ACENO, y0)),
    dois_bracos(de_frente(OLHO_UE), BRACO_TAPA, 9),
  ];
}


export default {
  id: 'BASQUETE', nome: 'Basquete', olhos: [4, 5, 6], olho: 'KW', pes: 14, passo: 'onda', costas: 'S',
  // sem pé: anda quicando (amassada no chão, normal, 1 px no ar, normal); acena e dá tapa com o braço
  // direito; escala de costas subindo um braço de cada vez. De frente, sem cabeca: fone igual ao da parada.
  // No aceno a mão fica abaixo da linha 4 (1ª dos olhos), senão a concha do fone pula pra fora.
  // Gorro de Natal em todas as poses (gorro: true faz o fone deixar a faixa por baixo dele, só as conchas).
  // No quique que sobe, o gorro achata uma linha; girando no arremesso, abraça a cabeça.
  manual: {
    ANDAR: { dys: [2, 0, -1, 0], quadros: [tirar_linhas(BOLA_GORRO, [9, 12]), BOLA_GORRO, colar(subir(BOLA, -1), GORRO_ACHATADO), BOLA_GORRO] },
    ACENO: { quadros: [5, 6, 7].map((y0) => mudar_braco(BOLA_GORRO, 'dir', BRACO_ACENO, 16, y0)) },
    ESCALANDO: { olhos: [4, 6], cabeca: [3, 15], quadros: ESCALADA_BOLA },
    CHUTANDO: { quadros: [mudar_braco(BOLA_GORRO, 'dir', BRACO_TAPA, 16, 9)] },
    ARREMESSO: { montar: arremesso_bola },
  },
  gorro: true,
  cores: {
    O: 0xE8762D, D: 0x93400F, L: 0xF7A35C, S: 0x1C1410, K: 0x1C1410, W: 0xFFFFFF,
    V: 0xD8312B, v: 0x7E1712, B: 0xF5F1EA, b: 0xBDB6AC,
  },
  px: BOLA_GORRO,
};
