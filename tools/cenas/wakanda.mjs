// Chegada em Wakanda (Dr. Domm): atores, feixe e impacto. Não são bichos.
import { TOR, TOR_BARBA, TOR_CAB } from './luta.mjs';
import { por } from '../bichos/comum.mjs';

// ---------- Chegada em Wakanda ----------
// Cena: um feixe de arco-íris desce longe do Domm, o Tór (agora de machado), o Roque e o Grut aparecem no
// chão, o Tór ergue o machado com raios, cruza as telas em investida rente ao Domm (que se protege com a
// capa) e o feixe leva os três embora. Tudo de frente e virado pra direita, como o Tór da luta: o main
// espelha quando precisa. O feixe e o anel de impacto são desenhados por código; FEIXE_* e IMPACTO_* são a
// referência de cor e forma.

// Tór com machado: o mesmo Tór (TOR_CAB, TOR_BARBA, capa, armadura) e a MESMA paleta TOR.cores, sem letra
// nova. O machado: lâmina larga de metal escuro (M/m) com gume claro (L), encaixe s, martelinho do outro
// lado (M/m) e cabo de madeira (B). Em pé, a lâmina fica pra esquerda, por cima do capacete, e o cabo cai
// na coluna 17, a mesma do cabo do martelo: o rosto fica livre. Deitado, nessa escala, o machado vira uma
// bigorna; por isso no voo ele vai erguido na frente, como no ergue.
// cabeça do machado (9x8): encaixe na coluna 6 da forma; colado em x0 = 11 cai na coluna 17 do quadro
export const MACHADO = [
  '.DD......',
  'DLMD..D..',
  'DLMMDDsDD',
  'DLMMMMsMD',
  'DLmMMMsMD',
  'DLMMDDsmD',
  'DLMD..DDD',
  '.DD..DBD.',
];
// carregado: o metal pisca com faíscas azuis e brancas (Z, z, W), mais três soltas por cima do capacete
export const MACHADO_RAIO = [
  'zDD.Z....',
  'DWzD..D..',
  'DLMzDDsDD',
  'DWzMzMsMD',
  'DLmMMzsMD',
  'DWMzDDsmD',
  'DLzD..DDD',
  'ZDD..DBD.',
];
export const FAISCAS_SOLTAS = ['W..', '.Z.', '..z'];
// pousado: o machado fincado em pé no chão (cabo até a linha 15), o punho fechado no cabo nas linhas 12-13
// (colunas 15-18) e a boca fechada (yy na barba)
export const TORM_POUSADO = por(por([...TOR_CAB, TOR_BARBA, '.DRyDYYYYyyYYYYDyRD.', 'DRRDAAADSAASDAAD....',
  'DRrDOAAAAAAAAAAD....', 'DRrDDaaaDDaaaDD.....', '.DD.DDDD..DDDD......'],
[...MACHADO, ...Array(8).fill('.....DBD.')], 11, 0), ['DOOD', 'DOOD'], 15, 12);
// erguido: o braço sobe por fora do cabelo, o punho fecha logo embaixo da cabeça do machado e a boca abre
// (KK); sem cabo embaixo do punho, então ele "sai do chão". O 2 é o machado carregado
export const TORM_ERGUE_BASE = [...TOR_CAB, TOR_BARBA, '.DRyDYYYYKKYYYYDyDOD', 'DRRDAAADSAASDAADAAD.', 'DRrDOAAAAAAAAAAODD..',
  'DRrDDaaaDDaaaaDDRD..', '.DD.DDDD..DDDD.DD...'];
export const PUNHO_ALTO_M = ['.....DOOD', '.....DOOD', '......DAD'];
export const TORM_ERGUE1 = por(TORM_ERGUE_BASE, [...MACHADO, ...PUNHO_ALTO_M], 11, 0);
export const TORM_ERGUE2 = por(por(TORM_ERGUE_BASE, [...MACHADO_RAIO, ...PUNHO_ALTO_M], 11, 0), FAISCAS_SOLTAS, 8, 0);
// voo em investida: o corpo do voo do Tór (capa esticada pra trás, pernas pra trás, mesmo vão entre a capa e
// o corpo do TOR_VOO), com o braço da frente erguido segurando o machado em pé. Dois quadros: a capa
// esvoaça (troca de forma) e o gume pisca (W)
export const torm_voo = (capa, cabeca) => por([...TOR_CAB, TOR_BARBA, ...capa.map((c, i) => (c.padEnd(6, '.').slice(0, 6) +
  ['DYYYYKKYYYYDOD', 'DAADSAASDAAAD.', 'DaAAAAAAAAD...', 'DaaaDDaaDD....', '.DDD..DD......'][i]))],
[...cabeca, ...PUNHO_ALTO_M], 11, 0);
export const TORM_VOO1 = torm_voo(['RD..', 'rRRD', 'RrRRD', 'DrRrD', '.DDD.'], MACHADO);
export const TORM_VOO2 = torm_voo(['.RD.', 'RRRRD', 'rRrRR', 'RRDDD', 'DD...'], MACHADO.map((l, y) => (y === 3 ? 'DWMMMMsMD' : l)));
export const TORM = {
  // ordem sugerida pros TMQ_* (pet.h): pousado, ergue 1 e 2, voo 1 e 2
  quadros: [TORM_POUSADO, TORM_ERGUE1, TORM_ERGUE2, TORM_VOO1, TORM_VOO2],
  cores: TOR.cores,
};

// Roque, paródia própria de guaxinim de quadrinho (não é bicho: não aparece no menu). Chibi de pé, virado
// pra direita, cabeça grande como a do Tór. Letras novas, nenhuma igual às do Domm e do Tór além de D
// (contorno), K e W (olhos), que todo bicho usa: C/c pelo cinza, N/n marrom (orelha, rabo, pé), F creme
// (sobrancelha e focinho), X máscara e listras do rabo, U/u macacão laranja, T/t metal da arma, I/i
// brilho amarelo e laranja da arma e do clarão.
export const ROQUE_CORPO = [
  '....................',
  '....DD........DD....',
  '...DXND......DNXD...',
  '...DNNCDDDDDDCNND...',
  '...DCCCCCCCCCCCCD...',
  '..DCFFFCCCCCCFFFCD..',
  '..DXXXXXCCCCXXXXXD..',
  '..DXXWKXCCCCXWKXXD..',
  '..DCXXXXFFFFXXXXCD..',
  '.DDDCCFFFKKFFFCCD...',
  'DXXD.DDCFFFFFFCDD...',
  'DNNDDUUUUUUUUUD.....',
  'DXXDUUuUUUUUuUD.....',
  '.DNNDUuUUUUUuUD.....',
  '..DXXDUUUDDUUUD.....',
  '...DDDnnnD.DnnnD....',
];
// arma grande e chamativa (12x5, quase da largura dele): carcaça de metal, bobina acesa (I/i), boca larga
// (K) e a pata no cabo (C); colada em x0 = 8, a boca fica na coluna 18
export const ARMA_ROQUE = [
  '..DDDDDD..DD',
  '.DTTTTTTDDTD',
  'DTIiIiITTTTD',
  'DCCTTTTTttKD',
  'DCDtDDDDDDDD',
];
export const ARMA_ROQUE_FRACA = ARMA_ROQUE.map((l) => l.replace(/I/g, 'i')); // logo depois do tiro a bobina esfria
export const ROQUE_PARADO = por(ROQUE_CORPO, ARMA_ROQUE, 8, 11);
// tiro: o corpo vai 1 pixel pra trás e a arma 2 pra trás e 1 pra cima (o cano sobe no recuo); no 1 o
// clarão sai da boca, no 2 a arma volta pra linha e sobra a fumaça (c)
export const ROQUE_RECUO = ROQUE_CORPO.map((l) => l.slice(1) + '.');
export const CLARAO_ROQUE = ['.iI', 'IWW', 'WWI', 'Ii.'];
export const FUMACA_ROQUE = ['.cc', 'cCc', '.c.'];
export const ROQUE_TIRO1 = por(por(ROQUE_RECUO, ARMA_ROQUE, 6, 10), CLARAO_ROQUE, 17, 10);
export const ROQUE_TIRO2 = por(por(ROQUE_RECUO, ARMA_ROQUE_FRACA, 7, 11), FUMACA_ROQUE, 17, 9);
export const ROQUE = {
  quadros: [ROQUE_PARADO, ROQUE_TIRO1, ROQUE_TIRO2],
  cores: {
    D: 0x1F1A1E, C: 0x9DA0A8, c: 0x6E717B, N: 0x8A5A34, n: 0x5C3A20, F: 0xEDE3D1, X: 0x34303A,
    K: 0x111111, W: 0xFFFFFF, U: 0xEE7D2B, u: 0xB0531A, T: 0x5D6873, t: 0x343B44, I: 0xFFD23F, i: 0xFF8A1F,
  },
};

// Grut, paródia própria de arvorezinha adolescente (não é bicho). Casca marrom com veios, cabeça grande e
// caída pra frente, ombros moles, braços compridos pendurados até quase o chão, olhos pequenos de pálpebra
// baixa (cara de tédio) e folhinhas na cabeça e nos ombros. Letras: D contorno, J/j casca e veio, f casca
// clara, V/v folha, K olho.
export const GRUT_PARADO = [
  '..........V.V.......',
  '........VVvVvV......',
  '.......DDvDDvDD.....',
  '......DJJJJjJJJD....',
  '.....DJJjJJJJJfJD...',
  '.....DJJJJJJjJJJD...',
  '.....DjjjJJJJjjjD...',
  '.....DJKJJJJJJKJD...',
  '.....DJJJJJJJJJJD...',
  '......DJJJjjJJJD....',
  '.......DDJJJJDD.....',
  '...vVD..DJJJD..DVv..',
  '...DJDDDJjJJDDDDJD..',
  '...DJD.DJJjJD..DJD..',
  '...DfD.DJDDJD..DfD..',
  '...DD..DD..DD...DD..',
];
// galho: o braço da frente (o da direita) sobe pra horizontal na linha 12 e vira galho com brotos; no 2
// ele chega na borda do quadro (coluna 19) com folhas. Pra ir mais longe, o main repete GALHO_TRECHO (uma
// coluna, linhas 11-13) depois da coluna 19 e fecha com GALHO_PONTA (linhas 9-13).
export const GRUT_SEM_BRACO = GRUT_PARADO.map((l, y) => (y >= 11 ? l.slice(0, 13) + '.......' : l));
export const GRUT_GALHO1 = por(GRUT_SEM_BRACO, [
  '...v...',
  '.DDjDD.',
  'DJJJJjD',
  '.DDDDD.',
], 12, 10);
export const GRUT_GALHO2 = por(GRUT_SEM_BRACO, [
  '......vV',
  '...v..Dv',
  '.DDjDDjD',
  'DJJJJjJJ',
  '.DDDDDDD',
], 12, 9);
export const GALHO_TRECHO = ['D', 'J', 'D'];
export const GALHO_PONTA = ['.vV.', 'DvVv', 'DDjD', 'JJfD', 'DDD.'];
export const GRUT = {
  quadros: [GRUT_PARADO, GRUT_GALHO1, GRUT_GALHO2],
  cores: { D: 0x2A1B10, J: 0x8B5A2B, j: 0x5E3A1A, f: 0xB07A45, V: 0x6CC04A, v: 0x3E8A2E, K: 0x120C08, W: 0xFFFFFF },
};


// Feixe de luz (referência; o main desenha a coluna inteira por código). Faixas suaves de arco-íris da borda
// pro meio (1 vermelho ... 7 violeta) e núcleo claro (8, 9), sem branco puro. FEIXE_PERFIL é o corte
// horizontal (20 colunas): o main estica cada coluna em N pixels do sprite. Na chegada, N = 2 (40 px de
// sprite = 160 px de tela no tamanho médio), mais estreito que o IMPACTO (64), pra poeira e anel saírem pelos
// lados; pra levar os três embora, N = 3 (60 px de sprite). FEIXE_REF é um trecho de 20x16 com brilhos
// soltos (8 dentro das faixas) pra rolar 1 linha por quadro.
export const FEIXE_CORES = {
  1: 0xE8707A, 2: 0xF2A65A, 3: 0xF5D76E, 4: 0x8EDB84, 5: 0x6FD3E3, 6: 0x7FA6F2, 7: 0xB491F0,
  8: 0xE2DAF8, 9: 0xF1EDFC,
};
export const FEIXE_PERFIL = '.123456789987654321.';
export const FEIXE_REF = [
  '.123456789987654321.', '.123456789987654321.', '.123456789987658321.', '.123456789987654321.',
  '.123856789987654321.', '.123456789987654321.', '.123456789987654321.', '.123456789987654381.',
  '.123456789987654321.', '.128456789987654321.', '.123456789987654321.', '.123456789987684321.',
  '.123456789987654321.', '.123456789987654321.', '.123458789987654321.', '.123456789987654321.',
];
// Impacto no chão (64x12, ~3 quadros de largura, o bastante pro feixe que traz os três; base na linha 11 =
// chão, centro entre as colunas 31 e 32): 1 clarão achatado com anel pequeno e a poeira começando, 2 o anel
// abre e a poeira sobe dos lados, 3 o anel no máximo, esgarçado, e a poeira clara se desfazendo. Cores do
// feixe no anel e três tons de terra na poeira (x claro, k médio, d
// escuro; letras que nenhum outro ator da cena usa). Mesmo tamanho de pixel dos
// bonecos: não ampliar na integração, senão o pixel fica maior que o deles.
export const IMPACTO_CORES = { ...FEIXE_CORES, x: 0xE3D3B0, k: 0xBFA67C, d: 0x8A7150 };
export const IMPACTO1 = [
  '................................................................',
  '................................................................',
  '................................................................',
  '................................................................',
  '................................................................',
  '................................................................',
  '................................................................',
  '.............................899998.............................',
  '.......................667788999999887766.......................',
  '..............kk...66788999999999999999988766...kk..............',
  '.............kxxk667899999999999999999999998766kxxk.............',
  '..............dd66778888888888888888888888887766dd..............',
];
export const IMPACTO2 = [
  '................................................................',
  '................................................................',
  '................................................................',
  '........kk............................................kk........',
  '.......kxxk..........................................kxxk.......',
  '......kxxxxk........................................kxxxxk......',
  '......kxxxxk.........6677777777777777777766.........kxxxxk......',
  '.......dxxd.....667..........................766.....dxxd.......',
  '........dd...667..........888999999888..........766...dd........',
  '...........667..........8899999999999988..........766...........',
  '..........67..........88999999999999999988..........76..........',
  '...........667777777888888888888888888888888777777766...........',
];
export const IMPACTO3 = [
  '...kk......................................................kk...',
  '..kxxk....................................................kxxk..',
  '.kxxxxk.....x......................................x.....kxxxxk.',
  '.kxxxxk..................................................kxxxxk.',
  '..kxxk.............x........................x.............kxxk..',
  '...kk...................55.5.555555.5.55...................kk...',
  '...............5.5............................5.5...............',
  '..........5..........................................5..........',
  '.......5................................................5.......',
  '....4......................................................4....',
  '..4..........................................................4..',
  '....44.444.44.4...4.44.444.44.4..4.44.444.44.4...4.44.444.44....',
];
export const IMPACTO = [IMPACTO1, IMPACTO2, IMPACTO3];
