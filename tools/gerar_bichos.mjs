// Gera src/bichos.h: cada bicho é descrito uma vez e as poses saem das mesmas regras do original.
// Uso: node tools/gerar_bichos.mjs [--json saida.json]  (o json alimenta uma folha de conferência)
import { readFileSync, writeFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';

const W = 20, H = 16;
const raiz = fileURLToPath(new URL('..', import.meta.url));

// ---------- poses desenhadas à mão (de lado e de costas) ----------

// passada de lado: perna de trás e da frente avançam alternadas
function passada(corpo, linhas_perna, x_tras, x_frente) {
  return [[0, 0], [1, -1], [0, 0], [-1, 1]].map(([tras, frente]) => {
    const q = [...corpo];
    linhas_perna.forEach((y, j) => {
      const l = Array(W).fill('.'), pe = j === linhas_perna.length - 1 ? 'DDD' : 'DOD';
      [...pe].forEach((c, i) => { l[x_tras + tras + i] = c; l[x_frente + frente + i] = c; });
      q[y] = l.join('');
    });
    return q;
  });
}

const subir = (q, dy) => [...q.slice(-dy), ...Array(-dy).fill('.'.repeat(W))].slice(0, H);

// ginga: o corpo pende pro lado e um pé sai do chão
function ginga(q, pes) {
  return [0, 1, 0, -1].map((dx) => q.map((l, y) => {
    if (y >= pes) {
      if (dx === 0 || y < H - 1) return l;
      return [...l].map((c, x) => ((dx > 0) === (x < W / 2) ? '.' : c)).join('');
    }
    return dx > 0 ? '.' + l.slice(0, -1) : dx < 0 ? l.slice(1) + '.' : l;
  }));
}

// de costas na parede: uma pata da frente alta, a outra baixa, trocando
function escalada(q, xe, xd) {
  const esq = ['DD.', 'DOD', '.DO'], dir = ['.DD', 'DOD', 'OD.'];
  return [[0, 3], [3, 0]].map(([ye, yd]) => {
    const g = q.map((l) => [...l]);
    const pata = (forma, x0, y0) => forma.forEach((l, j) => [...l].forEach((c, i) => {
      if (c !== '.' && g[y0 + j][x0 + i] === '.') g[y0 + j][x0 + i] = c;
    }));
    pata(esq, xe, ye); pata(dir, xd, yd);
    return g.map((l) => l.join(''));
  });
}

// bola de basquete: S = costura; braços curtos fora do círculo (colunas 0-1 e 17-18, linhas 8-11).
// Linhas 9 e 10 iguais de propósito: é delas que o amassar (pouso) tira uma, sem cortar o braço.
const BOLA = [
  '....................', '.......DDDDD........', '.....DDLLSOODD......', '....DSOOOSOOOSD.....',
  '...DSOWWOSOWWOSD....', '...DSOWKOSOWKOSD....', '..DOSOWKOSOWKOSOD...', '..DOSOOOOSOOOOSOD...',
  '.DDSSSSSSSSSSSSSDD..', 'DODOSOOOOSOOOOSODOD.', 'DODOSOOOOSOOOOSODOD.', '.DDDSOOOOSOOOOSDDD..',
  '...DSOOOOSOOOOSD....', '....DSOOOSOOOSD.....', '.....DDOOSOODD......', '.......DDDDD........',
];

// tira linhas (amassa) e completa com linhas vazias por cima
const tirar_linhas = (q, ys) => [...Array(ys.length).fill('.'.repeat(W)), ...q.filter((_, y) => !ys.includes(y))];

// cola uma forma a partir da linha y0: '.' mantém o que estava embaixo
const colar = (q, forma, y0 = 0) => q.map((l, y) => {
  const f = forma[y - y0];
  return f ? [...l].map((c, x) => (f[x] && f[x] !== '.' ? f[x] : c)).join('') : l;
});
const espelhar = (forma) => forma.map((l) => [...l].reverse().join(''));

// gorro de Natal (só o Basquete): V vermelho, v contorno, B pelúcia, b sombra da pelúcia. Fica nas linhas
// 0-3, por cima do topo da bola; a pelúcia na linha 3 encosta nos olhos (4-6) sem cobrir. A ponta cai
// pra direita e o pompom fica pendurado fora da cabeça (colunas 16-19), longe dos olhos e das costuras.
const GORRO = ['......vvvvvvv.......', '.....vVVVVVVVvvv....', '....vVVVVVVVVVVVvbb.', '...bBBBBBBBBBBBbbBBb', '.................bb.'];
// no quique em que a bola sobe o gorro fica pra trás: uma linha a menos
const GORRO_ACHATADO = ['.....vvvvvvvvvvv....', '....vVVVVVVVVVVVvbb.', '...bBBBBBBBBBBBbbBBb', '.................bb.'];
// girando: o gorro abraça a cabeça e cabe no quadrado da bola (colunas 2-16, linhas 1-15) pra girar sem cortar
const GORRO_GIRO = ['....................', '......vvvvvvv.......', '.....vVVVVVVVvvbb...', '....bBBBBBBBBbbBb...', '...............bb...'];
const GORRO_LETRAS = 'VvBb';

// apaga um braço da BOLA e cola outra forma no lugar, só em célula vazia (o contorno da bola fica)
function mudar_braco(q, lado, forma = [], x0 = 0, y0 = 0, por_cima = '') {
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
const BRACO_ACENO = ['..D.', 'DDOD', 'DDOD', 'DOOD', 'DDD.'];
// braço direito esticado pro lado: o tapa na bola no lugar do chute
const BRACO_TAPA = ['DDD.', 'DOOD', 'DDD.'];
const BOLA_GORRO = colar(BOLA, GORRO);
// de costas na parede: um braço sobe pela lateral da bola (mão no alto), o outro fica embaixo, trocando.
// Sem rosto, e o gorro visto por trás: a ponta cai pro outro lado.
const BOLA_COSTAS = colar(BOLA.map((l) => l.replace(/[WKL]/g, 'O')), espelhar(GORRO));
const ESCALADA_BOLA = [
  mudar_braco(BOLA_COSTAS, 'esq', ['.D.', 'DOD', 'DOD', 'DOD', '.DD'], 1, 1, GORRO_LETRAS),
  mudar_braco(BOLA_COSTAS, 'dir', ['.D.', 'DOD', 'DOD', 'DOD', 'DD.'], 15, 1, GORRO_LETRAS),
];

// ---------- arremesso na cesta (P_ARREMESSO; a ordem é a dos ARQ_* em src/pet.h) ----------
// 0 mira (agachada, olhando pro aro), 1 sobe (braços pra cima), 2-5 girando no ar (0°, 90°, 180°, 270°
// no sentido horário; o pet passa por eles de trás pra frente e a bola gira com efeito pra trás),
// 6-7 comemora a cesta, 8 errou (bateu no aro).
const BOLA_SEM_BRACO = mudar_braco(mudar_braco(BOLA, 'esq'), 'dir');
const BRACO_ACENO_E = espelhar(BRACO_ACENO), BRACO_TAPA_E = espelhar(BRACO_TAPA);
const dois_bracos = (q, forma, y0, forma_e = espelhar(forma), y0_e = y0) =>
  mudar_braco(mudar_braco(q, 'dir', forma, 16, y0), 'esq', forma_e, 0, y0_e);

// olhos da BOLA: colunas 6-7 e 11-12, linhas 4-6 (+dy)
function olhos(q, desenho, dy = 0) {
  return q.map((l, y) => {
    const k = y - 4 - dy;
    if (k < 0 || k > 2) return l;
    const g = [...l];
    for (const x0 of [5, 10]) [...desenho[k]].forEach((c, i) => { if (c !== '?') g[x0 + i] = c; });
    return g.join('');
  });
}
// 4 colunas a partir da 5 (e da 10): '?' mantém. Pupila no alto (mira), arco fechado (feliz), pálpebra (ué)
const OLHO_CIMA = ['?WK?', '?WK?', '?WW?'];
const OLHO_FELIZ = ['?KK?', 'KOOK', '?OO?'];
const OLHO_UE = ['?KK?', '?WK?', '?WK?'];

// gira 90° k vezes no sentido horário em volta do meio da bola (9, 8); fora do quadrado da bola corta
function girar(q, k) {
  return Array.from({ length: H }, (_, y) => Array.from({ length: W }, (_, x) => {
    let sx = x, sy = y;
    for (let i = 0; i < k; i++) [sx, sy] = [sy + 1, 17 - sx];
    return q[sy]?.[sx] ?? '.';
  }).join(''));
}

// f: põe (ou não) o fone; dy = quanto a cabeça desceu. O fone vai antes dos braços, que passam por trás das conchas.
function arremesso_bola(f) {
  // girando, a concha de fora sairia do quadrado da bola: fica só a de dentro
  const giro = f(colar(BOLA_SEM_BRACO, GORRO_GIRO)).map((l) => [...l].map((c, x) => ((x === 1 || x === 17) && c === 'P' ? '.' : c)).join(''));
  const de_frente = (desenho) => f(olhos(colar(BOLA_SEM_BRACO, GORRO), desenho));
  return [
    f(tirar_linhas(olhos(BOLA_GORRO, OLHO_CIMA), [9, 12]), 2),
    dois_bracos(de_frente(OLHO_CIMA), BRACO_ACENO, 5),
    ...[0, 1, 2, 3].map((k) => girar(giro, k)),
    ...[5, 7].map((y0) => dois_bracos(de_frente(OLHO_FELIZ), BRACO_ACENO, y0)),
    dois_bracos(de_frente(OLHO_UE), BRACO_TAPA, 9),
  ];
}

// ---------- Dr. Domm ----------
// Vilão caricato de máscara de metal e capa verde, personagem próprio. Capuz e capa: H verde, h verde
// escuro. Máscara: O metal, L brilho e rebites, M sombra; fendas dos olhos escuras (D) com os olhos
// dentro (K e W, pra piscar e arregalar como os outros) e grade na boca. Manoplas de metal, cinto b com
// fivela B. Energia do raio: Q miolo, E verde vivo, e brilho, q verde escuro (faísca apagando).
// De frente em quase tudo; voa em vez de escalar (de costas, capa aberta e propulsão verde nos pés).

// cola uma forma a partir de (x0, y0): '.' mantém o que estava embaixo
const por = (q, forma, x0, y0) => q.map((l, y) => {
  const f = forma[y - y0];
  return f ? [...l].map((c, x) => (f[x - x0] && f[x - x0] !== '.' ? f[x - x0] : c)).join('') : l;
});

// sem os braços; o capuz desce até a linha 10, a capa aparece dos lados até o chão
const DOMM_CORPO = [
  '....................', '.......DDDDDD.......', '.....DDhHHHHhDD.....', '....DhHHHHHHHHhD....',
  '...DhHDDDDDDDDHhD...', '...DHDLLLLLLLLDHD...', '..DhHDKKMLLMKKDHhD..', '..DhHDWKOLLOKWDHhD..',
  '..DhHDLOOMMOOLDHhD..', '..DhHDODMDDMDODHhD..', '.DhhHDDOMOOMODDHhhD.', '...DhHHDDDDDDHHhD...',
  '...DhHHbbBBbbHHhD...', '..DhhHHHHHHHHHHhhD..', '.DhhhDDOODDOODDhhhD.', '..DDDDDDD..DDDDDDD..',
];
// manopla de lado do corpo (linhas y0 a y0+2); a direita é o espelho
const MANOPLA = ['DOOD', 'DLOD', '.DD.'];
const domm_bracos = (q, ye = 11, yd = 11) => por(por(q, MANOPLA, 0, ye), espelhar(MANOPLA), 16, yd);
const DOMM = domm_bracos(DOMM_CORPO);
// passada imponente: um pé no ar (a sola some), a barra da capa balança pro lado dele (estica 1 pixel
// de um lado e encolhe do outro) e as manoplas sobem e descem trocadas. Linhas 13-15, sem os braços.
const DOMM_PASSO = {
  juntos: ['..DhhHHHHHHHHHHhhD..', '.DhhhDDOODDOODDhhhD.', '..DDDDDDD..DDDDDDD..'],
  esq: ['.DhhhHHHHHHHHHHhD...', 'DhhhhDDDDDDOODDhhD..', '.DDDDD.....DDDDDD...'],
  dir: ['...DhhHHHHHHHHHHhhD.', '..DhhDDOODDDDDDhhhhD', '...DDDDDD.....DDDDD.'],
};
const domm_passo = (pe, ye, yd) => domm_bracos(DOMM_CORPO.slice(0, 13).concat(DOMM_PASSO[pe]), ye, yd);
const DOMM_CABECA = DOMM_CORPO.slice(0, 11); // capuz e máscara, linhas 0-10

// caindo: braços abertos, olhos arregalados e a barra da capa aberta e levantada pelo vento
const DOMM_CAINDO = [
  '....................', '.......DDDDDD.......', '.....DDhHHHHhDD.....', '....DhHHHHHHHHhD....',
  '...DhHDDDDDDDDHhD...', '...DHDLLLLLLLLDHD...', '..DhHDKWMLLMKWDHhD..', '..DhHDWKOLLOKWDHhD..',
  '..DhHDLOOMMOOLDHhD..', 'DDDhHDODMDDMDODHhDDD', 'DOODhDDOMOOMODDhDOOD', 'DLOOhHHDDDDDDHHhOOLD',
  'DDDhhHHbbBBbbHHhhDDD', 'DhhhhHHHHHHHHHHhhhhD', 'DhDhDDOODDDDOODDhDhD', '.D.D..DDD..DDD..D.D.',
];
// sem a manopla direita, que vai noutro lugar. Nas poses de braço erguido o fone é posto antes (montar),
// no corpo sem o braço, pra as conchas não pularem de lugar; o braço passa na frente delas.
const SO_ESQUERDA = domm_bracos(DOMM_CORPO, 11, 99);
// pulo: agacha; no ar, manoplas pra cima dos dois lados e a capa
// aberta como asa embaixo dos braços; subindo, o punho direito pra cima e a capa escorrendo atrás
const DOMM_VOO = DOMM_CABECA.concat([
  '...DhHHDDDDDDHHhD...', '..DhhHHbbBBbbHHhhD..', '.DhhhHHHHHHHHHHhhhD.', 'DhDhhhDOODDOODhhhDhD',
  'D.DDD.DDDD.DDDD.DDD.',
]);
const MANOPLA_ALTA = ['.DD.', 'DOOD', 'DLOD', 'DOD.', 'DOD.', '.DD.'];
const PUNHO_ALTO = ['.DDD', 'DOOD', 'DOLD', '.DOD', '.DOD', '.DOD', '.DOD', '.DOD', '.DOD', '.DOD', '.DD.'];
const domm_pulo = (f) => [
  f(tirar_linhas(DOMM, [11, 12]), 2),
  por(por(f(DOMM_VOO), MANOPLA_ALTA, 0, 5), espelhar(MANOPLA_ALTA), 16, 5),
  por(f(SO_ESQUERDA), PUNHO_ALTO, 16, 0),
];
// aceno solene: a manopla aberta sobe ao lado do capuz (palma clara virada pra frente) e desce no fim
const PALMA = ['.DDD', 'DLLD', 'DLLD', 'DOOD', '.DOD'];
const braco_ate = (y0) => [...PALMA, ...Array(Math.max(0, 10 - y0 - PALMA.length)).fill('.DOD'), '.DD.'];
const domm_aceno = (f) => [2, 1, 6].map((y0) => por(f(SO_ESQUERDA), braco_ate(y0), 16, y0));

// voando parede acima, de costas: capuz por trás, capa inteira aberta, manoplas dos lados e a
// propulsão verde embaixo das botas. Dois quadros: a barra da capa e o fogo trocam de forma.
const DOMM_COSTAS = [
  '....................', '.......DDDDDD.......', '.....DDhHHHHhDD.....', '....DhHHHHHHHHhD....',
  '...DhHHHHHHHHHHhD...', '...DhHHHHHHHHHHhD...', '..DhHHHHHHHHHHHHhD..', '..DhHHHHHHHHHHHHhD..',
  '.DhhhhhhhhhhhhhhhhD.', 'DOODhHHHhHHhHHHhDOOD', 'DLODhhHHhHHhHHhhDOLD', '.DDhhhHHhHHhHhhhhDD.',
  '.DhhhhhHhHHhHhhhhhD.', '.DhDhhhhhhhhhhhhDhD.',
];
const DOMM_VOANDO = [
  DOMM_COSTAS.concat(['..D.DDOODDOODD.D....', '......eQe..eQe......']),
  DOMM_COSTAS.slice(0, 13).concat(['.DhhhDhhhhhhhhDhhhD.', '..DD.DOODDOOD.DD....', '.....eEQEeeEQEe.....']).slice(0, 16),
];

// raio (P_RAIO; a ordem é a dos RQ_* em src/pet.h): a manopla direita sobe esticada até a borda do
// quadro, com a mão nas linhas 9-11 (o raio sai da coluna 20, na linha 10 = RAIO_MAO_Y); a bola de
// energia que cresce na mão é desenhada na janela do raio. 0 ergue, 1-2 mira (a mão acende e apaga),
// 3 disparo (clarão na palma), 4 tranco (o corpo vai pra trás e a mão sobe), 5 pausa dramática
// (braços cruzados).
const BRACO_ERGUE = ['..DD', '.DOD', 'DOOD', 'DOD.', '.D..'];
const BRACO_MIRA = ['..DDD', '.DDOD', 'DOOOL', 'DOOOD', '.DDDD'];
const BRACO_MIRA_ACESO = ['..DDD', '.DDOe', 'DOOOE', 'DOOOe', '.DDDD'];
const BRACO_DISPARO = ['..DDE', '.DDOQ', 'DOOQQ', 'DOOOQ', '.DDDE'];
const BRACO_TRANCO = ['..DDD', '.DDOq', 'DOOOq', 'DOOOD', '.DDDD']; // fumaça na palma
const BRACOS_CRUZADOS = ['.DDDDDDDDDDDD.', 'DOOOOOLLOOOOOD', 'DLOOODDDDOOOLD', '.DDDD....DDDD.'];
function domm_raio(f) {
  const mira = (braco, y0 = 8) => por(f(SO_ESQUERDA), braco, 15, y0);
  return [
    mira(BRACO_ERGUE, 9), mira(BRACO_MIRA), mira(BRACO_MIRA_ACESO), mira(BRACO_DISPARO),
    // tranco: o corpo 1 pixel pra trás; a mão fica na borda e sobe 1 linha
    por(f(SO_ESQUERDA.map((l) => l.slice(1) + '.')), BRACO_TRANCO, 15, 7),
    por(f(domm_bracos(DOMM_CORPO, 99, 99)), BRACOS_CRUZADOS, 3, 10),
  ];
}

// luta com o Tór (P_LUTA; a ordem é a dos LQ_* em src/pet.h). Enquanto o Tór fala e ergue o martelo
// o Domm fica de braços cruzados (o quadro de pausa do raio). 0 dedo: calmo, de perfil pro Tór, capuz
// cobrindo a cabeça, a manopla erguida na frente do rosto com o indicador pra cima na borda do quadro
// (coluna 18, linhas 0-3: a cabeça do martelo encosta ali) e a palma virada pro martelo; sem brilho
// (a luz do contato é a dos raios do martelo, desenhada na janela da luta) e com a marca escura do
// pulso (linha 7). 1 peteleco: o indicador estala pra frente, com o único verde da cena. 2 triunfo:
// de frente, punhos na cintura, capa aberta e olhar satisfeito.
const DOMM_PERFIL = [
  '....................', '....DDDDDD..........', '..DDhHHHHHDD........', '.DhHHHhHHHHHD.......',
  '.DhHHhHHHHHhDD......', 'DhHHhHHHHHhDLLD.....', 'DhHHhHHHHHhDKKD.....', 'DhHHhHHHHHhDWKD.....',
  'DhHhHHHHHHhDOMD.....', 'DhHhHHHHHhDDMDD.....', 'DhhhHHHHHhDOMD......', 'DhhhhHHHHHHDDHHD....',
  'DhhhhHHbbBBbHHD.....', 'DhhhhhHHHHHHHD......', '.DhhhhDDOODOOD......', '..DDDDDDDDDDDD......',
];
const MAO_DEDO = ['...D.', '..DLD', '..DLD', 'DDDLD', 'DOOLD', 'DOOLD', 'DOOOD', 'DMDOD', 'DOOOD', 'DOOD.', 'DOOD.', 'DDD..'];
const MAO_PETELECO = ['...eQ', '..eQE', 'DDDDe', 'DOOLD', 'DOOLD', 'DOOOD', 'DOOOD', 'DMDOD', 'DOOOD', 'DOOD.', 'DOOD.', 'DDD..'];
// de perfil o fone é uma concha só, do lado do capuz que aparece, com a faixa por cima da cabeça
const FONE_PERFIL = ['....PPPP', '.......P', '.......P', '.......P', '.......P', '......PPP', '......PpP', '......PpP', '......PPP'];
const DOMM_TRIUNFO = [
  '....................', '.......DDDDDD.......', '.....DDhHHHHhDD.....', '....DhHHHHHHHHhD....',
  '...DhHDDDDDDDDHhD...', '...DHDLLLLLLLLDHD...', '..DhHDDDMLLMDDDHhD..', '..DhHDWKOLLOKWDHhD..',
  '..DhHDLOOMMOOLDHhD..', '.DhhHDODMDDMDODHhhD.', 'DhhhHDDOMOOMODDHhhhD', 'DhDOODHHDDDDHHDOODhD',
  'DhDOLDHbbBBbbHDLODhD', 'DhhDDHHHHHHHHHHDDhhD', 'DhhhhDDOODDOODDhhhhD', '.DDDDDDDD..DDDDDDDD.',
];
// com: a versão de fone (de perfil, o fone geral abraçaria o rosto e a mão)
function domm_luta(f, com) {
  const perfil = com ? por(DOMM_PERFIL, FONE_PERFIL, 0, 0) : DOMM_PERFIL;
  return [por(perfil, MAO_DEDO, 15, 0), por(perfil, MAO_PETELECO, 15, 0), f(DOMM_TRIUNFO)];
}

// ---------- Tór, o outro ator da luta (não é bicho: não aparece no menu) ----------
// Paródia própria de deus nórdico de quadrinho, no estilo chibi dos bichos e no mesmo quadro de 20x16:
// capacete prateado com asinhas, cabelo e barba loiros, capa vermelha, armadura azul-escura com discos
// prateados e martelo de cabeça cinza e cabo marrom. Desenhado virado pra direita (o main espelha quando
// ele está à direita do Domm). Letras: D contorno, S/s/L prata, Y/y loiro, O/o pele, K/W olhos, A/a
// armadura, R/r capa, M/m martelo, B/b cabo; Z/z/W raios do martelo (nos efeitos da janela da luta).
const TOR_CAB = [
  '.D................D.', 'DLD....DDDDDD....DLD', 'DLLD.DDSSSLLSDD.DLLD', '.DLLDSSSSSSLLSSDLLD.',
  '..DDsSSSSSSSSSSsDD..', '..DYDssssssssssDYD..', '.DYYDOOOOOOOOOODYYD.', '.DYYOOKKOOOOKKOOYYD.',
  '.DYYOOWKOOOOWKOOYYD.', '.DYYOOOOOooOOOOOYYD.',
];
const TOR_BARBA = '.DYyYYOOOOOOOOYYyYD.';
// parado no ar, falando: boca aberta na barba, martelo pendurado na mão direita
const TOR_FALA = [...TOR_CAB, TOR_BARBA, '.DRyDYYYYKKYYYYDyRD.', 'DRRDAAADSAASDAADOOD.', 'DRrDOAAAAAAAAAADDBD.',
  'DRrDDaaaDDaaaDDMMMMD', '.DD.DDDD..DDDDDmmmmD'];
// voando: capa esticada pra trás, pernas pra trás, o braço pra frente girando o martelo (dois quadros)
const tor_voo = (capa) => [...TOR_CAB, TOR_BARBA, ...capa.map((c, i) =>
  (c.padEnd(6, '.').slice(0, 6) + ['DYYYYKKYYYYD', 'DAADSAASDAAO', 'DaAAAAAAAAD.', 'DaaaDDaaDD..', '.DDD..DD....'][i]).padEnd(W, '.'))];
const TOR_VOO = por(tor_voo(['RD..', 'rRRD', 'RrRR', 'DrRD', '.DD.']), ['DDDD', 'MMMD', 'mmmD', 'BD..'], 16, 9);
const TOR_VOO2 = por(tor_voo(['RD..', 'RRRD', 'rRrR', 'RRDD', 'DD..']), ['DB...', 'DMMMD', 'DMMMD', 'DmmmD'], 15, 12);
// martelo erguido: o braço sobe por fora do cabelo e a cabeça do martelo cobre a asinha; no segundo
// quadro o metal pisca com a carga
const TOR_ERGUE_BASE = [...TOR_CAB, TOR_BARBA, '.DRyDYYYYKKYYYYDyDOD', 'DRRDAAADSAASDAADAAD.', 'DRrDOAAAAAAAAAAODD..',
  'DRrDDaaaDDaaaaDDRD..', '.DD.DDDD..DDDD.DD...'];
const tor_ergue = (cabeca) => por(TOR_ERGUE_BASE, [...cabeca, '.DDBD.', '..DBD.', '..DOOD', '..DOOD', '...DAD', '...DAD'], 14, 0);
const TOR_ERGUE = tor_ergue(['.DDDD.', 'DMMMLD', 'DMMMMD', 'DmmmmD']);
const TOR_ERGUE2 = tor_ergue(['.DDDD.', 'DMzMLD', 'DzMMzD', 'DmmzmD']);
// avanço: o martelo vai na frente, na horizontal: cabeça nas colunas 16-19, linhas 9-13 (com o
// contorno), a face na coluna 19 (TOR_MARTELO_* em src/pet.h). Congelado é o mesmo corpo, de olhos
// arregalados e boca aberta, ainda segurando o martelo.
const tor_avanco = (olhos, boca) => por([...TOR_CAB.slice(0, 7), ...olhos, TOR_CAB[9], TOR_BARBA,
  `RDRyDYYY${boca}YYDOOD....`, 'rRRDAADSAASDAAAD....', 'RrRDaAAAAAAAAD......', 'DrRDaaaDDaaaD.......', '.DD.DDDD.DDDD.......'],
['..DDDD', 'DBMMLD', 'BBMMMD', '..mmmD', '..DDDD'], 14, 9);
const TOR_AVANCO = tor_avanco(['.DYYOOKKOOOOKKOOYYD.', '.DYYOOWKOOOOWKOOYYD.'], 'KK');
const TOR_CONGELADO = tor_avanco(['.DYYOWKKOOOOWKKOYYD.', '.DYYOKKWOOOOKKWOYYD.'], 'oo');
// arremessado (o main gira de 90 em 90 graus): tonto, olhos em X, braços e pernas abertos
const tor_arremessado = (b1, b2) => [...TOR_CAB.slice(0, 6), '.DYYDKOKOOOOKOKDYYD.', '.DYYOOKOOOOOOKOOYYD.',
  '.DYYOKOKOOOOKOKOYYD.', '.DYYOOOOOooOOOOOYYD.', TOR_BARBA, b1, b2, 'DRrDaAAAAAAAAAADrRD.', '.DRDaaaDDDDaaaDDRD..',
  '..DDDD......DDDD....'];
const TOR_ARREMESSADO = por(tor_arremessado('DOD.DYYYKKYYYYD.DOD.', 'DODDAAADSAASDAADDODD'), ['DDD', 'DMD', 'DmD'], 17, 13);
const TOR_ARREMESSADO2 = tor_arremessado('..DODYYYKKYYYYDOD...', '..DOAAADSAASDAAAOD..');
const TOR = {
  // a ordem é a dos TQ_* em src/pet.h
  quadros: [TOR_VOO, TOR_VOO2, TOR_FALA, TOR_ERGUE, TOR_ERGUE2, TOR_AVANCO, TOR_CONGELADO, TOR_ARREMESSADO, TOR_ARREMESSADO2],
  cores: {
    D: 0x1B2030, S: 0xC5CDD6, s: 0x7F8A97, L: 0xF4F7FA, Y: 0xF2C94C, y: 0xB8862A, O: 0xF1C09A, o: 0xCF9470,
    K: 0x141821, W: 0xFFFFFF, A: 0x2C4785, a: 0x182850, R: 0xD3352B, r: 0x8A1C16, M: 0x8E959D, m: 0x5A6169,
    B: 0x7E4C22, b: 0x4C2D12, Z: 0x4DA6FF, z: 0xA8DCFF,
  },
};
// as duas falas da luta, nessa ordem (texto do Davi, não mudar); o balão quebra as linhas no main
const LUTA_FALAS = {
  TOR: 'Eu juro que você vai implorar pelo inferno antes que eu te mande pra lá!',
  DOMM: 'O inferno responde a mim, pois eu sou Destino.',
};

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
const MACHADO = [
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
const MACHADO_RAIO = [
  'zDD.Z....',
  'DWzD..D..',
  'DLMzDDsDD',
  'DWzMzMsMD',
  'DLmMMzsMD',
  'DWMzDDsmD',
  'DLzD..DDD',
  'ZDD..DBD.',
];
const FAISCAS_SOLTAS = ['W..', '.Z.', '..z'];
// pousado: o machado fincado em pé no chão (cabo até a linha 15), o punho fechado no cabo nas linhas 12-13
// (colunas 15-18) e a boca fechada (yy na barba)
const TORM_POUSADO = por(por([...TOR_CAB, TOR_BARBA, '.DRyDYYYYyyYYYYDyRD.', 'DRRDAAADSAASDAAD....',
  'DRrDOAAAAAAAAAAD....', 'DRrDDaaaDDaaaDD.....', '.DD.DDDD..DDDD......'],
[...MACHADO, ...Array(8).fill('.....DBD.')], 11, 0), ['DOOD', 'DOOD'], 15, 12);
// erguido: o braço sobe por fora do cabelo, o punho fecha logo embaixo da cabeça do machado e a boca abre
// (KK); sem cabo embaixo do punho, então ele "sai do chão". O 2 é o machado carregado
const TORM_ERGUE_BASE = [...TOR_CAB, TOR_BARBA, '.DRyDYYYYKKYYYYDyDOD', 'DRRDAAADSAASDAADAAD.', 'DRrDOAAAAAAAAAAODD..',
  'DRrDDaaaDDaaaaDDRD..', '.DD.DDDD..DDDD.DD...'];
const PUNHO_ALTO_M = ['.....DOOD', '.....DOOD', '......DAD'];
const TORM_ERGUE1 = por(TORM_ERGUE_BASE, [...MACHADO, ...PUNHO_ALTO_M], 11, 0);
const TORM_ERGUE2 = por(por(TORM_ERGUE_BASE, [...MACHADO_RAIO, ...PUNHO_ALTO_M], 11, 0), FAISCAS_SOLTAS, 8, 0);
// voo em investida: o corpo do voo do Tór (capa esticada pra trás, pernas pra trás, mesmo vão entre a capa e
// o corpo do TOR_VOO), com o braço da frente erguido segurando o machado em pé. Dois quadros: a capa
// esvoaça (troca de forma) e o gume pisca (W)
const torm_voo = (capa, cabeca) => por([...TOR_CAB, TOR_BARBA, ...capa.map((c, i) => (c.padEnd(6, '.').slice(0, 6) +
  ['DYYYYKKYYYYDOD', 'DAADSAASDAAAD.', 'DaAAAAAAAAD...', 'DaaaDDaaDD....', '.DDD..DD......'][i]))],
[...cabeca, ...PUNHO_ALTO_M], 11, 0);
const TORM_VOO1 = torm_voo(['RD..', 'rRRD', 'RrRRD', 'DrRrD', '.DDD.'], MACHADO);
const TORM_VOO2 = torm_voo(['.RD.', 'RRRRD', 'rRrRR', 'RRDDD', 'DD...'], MACHADO.map((l, y) => (y === 3 ? 'DWMMMMsMD' : l)));
const TORM = {
  // ordem sugerida pros TMQ_* (pet.h): pousado, ergue 1 e 2, voo 1 e 2
  quadros: [TORM_POUSADO, TORM_ERGUE1, TORM_ERGUE2, TORM_VOO1, TORM_VOO2],
  cores: TOR.cores,
};

// Roque, paródia própria de guaxinim de quadrinho (não é bicho: não aparece no menu). Chibi de pé, virado
// pra direita, cabeça grande como a do Tór. Letras novas, nenhuma igual às do Domm e do Tór além de D
// (contorno), K e W (olhos), que todo bicho usa: C/c pelo cinza, N/n marrom (orelha, rabo, pé), F creme
// (sobrancelha e focinho), X máscara e listras do rabo, U/u macacão laranja, T/t metal da arma, I/i
// brilho amarelo e laranja da arma e do clarão.
const ROQUE_CORPO = [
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
const ARMA_ROQUE = [
  '..DDDDDD..DD',
  '.DTTTTTTDDTD',
  'DTIiIiITTTTD',
  'DCCTTTTTttKD',
  'DCDtDDDDDDDD',
];
const ARMA_ROQUE_FRACA = ARMA_ROQUE.map((l) => l.replace(/I/g, 'i')); // logo depois do tiro a bobina esfria
const ROQUE_PARADO = por(ROQUE_CORPO, ARMA_ROQUE, 8, 11);
// tiro: o corpo vai 1 pixel pra trás e a arma 2 pra trás e 1 pra cima (o cano sobe no recuo); no 1 o
// clarão sai da boca, no 2 a arma volta pra linha e sobra a fumaça (c)
const ROQUE_RECUO = ROQUE_CORPO.map((l) => l.slice(1) + '.');
const CLARAO_ROQUE = ['.iI', 'IWW', 'WWI', 'Ii.'];
const FUMACA_ROQUE = ['.cc', 'cCc', '.c.'];
const ROQUE_TIRO1 = por(por(ROQUE_RECUO, ARMA_ROQUE, 6, 10), CLARAO_ROQUE, 17, 10);
const ROQUE_TIRO2 = por(por(ROQUE_RECUO, ARMA_ROQUE_FRACA, 7, 11), FUMACA_ROQUE, 17, 9);
const ROQUE = {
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
const GRUT_PARADO = [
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
const GRUT_SEM_BRACO = GRUT_PARADO.map((l, y) => (y >= 11 ? l.slice(0, 13) + '.......' : l));
const GRUT_GALHO1 = por(GRUT_SEM_BRACO, [
  '...v...',
  '.DDjDD.',
  'DJJJJjD',
  '.DDDDD.',
], 12, 10);
const GRUT_GALHO2 = por(GRUT_SEM_BRACO, [
  '......vV',
  '...v..Dv',
  '.DDjDDjD',
  'DJJJJjJJ',
  '.DDDDDDD',
], 12, 9);
const GALHO_TRECHO = ['D', 'J', 'D'];
const GALHO_PONTA = ['.vV.', 'DvVv', 'DDjD', 'JJfD', 'DDD.'];
const GRUT = {
  quadros: [GRUT_PARADO, GRUT_GALHO1, GRUT_GALHO2],
  cores: { D: 0x2A1B10, J: 0x8B5A2B, j: 0x5E3A1A, f: 0xB07A45, V: 0x6CC04A, v: 0x3E8A2E, K: 0x120C08, W: 0xFFFFFF },
};

// Domm se protegendo com a capa (pose nova do Domm, PAL_DOMM sem letra nova): a capa verde puxada na frente
// do corpo até a altura do nariz, a manopla direita fechada segurando o pano, e só a testa e os olhos da
// máscara aparecendo (olhos apertados). O capuz e os olhos ficam nas mesmas linhas do DOMM_CORPO (olhos
// 6-7), então o fone geral cai no lugar certo. No 2 a capa tremula com o vento da passagem: as dobras
// mudam e a barra sai em pontas pra direita (o main espelha se o Tór passar pro outro lado).
const DOMM_CAPA1 = [
  '....................', '.......DDDDDD.......', '.....DDhHHHHhDD.....', '....DhHHHHHHHHhD....',
  '...DhHDDDDDDDDHhD...', '...DHDLLLLLLLLDHD...', '..DhHDDDMLLMDDDHhD..', '..DhHDKKOLLOKKDHhD..',
  '.DDDDDDDDDDDDDDDDDD.', 'DhHHHHHHHHHHHHDOODhD', 'DhhHHHHHHHHHHhDLODhD', 'DhhhHHHHHHHHhHHDDhhD',
  '.DhhhHHHHHHhHHHHHhD.', '.DhhhhHHHHhHHHHHhhD.', '..DhhhhHHhHHHHHhhD..', '..DDDDDDDDDDDDDDDD..',
];
const DOMM_CAPA2 = [
  ...DOMM_CAPA1.slice(0, 8),
  '.DDDDDDDDDDDDDDDDDD.', 'DhHHHHHHHHHHHHDOODHD', 'DhHHHHHHHHHHHHDLODhD', 'DhhHHHHHHHHHhHHDDHhD',
  '.DhhhHHHHHHhHHHHHhhD', '..DhhHHHHHhHHHHHhhhD', '...DhhHHHhHHHHhhDhhD', '....DDDDDDDDDD.DD.DD',
];
// montar(f) como as outras poses do Domm: f põe ou não o fone (o geral, sem cabeca)
const domm_capa = (f) => [f(DOMM_CAPA1), f(DOMM_CAPA2)];

// Feixe de luz (referência; o main desenha a coluna inteira por código). Faixas suaves de arco-íris da borda
// pro meio (1 vermelho ... 7 violeta) e núcleo claro (8, 9), sem branco puro. FEIXE_PERFIL é o corte
// horizontal (20 colunas): o main estica cada coluna em N pixels do sprite. Na chegada, N = 2 (40 px de
// sprite = 160 px de tela no tamanho médio), mais estreito que o IMPACTO (64), pra poeira e anel saírem pelos
// lados; pra levar os três embora, N = 3 (60 px de sprite). FEIXE_REF é um trecho de 20x16 com brilhos
// soltos (8 dentro das faixas) pra rolar 1 linha por quadro.
const FEIXE_CORES = {
  1: 0xE8707A, 2: 0xF2A65A, 3: 0xF5D76E, 4: 0x8EDB84, 5: 0x6FD3E3, 6: 0x7FA6F2, 7: 0xB491F0,
  8: 0xE2DAF8, 9: 0xF1EDFC,
};
const FEIXE_PERFIL = '.123456789987654321.';
const FEIXE_REF = [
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
const IMPACTO_CORES = { ...FEIXE_CORES, x: 0xE3D3B0, k: 0xBFA67C, d: 0x8A7150 };
const IMPACTO1 = [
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
const IMPACTO2 = [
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
const IMPACTO3 = [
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
const IMPACTO = [IMPACTO1, IMPACTO2, IMPACTO3];

// ---------- A cena do martelo ----------
// Cena: um portal roxo abre no monitor 2 e saem o Tanus e o Tór brigando; o Tór cai e o Tanus o prende no chão
// empurrando o machado; o martelo do Tór levanta do chão, acerta o Tanus e volta pra mão do Capitão Estrela, que
// chegou correndo ("Eu sabia!"); o Capitão ataca com martelo e escudo e chama raios; o Tanus o joga longe com a luva,
// os dois heróis somem num feixe (o FEIXE da Wakanda) e o Tanus ri, olha pro Domm e volta pelo portal. O Domm assiste
// de longe com o quadro de braços cruzados que ele já tem (P_RAIO[RQ_PAUSA], com e sem fone): sem pose nova.
// Tudo virado pra direita, como o Tór da luta: o main espelha quando precisa.
//
// Paletas: só restavam 'l' e 'w' livres no alfabeto (as outras letras já estão no Domm, Tór, Roque, Grut, feixe,
// impacto e reservadas). Então: o Tór caído, o Capitão Estrela e o martelo usam a PAL_TOR inteira, sem letra nova
// (como o TORM); o Tanus e o portal têm paleta própria (PAL_TANUS, PAL_PORTAL), com letras que não existem em
// nenhuma paleta desta cena (Domm, Tór, feixe/impacto) nem uma na outra; elas só repetem letras do Roque e do Grut,
// que são de outra cena e têm a própria paleta (cada ator é pintado só com a sua, como PAL_ROQUE e PAL_GRUT hoje).
// Exceção de sempre: D (contorno), K e W (olho), que todo ator redefine.

const vazio = (w, h) => Array(h).fill('.'.repeat(w));
const girar90 = (f) => [...f[0]].map((_, x) => f.map((l) => l[x]).reverse().join(''));   // 90° no sentido horário

// Tanus, paródia própria de vilão gigante de quadrinho (não é bicho). Maior que os outros: 30x24, no mesmo tamanho
// de pixel (não ampliar na integração). Capacete dourado com abas que sobem dos lados, rosto roxo de testa pesada e
// queixo grande com dois sulcos verticais, ombreiras e peitoral dourados por cima da armadura azul-escura, cinto
// dourado, botas douradas e uma luva dourada grande na mão da frente (a da direita) com 6 pedrinhas de 1 pixel:
// roxa no dorso, azul no polegar e vermelha, laranja, amarela e verde nos nós dos dedos (entre elas o dourado escuro
// j, pra cada pedra se destacar). Letras: D contorno, K/W olhos e dentes, U/u pele roxa e sulco, I/J/j ouro (brilho,
// meio, sombra), N/n armadura, e as pedras V vermelha, F laranja, i amarela, v verde, c azul, X roxa.
const TANUS_CORES = {
  D: 0x1E1530, K: 0x120C1A, W: 0xFFFFFF, U: 0x9472B8, u: 0x624790,
  I: 0xFFE07A, J: 0xE0A830, j: 0x9C6A18, N: 0x2B3A7A, n: 0x182452,
  V: 0xE8383D, F: 0xFF8C1A, i: 0xF8F43A, v: 0x3FD15A, c: 0x3A8BFF, X: 0xC04BE8,
};
// cabeça (16x10): capacete e rosto; o queixo (10x3) vai à parte pras poses em que a cabeça muda de lugar
const TN_CAB = [
  '.D..DDDDDDDD..D.',
  'DJD.DJJIIJJD.DJD',
  'DJJDJIJJJJJJDJJD',
  'DjJJIJJJJJJJJJjD',
  'DjJDDDDDDDDDDJjD',
  'DJJuuUUUUUUuuJJD',
  'DJjUuKKuuKKuUjJD',
  'DJjUUWKUUWKUUjJD',
  'DjjUUUUuuUUUUjjD',
  '.DjUUuuuuuuUUjD.',
];
const TN_QUEIXO = ['DUUuUUuUUD', '.DUuUUuUD.', '..DDDDDD..'];
const TN_OMBRO = ['..DDDDD.', '.DJIIJJD', 'DJIJJJjD', 'DJJJJjjD', 'DjjjjjjD', '.DDDDDD.'];
// luva pendurada (9x7): punho, dorso com a pedra roxa, polegar com a azul, os 4 nós com as outras, dedos
const TN_LUVA = ['DIJJJJJjD', 'DjjjjjjjD', 'DJJJXJJjD', 'DcJJJJJjD', 'DVjFjijvD', 'DJJJJJJjD', '.DDDDDDD.'];
const TN_LUVA_CIMA = [...TN_LUVA].reverse();                              // dedos pra cima (defesa, armando o soco)
const TN_LUVA_SOCO = girar90(girar90(girar90(TN_LUVA)));                  // 7x9, os nós (pedras) virados pra direita
// corpo de pé sem o braço da luva (28 colunas; o quadro tem 30 e ele entra na coluna 1)
const TN_CORPO = [
  '.......D..DDDDDDDD..D.......',
  '......DJD.DJJIIJJD.DJD......',
  '......DJJDJIJJJJJJDJJD......',
  '......DjJJIJJJJJJJJJjD......',
  '......DjJDDDDDDDDDDJjD......',
  '......DJJuuUUUUUUuuJJD......',
  '......DJjUuKKuuKKuUjJD......',
  '......DJjUUWKUUWKUUjJD......',
  '......DjjUUUUuuUUUUjjD......',
  '.......DjUUuuuuuuUUjD.......',
  '..DDDDDNNDUUuUUuUUDNNDDDDD..',
  '.DJIIJJDNNDUuUUuUDNNDJJIIJD.',
  'DJIJJJjDNJJDDDDDDJJNDjJJJIJD',
  'DJJJJjjDNJIJJJJJJJjNDjjJJJJD',
  'DjjjjjjDNjJJJJJJJJjNDjjjjjjD',
  '.DNNNnDDNNjjjjjjjjNNDDDDDDD.',
  '.DNNNnDDNNNNNNNNNNNND.......',
  '.DNNNnDDjJJJJIIJJJJjD.......',
  '.DUUUuDDNNNNnDDnNNNND.......',
  '.DUUUuDDNNNnD..DnNNND.......',
  '..DDDD.DNNNnD..DnNNND.......',
  '.......DJIJjD..DJIJjD.......',
  '.......DJJJjD..DJJJjD.......',
  '.......DDDDDD..DDDDDD.......',
];
const tn = (q, dx = 1) => por(vazio(30, 24), q, dx, 0);
// troca as 10 colunas do rosto (9-18 do TN_CORPO) nas linhas dadas
const tn_rosto = (q, linhas) => q.map((l, y) => (linhas[y] ? l.slice(0, 9) + linhas[y] + l.slice(19) : l));
const TANUS_PARADO = tn(por(por(TN_CORPO, ['DDnNNND'], 20, 15), TN_LUVA, 19, 16));
// empurrando o cabo do machado (o Tór preso no TORC_PRESO*): curvado, a cabeça afundada entre as ombreiras, dentes
// trincados, a luva espalmada por cima do cabo e a mão roxa logo atrás. A base da luva (contorno) fica na linha 17
// no 1 e na 18 no 2, colada no cabo do TORC_PRESO1/2 (linha 10/11 dele) quando os pés dos dois estão no mesmo chão;
// o TORC fica 23 pixels à direita do quadro do Tanus. No 2 tudo desce 1 linha e os olhos fecham com a força.
const tn_empurra = (olhos, dy) => {
  let q = vazio(30, 24);
  q = por(q, [
    '......DDDDDDDDDDDD..........',
    '.....DNNNNNNNNNNNNND........',
    '....DNNNNNNNNNNNNNNND.......',
    '....DNNNNNNNNNNNNNNND.......',
    ...Array(7).fill('...DNNNNNNNNNNNNNNNNND......'),
    '...DjJJJJJIIJJJJJJJjD.......',
    '...DNNNNNNnDDDnNNNNND.......',
    '..DNNNNnD.......DnNNND......',
    '.DNNNnD..........DnNNND.....',
    '.DJIJjD...........DJIJjD....',
    '.DJJJjD...........DJJJjD....',
    '.DDDDDD...........DDDDDD....',
  ], 0, 6);
  q = por(q, TN_OMBRO, 0, 4 + dy);
  q = por(q, espelhar(TN_OMBRO), 17, 4 + dy);
  q = por(q, TN_CAB.map((l, y) => (y === 9 ? '.DjUKWWWWWWKUjD.' : y === 6 ? `DJj${olhos}jJD` : l)), 4, 6 + dy);
  q = por(q, TN_QUEIXO, 7, 16 + dy);
  q = por(q, ['DNNNND', 'DNNNND', 'DNNNND', 'DNNNND'].slice(0, 3 + dy), 20, 9 + dy);
  q = por(q, ['DDD', 'DUU', 'DUU', 'DDD'], 16, 14 + dy);
  return por(q, TN_LUVA, 19, 11 + dy);
};
const TANUS_EMPURRA1 = tn_empurra('UuKKuuKKuU', 0);
const TANUS_EMPURRA2 = tn_empurra('UuDDuuDDuU', 1);
// atingido pelo martelo: jogado pra trás (a cabeça vai pra esquerda, o pé da frente sai do chão), olhos apertados,
// boca aberta, a luva voando pra cima e o estalo branco do golpe no queixo
const TANUS_ATINGIDO = (() => {
  let q = vazio(30, 24);
  q = por(q, [
    '.......DjJJJJIIJJJJjD.........',
    '.......DNNNNNNNNNNNNND........',
    '........DNNNNnDDnNNNNNDD......',
    '.........DNNNnD..DnNNNNNDD....',
    '.........DNNNnD...DDnNNNDJD...',
    '........DJIJjD......DDDJIJD...',
    '........DJJJjD........DJJjD...',
    '........DDDDDD.........DDD....',
  ], 0, 16);
  q = por(q, TN_CORPO.slice(10, 16).map((l) => l.slice(0, 21) + '.......'), 0, 10);
  q = por(q, ['.DNNNNND', 'DNNNNNND'], 7, 15);
  q = por(q, espelhar(TN_OMBRO), 19, 10);
  q = por(q, TN_CAB.map((l, y) => (y === 6 ? 'DJjUKUuuuuUKUjJD' : y === 7 ? 'DJjUUKUuuUKUUjJD' : y === 9 ? '.DjUUuKKKKuUUjD.' : l)), 2, 1);
  q = por(q, ['DUUuKKuUUD', '.DUuUUuUD.', '..DDDDDD..'], 5, 11);
  q = por(q, ['DnNND', 'DnNND', 'DnNND', 'DnNND'], 22, 7);
  q = por(q, TN_LUVA_CIMA, 20, 0);
  return por(q, ['W.W', '.W.', 'W.W'], 15, 11);
})();
// soco: 1 arma (a luva de dedos pra cima ao lado do capacete, boca aberta), 2 o braço estica na horizontal e a
// luva sai pela borda direita com as pedras na frente (o corpo vai 1 coluna pra trás pra caber o braço)
const TANUS_SOCO1 = tn(por(por(tn_rosto(TN_CORPO, { 9: 'UUuKKKKuUU' }), ['DnNNND', 'DnNNND', 'DnNNND'], 21, 8), TN_LUVA_CIMA, 19, 1));
const TANUS_SOCO2 = por(por(tn(tn_rosto(TN_CORPO, { 9: 'UUuKKKKuUU' }).map((l, y) => (y >= 10 && y <= 15 ? l.slice(0, 21) + '.......' : l)), 0),
  ['DDDDDDD', 'NNNNNNN', 'NNNNNNN', 'nnnnnnn', 'DDDDDDD'], 19, 11), TN_LUVA_SOCO, 23, 9);
// defesa: a luva sobe na frente do rosto, dedos pra cima e pedras viradas pra fora; o antebraço cruza o peito e só o
// olho esquerdo aparece
const TANUS_DEFENDE = tn(por(por(TN_CORPO, ['.DNNNND', 'DNNNNND', 'DNNNNND', 'DNNNND.'], 15, 11), TN_LUVA_CIMA, 13, 4));
// rindo: ombros 1 linha acima (encostam no capacete), olhos fechados em arco, boca aberta com os dentes de cima
const TANUS_RI = tn(por(por(por(por(tn_rosto(TN_CORPO, { 6: 'UUKKuuKKUU', 7: 'UKuuKKuuKU', 9: 'UKWWWWWWKU' }).map((l, y) =>
  (y === 10 ? l.slice(0, 9) + 'DUKKKKKKUD' + l.slice(19) : y === 11 ? l.slice(0, 10) + 'DUKKKKUD' + l.slice(18) : l)),
TN_OMBRO, 0, 9), espelhar(TN_OMBRO), 20, 9), ['DDnNNND'], 20, 15), TN_LUVA, 19, 15));
const TANUS = {
  // ordem sugerida pros TNQ_* (pet.h)
  quadros: [TANUS_PARADO, TANUS_EMPURRA1, TANUS_EMPURRA2, TANUS_ATINGIDO, TANUS_SOCO1, TANUS_SOCO2, TANUS_DEFENDE, TANUS_RI],
  cores: TANUS_CORES,
};

// Tór caído: o mesmo Tór (capacete com asinhas, cabelo e barba loiros, capa vermelha, armadura azul) e a MESMA
// paleta TOR.cores, sem letra nova. 20x16. Deitado de costas com os pés à esquerda e a cabeça à direita, de perfil
// (rosto pra cima: barba e boca à esquerda, nariz em cima, olho, capacete com a asinha à direita, cabelo espalhado
// no chão), a capa embaixo do corpo. O machado atravessado por cima do peito: a cabeça do machado em pé por cima do
// rosto, gume pra direita (o MACHADO espelhado), e o cabo descendo em diagonal até a ponta na coluna 0, linha 10;
// é essa ponta que o Tanus empurra. Os dois punhos no meio do cabo, os antebraços descendo até o peito.
const TORC_PERFIL = (olho, boca) => [
  '.............D......',
  '...........DDODDDD..',
  `DY${boca}O${olho}sSD.`,
  'YYYOOOsSLD',
  'YYOOOOsSLL',
  'YYYYYYsSSD',
  'DYYYYYYYD.',
  'DyYyYyYyD.',
];
const torc = (cabeca) => [
  ...vazio(W, 8), ...cabeca.slice(0, 2),
  `.....DDDDD${cabeca[2]}`, `DD..DAASAD${cabeca[3]}`, `DbDDaAAAAD${cabeca[4]}`,
  `DbaaaAAAAA${cabeca[5]}`, `DDaaaaAAAA${cabeca[6]}`, `.DRRRRRRRR${cabeca[7]}`,
];
const MACHADO_CAB_D = ['......DD.', '..D..DMLD', 'DDsDDMMLD', 'DMsMMMMLD', 'DMsMMMmLD', 'DmsDDMMLD', 'DDD..DMLD', '.DD...DD.'];
// cabo: 3 colunas por linha, do encaixe (coluna 12, linha 7) até a ponta (coluna 0, linha 10); dy desce tudo
const torc_machado = (q, dy) => {
  for (const [x, y] of [[10, 7], [7, 8], [4, 9], [1, 10]]) q = por(q, ['DDD', 'BBB', 'DDD'], x, y + dy - 1);
  q = por(por(q, ['D', 'B', 'D'], 0, 9 + dy), ['D', 'D'], 13, 7 + dy);
  return por(q, MACHADO_CAB_D, 11, dy);
};
const torc_punhos = (q, dy) => por(por(q, ['DD.', 'OOD', 'OoD', 'DOD'], 8, 7 + dy), ['DD.', 'OOD', 'OoD', 'DOD'], 5, 8 + dy);
// preso 1 e 2: o 2 é o Tanus vencendo, o machado desce 1 linha (o metal encosta no nariz) e ele aperta o olho
const TORC_PRESO1 = torc_punhos(torc_machado(torc(TORC_PERFIL('OK', 'K')), 0), 0);
const TORC_PRESO2 = torc_punhos(torc_machado(torc(TORC_PERFIL('OD', 'K')), 1), 1);
// surpreso: ainda deitado com o machado frouxo nas mãos, olho arregalado pra cima (o martelo passando) e boca aberta
const TORC_SURPRESO = torc_punhos(torc_machado(torc(TORC_PERFIL('WK', 'K')), 0), 0);
// sabia: sentado de frente (como o SENTADO dos bichos: a cabeça 1 linha abaixo, pés pros lados), o braço direito
// erguido com o indicador pra cima (o mesmo caminho do braço do TOR_ERGUE) e a boca aberta: "Eu sabia!"
const TORC_SABIA = por(['....................', ...TOR_ERGUE_BASE.slice(0, 13),
  'DRrDaaaaaaaaaaaDDD..', '.DDbbDDDDDDDDbbDD...'],
['...D.', '..DOD', '..DOD', '.DOOD', '.DOOD', '..DOD', '..DOD', '..DOD', '..DAD', '..DAD', '..DAD'], 15, 1);
const TORC = {
  // ordem sugerida pros TCQ_* (pet.h)
  quadros: [TORC_PRESO1, TORC_PRESO2, TORC_SURPRESO, TORC_SABIA],
  cores: TOR.cores,
};

// Capitão Estrela, paródia própria de herói de escudo (não é bicho). PAL_TOR inteira, sem letra nova: uniforme e
// capacete no azul da armadura do Tór (A/a), estrela e listras brancas no L, vermelho da capa (R), luvas e botas no
// marrom do cabo (B), pele O/o, olhos K/W; o martelo é o do Tór (M/m/L/B) e as faíscas, as dele (Z/z/W).
// Capacete azul com estrela branca de 5 pixels na testa (..L.. / LLLLL / .L.L., nunca a letra A), sem asinhas; estrela no peito, listras vermelhas e brancas
// na barriga. Quadro de 24x16 (4 colunas a mais que o Tór): o escudo redondo tem 11x11 (anel vermelho, branco e
// vermelho, centro azul com estrela) e em 20 colunas cobriria o olho; com 24 ele fica do lado do rosto. A cabeça e o
// corpo são os de 20 colunas colados a partir da coluna 4 (cap_q), virado pra direita.
const CAP_CAB = [
  '......DDDDDDDD......',
  '....DDAAALAAAADD....',
  '...DAAALLLLLAAAAD...',
  '...DAAAALALAAAAAD...',
  '...DaaaaaaaaaaaaD...',
  '...DAOOOOOOOOOOAD...',
  '...DAOKKOOOOKKOAD...',
  '...DAOWKOOOOWKOAD...',
  '...DAOOOOooOOOOAD...',
  '....DAOOOOOOOOAD....',
];
const CAP_TRONCO = [
  '..DDDAAAALAAAADDD...',
  '....DAALLLLLAAD.....',
  '....DAAALALAAAD.....',
  '....DRLRLRLRLRD.....',
  '....DBBBBDBBBBD.....',
  '....DDDDD.DDDDD.....',
];
const CAP_BRACO = ['DAAD', 'DAAD', 'DBBD', 'DDDD'];
const ESCUDO_CAP = [
  '...DDDDD...',
  '.DDRRRRRDD.',
  '.DRLLLLLRD.',
  'DRLLRRRLLRD',
  'DRLRAAARLRD',
  'DRLRALARLRD',
  'DRLRAAARLRD',
  'DRLLRRRLLRD',
  '.DRLLLLLRD.',
  '.DDRRRRRDD.',
  '...DDDDD...',
];
// boca = as 8 colunas do queixo (linha 9); olhos = { linha: 8 colunas } nas linhas 6-7
const cap_cab = (boca = 'OOOOOOOO', olhos = {}) =>
  CAP_CAB.map((l, y) => (y === 9 ? `....DA${boca}AD....` : olhos[y] ? `...DAO${olhos[y]}OAD...` : l));
const cap_corpo = (c, esq = true, dir = true) => {
  let q = [...c, ...CAP_TRONCO];
  if (esq) q = por(q, CAP_BRACO, 1, 11);
  return dir ? por(q, CAP_BRACO, 14, 11) : q;
};
const cap_q = (q, dx = 4) => por(vazio(24, 16), q, dx, 0);
const GRITO = 'OOOKKOOO';
// martelo erguido na mão direita, como no tor_ergue (luva marrom, manga azul): cabeça nas colunas 18-23
const MARTELO_CAB = ['.DDDD.', 'DMMMLD', 'DMMMMD', 'DmmmmD'];
const MARTELO_CAB_RAIO = ['.DDDD.', 'DMzMLD', 'DzMMzD', 'DmmzmD'];
const cap_erguido = (cabeca) => [...cabeca, '.DDBD.', '..DBD.', '..DBBD', '..DBBD', '...DAD', '...DAD', '...DAD', '..DAD.'];
const CAP_FAISCAS = ['W.....Z', '.z...W.', '.......', 'Z......'];
// parado: escudo no braço esquerdo, na frente do corpo, sem cobrir o rosto
const CAP_PARADO = por(cap_q(cap_corpo(cap_cab())), ESCUDO_CAP, 0, 5);
// pega: a mão aberta lá em cima (dedos abertos) e o martelo batendo nela, com dois estalos brancos no contato
const CAP_PEGA = por(por(cap_q(cap_corpo(cap_cab(GRITO), true, false)), ESCUDO_CAP, 0, 5),
  [...MARTELO_CAB, '.DDBD.', 'WDBDBW', 'DBBBBD', '.DBBD.', '..DAD.', '..DAD.', '...DAD', '..DAD.'], 18, 0);
// golpe: 1 o martelo lá atrás, por cima do capacete (o corpo 1 coluna pra trás); 2 o martelo na frente, na
// horizontal, na altura do rosto (o corpo 1 coluna pra frente), como o TOR_AVANCO
const CAP_MARTELO1 = por(por(cap_q(cap_corpo(cap_cab(GRITO), true, false), 3), ESCUDO_CAP, -1, 5),
  ['.DDDD.....', 'DMMMLD....', 'DMMMMDD...', 'DmmmmDBD..', '.DDDD.DBD.', '.......DBBD', '.......DBBD', '........DAD',
    '........DAD', '.......DAD.'], 12, 0);
const CAP_MARTELO2 = por(por(cap_q(cap_corpo(cap_cab(GRITO), true, false), 5), ESCUDO_CAP, 1, 5),
  ['..DDDD', 'DBMMLD', 'BBMMMD', 'DBmmmD', '..DDDD'], 18, 8);
// raio: o martelo erguido; no 2 o metal pisca com a carga e saltam faíscas azuis e brancas em volta
const CAP_RAIO1 = por(por(cap_q(cap_corpo(cap_cab(GRITO), true, false)), ESCUDO_CAP, 0, 5), cap_erguido(MARTELO_CAB), 18, 0);
const CAP_RAIO2 = por(por(por(cap_q(cap_corpo(cap_cab(GRITO), true, false)), ESCUDO_CAP, 0, 5), cap_erguido(MARTELO_CAB_RAIO), 18, 0),
  CAP_FAISCAS, 16, 0);
// defesa: agachado (some a linha 12 do tronco), atrás do escudo erguido na frente, à direita; só o olho esquerdo aparece
const CAP_ESCUDO = por(cap_q(['....................', ...cap_corpo(cap_cab()).filter((_, y) => y !== 12)], 2), ESCUDO_CAP, 12, 4);
// empurrado: jogado pra trás (a cabeça mais à esquerda que os pés), olhos espremidos, boca aberta, o braço da frente
// pra cima, o escudo atrás e o estalo do soco
const CAP_EMPURRADO = (() => {
  const c = cap_corpo(cap_cab(GRITO, { 6: 'OOOOOOOO', 7: 'KKOOOOKK' }), true, false);
  let q = por(vazio(24, 16), ESCUDO_CAP, 0, 3);
  c.forEach((l, y) => { q = por(q, [l], y < 10 ? 1 : y < 13 ? 3 : 5, y); });
  return por(por(q, ['.DD.', 'DBBD', 'DBBD', 'DAD.', 'DAD.'], 17, 5), ['W.W', '.W.', 'W.W'], 21, 9);
})();
// correndo: o escudo nas costas (atrás do corpo), o corpo 1 coluna à frente, pernas e braço da frente trocando
const cap_corre = (pernas, braco) => {
  const c = [...cap_cab(GRITO), ...CAP_TRONCO.slice(0, 4), ...pernas];
  const q = por(por(vazio(24, 16), ESCUDO_CAP, 0, 4), por(c, CAP_BRACO.slice(0, 3), 1, 11), 5, 0);
  return por(q, braco, 18, 10);
};
const CAP_CORRE1 = cap_corre(['...DBBBD...DBBBD....', '...DDDD.....DDDD....'], ['DAAD..', 'DAABBD', '.DDBBD', '...DD.']);
const CAP_CORRE2 = cap_corre(['.....DBBBDBBBD......', '......DDDDDDD.......'], ['DAD', 'DAD', 'DBBD', 'DDD.']);
const CAP = {
  // ordem sugerida pros CPQ_* (pet.h)
  quadros: [CAP_PARADO, CAP_PEGA, CAP_MARTELO1, CAP_MARTELO2, CAP_RAIO1, CAP_RAIO2, CAP_ESCUDO, CAP_EMPURRADO, CAP_CORRE1, CAP_CORRE2],
  cores: TOR.cores,
};

// Martelo sozinho: o mesmo martelo do Tór (cabeça M/m com brilho L, cabo B com a pega b), 8x8, PAL_TOR. No chão
// ele fica deitado (cabeça à esquerda apoiada no chão, cabo no meio da altura dela); no 2 ele dá um pulinho de 1
// pixel e solta faíscas, logo antes de levantar. Girando: cabeça pra cima, direita, baixo e esquerda (horário).
const MARTELO_GIRA1 = [
  '..DDDD..',
  '.DMMMLD.',
  '.DMMMMD.',
  '.DmmmmD.',
  '..DDBD..',
  '...DBD..',
  '...DbD..',
  '...DDD..',
];
const MARTELO_GIRA2 = girar90(MARTELO_GIRA1);
const MARTELO_GIRA3 = girar90(MARTELO_GIRA2);
const MARTELO_GIRA4 = girar90(MARTELO_GIRA3);
const MARTELO_CHAO1 = ['........', ...MARTELO_GIRA4.slice(0, 7)];
const MARTELO_CHAO2 = [
  'Z...W..z',
  '.DDD....',
  'DLzmDDDD',
  'DMMzBBbD',
  'DzMmDDDD',
  'DMMmD..Z',
  '.DDD....',
  '..W.....',
];
const MARTELO = {
  // ordem sugerida pros MTQ_* (pet.h)
  quadros: [MARTELO_CHAO1, MARTELO_CHAO2, MARTELO_GIRA1, MARTELO_GIRA2, MARTELO_GIRA3, MARTELO_GIRA4],
  cores: TOR.cores,
};

// Portal roxo (24x28, base na linha 27 = chão quando aberto em pé): oval de energia com a borda irregular. Da borda
// pro meio: T roxo escuro (faz o contorno), t violeta, C magenta, l rosa-magenta (o aro aceso), w lilás claro (um
// fio de brilho por dentro, sem branco puro) e o miolo f escuro com braços de espiral t/C. Abrindo: 1 um risco
// vertical sem aro, 2 e 3 o oval crescendo já com o aro; aberto, 1 e 2 pulsam (a borda e a espiral giram). Sem
// clarão: ele só cresce. Grades geradas pelo gerar_portal.mjs (apoio) e coladas aqui.
const PORTAL_CORES = { T: 0x3B1466, t: 0x6A2BB0, C: 0xB43FD6, l: 0xE07CE8, w: 0xF0C2F2, f: 0x1F0A38 };
const PORTAL_ABRE1 = [
  '........................',
  '........................',
  '........................',
  '........................',
  '........................',
  '........................',
  '............T...........',
  '...........TT...........',
  '...........TT...........',
  '..........TTTT..........',
  '..........TTTT..........',
  '..........TttT..........',
  '..........TttT..........',
  '..........TttT..........',
  '..........TttT..........',
  '..........TttT..........',
  '..........TttT..........',
  '..........TttT..........',
  '...........TTT..........',
  '...........TT...........',
  '...........TT...........',
  '........................',
  '........................',
  '........................',
  '........................',
  '........................',
  '........................',
  '........................',
];
const PORTAL_ABRE2 = [
  '........................',
  '........................',
  '........................',
  '...........T............',
  '...........TTT..........',
  '.........TTtTTT.........',
  '.........TTttTTT........',
  '........TTtCttTT........',
  '.......TTttCCCtT........',
  '.......TttClCCCT........',
  '.......TtCCllCtTT.......',
  '........tCllllttT.......',
  '.......TtCwwwlCtT.......',
  '.......TtClfwlCtT.......',
  '.......TtClCwlCtT.......',
  '.......TtClwwlCtT.......',
  '.......TtCCwwlttT.......',
  '.......TtCCllCtTT.......',
  '.......TttClCCtT........',
  '.......TTttCtttT........',
  '.........ttCtttT........',
  '.........TttTtTT........',
  '.........TTTTTT.........',
  '..........TT.T..........',
  '...........T............',
  '........................',
  '........................',
  '........................',
];
const PORTAL_ABRE3 = [
  '........................',
  '........................',
  '.........TTTT...........',
  '........TTTTTTTT........',
  '........TttttTTTT.......',
  '.......TttCCCtttTT......',
  '.....TTTtClllCCttT......',
  '.....TtttllllllCtTT.....',
  '.....TtCClwwwwllCtT.....',
  '....TTtlllCCffwlCtT.....',
  '....TtClwwtCtffwCtT.....',
  '....TtClwfffCffwCttT....',
  '....TtClffffCffwlCCTT...',
  '....TtClfffftffCwltT....',
  '....TtClwfCffftClCtT....',
  '.....TtlftCftCCwlCtT....',
  '....TtCwfttfftfwlCtT....',
  '....TtClwttfffflCtT.....',
  '....TttClwwfffflCtT.....',
  '.....TtCClwtwwlltTT.....',
  '.....TTtCCwlllClCT......',
  '......TTttlCCCCttT......',
  '.......TTtCCCttttT......',
  '.......TTTCtttTTTT......',
  '.........TtTTTT.........',
  '.........TT.T...........',
  '........................',
  '........................',
];
const PORTAL1 = [
  '........................',
  '........T...............',
  '........TTTTTTT.........',
  '.......TttTtTTTTTT......',
  '.......TCCttttttttT.....',
  '.....TTTClCCCCCCCtT.....',
  '.....TttCwwlllllltT.....',
  '....TtCClCCtwfwfltTT....',
  '...TttClwCCCtffflCtTT...',
  '...TtClwffttCtffllCtT...',
  '..TttClfffffCtffflCtTT..',
  '..TtClwffffftCfffwlCTT..',
  '..TtCwffffffftfffwlCtT..',
  '...TtCwfftCCCffffCwCtT..',
  '...TtCwftCfffffftCwltTT.',
  '..TtClwfCtffCfftClCtTT..',
  '..TTtCwfCtfftCCCCwCtT...',
  '...TtCwtCtffftttflCtT...',
  '...TtClfCtffffffwlCtT...',
  '...TtClwlCfffwffllCTT...',
  '....TtCCCwtffwlwlCtT....',
  '....TtttCllwwlClCttT....',
  '....TTTTCCCllCttCtT.....',
  '.......TttCCCCTTtT......',
  '.......TTTttttT.TT......',
  '........TTTTTT..........',
  '........................',
  '........................',
];
const PORTAL2 = [
  '........................',
  '........................',
  '.........TT.TTTT........',
  '......TTTttTTtttT.......',
  '......TtttCttCCtTT......',
  '.....TtCCClCCllCtTT.....',
  '.....TtCllwllwwCttT.....',
  '....TTtlwwtwwCfllCT.....',
  '...TTtClfffftCtwlCtTT...',
  '..TTttClfffffCCflCCtTT..',
  '..TtCllwffffftCfwwlCtT..',
  '...TClffffffftCffflCtT..',
  '..TtClwftCCtfttffflCtT..',
  '..TtCwftCtftfCfffwltT...',
  '..TtCltCtfftfffffwCtT...',
  '..TTtClCfffCffffftlCtT..',
  '...TtClCfffCtffftlCttT..',
  '...TtClCffftCtttCwCtT...',
  '...TtCwCfffftCCCCwCtT...',
  '...TtClltfffftwwwlCtT...',
  '...TttCCwlwffwwCCCttT...',
  '...TTTtClClwwllCtttTT...',
  '.....TtCttCllCCCTTT.....',
  '......TtTttCCtttT.......',
  '......TTTTttCTTT........',
  '..........TTtT.T........',
  '...........TT...........',
  '........................',
];
const PORTAL = {
  // ordem sugerida pros PTQ_* (pet.h): abrindo 1-3, aberto 1-2 (pra fechar, o main toca o abrindo de trás pra frente)
  quadros: [PORTAL_ABRE1, PORTAL_ABRE2, PORTAL_ABRE3, PORTAL1, PORTAL2],
  cores: PORTAL_CORES,
};
// Tamanhos (pra pet.h, como WK_IMPACTO_H): Tanus 30x24, Tór caído 20x16 (SPR_W x SPR_H), Capitão 24x16, martelo 8x8,
// portal 24x28. Sugestão de saída no bichos.h, no mesmo molde do ATORES_WK: PAL_TANUS e PAL_PORTAL novas; TORC_Q,
// CAP_Q e MARTELO_Q com PAL_TOR; TANUS_Q[][TANUS_H], CAP_Q[][SPR_H], MARTELO_Q[][MARTELO_H], PORTAL_Q[][PORTAL_H].
// Fala da cena (texto do Davi, não mudar): o Tór sentado (TORC_SABIA) diz "Eu sabia!".
const MARTELO_FALA_TOR = 'Eu sabia!';

// gato: o mesmo desenho serve pro cinza e pro laranja (que ganha listras 'T' por cima)
const GATO_LADO = [
  '....................', '....................', '.............D....D.', '.D..........DOD..DOD',
  'DOD.........DOODDOOD', 'DOD.........DOOOOKOD', '.DOD........DOOOOOrD', '..DOD.......DOOOOOOD',
  '...DODDDDDDDDOOOOOD.', '....DOOOOOOOOOOOOD..', '....DOOOOOOOOOOOOD..', '....DOOLLLLLLLOOOD..',
  '....DDDDDDDDDDDDDD..', '', '', '',
];
const GATO_COSTAS = [
  '....................', '......D......D......', '.....DOD....DOD.....', '.....DOODDDDOOD.....',
  '.....DOOOOOOOOD.....', '.....DOOOOOOOOD.....', '......DOOOOOOD......', '.....DOOOOOOOOD.....',
  '....DOOOOOOOOOOD....', '....DOOOOOOOOOOD....', '....DOOOOOOOOOOD....', '....DOOOOOOOOOOD....',
  '....DDOOOOOOOODD....', '...DOD..DOD...DOD...', '...DD...DOD....DD...', '.........DD.........',
];
const GATO_FRENTE = [
  '....................', '...D..........D.....', '..DOD........DOD....', '..DOOD......DOOD....',
  '..DOOODDDDDDOOOD....', '..DOOOOOOOOOOOOD....', '..DOKKOOOOOOKKOD....', '..DOKWOOOOOOKWOD....',
  'bbDOOOOOrrOOOOODbb..', '..DOOOOOOOOOOOOD...D', '...DOOLLLLLLOOD...DO', '..DOOLLLLLLLLOOD.DOD',
  '..DOOLLLLLLLLOODDOD.', '..DOOOLLLLLLOOODOD..', '...DDOODDDDOODDD....', '....DDD....DDD......',
];

// pinta 'T' nos pontos [y, x] que ainda são corpo ('O')
const listras = (linhas, pontos) => linhas.map((l, y) =>
  [...l].map((c, x) => (c === 'O' && pontos.some(([py, px]) => py === y && px === x) ? 'T' : c)).join(''));

function gato(id, nome, cores, riscos = { lado: [], costas: [], frente: [] }) {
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

// olho: letras do olho; fechado: letra da pálpebra; pes: 1ª linha dos pés; passo 'onda' = sem pé
const BICHOS = [
  gato('GATO', 'Gato', { O: 0x7C8190, D: 0x3A3D48, L: 0xDCDFE6, K: 0x1E1E24, W: 0xFFFFFF, r: 0xF29BB5, b: 0xB8BCC6 }),
  {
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
  },
  {
    id: 'FANTASMA', nome: 'Fantasminha', olhos: [5, 6], olho: 'K', pes: 13, passo: 'onda',
    cores: { O: 0xF4F1FA, D: 0x8C80A8, K: 0x2E2840, r: 0xF2B4C8 },
    px: [
      '....................', '......DDDDDDD.......', '....DDOOOOOOODD.....', '...DOOOOOOOOOOOD....',
      '..DOOOOOOOOOOOOOD...', '..DOOKKOOOOOKKOOD...', '..DOOKKOOOOOKKOOD...', '.DOOOOOOOOOOOOOOOD..',
      '.DOrrOOOOKOOOOrrOD..', '.DOOOOOOOOOOOOOOOD..', '.DOOOOOOOOOOOOOOOD..', '.DOOOOOOOOOOOOOOOD..',
      '.DOOOOOOOOOOOOOOOD..', '.DOOODOOOODOOOODOD..', '.DOD.DOOD.DOOD.DOD..', '..D...DD...DD...D...',
    ],
  },
  {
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
  },
  {
    id: 'ROBO', nome: 'Robozinho', olhos: [5, 6], olho: 'C', fechado: 'C', pes: 14, costas: 'Y',
    cores: { O: 0xA9B4C2, D: 0x3B4250, L: 0xDDE3EA, K: 0x1F2733, C: 0x5FE3E0, Y: 0xF5C26B, R: 0xE5534B },
    px: [
      '.........Y..........', '.........D..........', '.....DDDDDDDDDD.....', '....DLLLLLLLLLLD....',
      '...DOKKKKKKKKKKOD...', '..DDOKCCKKKKCCKODD..', '..DOOKCCKKKKCCKOOD..', '..DDOKKKCCCCKKKODD..',
      '...DOOOOOOOOOOOOD...', '....DDDDDDDDDDDD....', '...DOLLLLLLLLLLOD...', '..DOOLLYLLLLRLLOOD..',
      '..DOOLLLLLLLLLLOOD..', '...DOOOOOOOOOOOOD...', '....DDOODDDDOODD....', '....DDDD....DDDD....',
    ],
  },
  {
    id: 'GOTA', nome: 'Gotinha', olhos: [8, 9], olho: 'KW', pes: 14, passo: 'onda',
    cores: { O: 0x5DA9E9, D: 0x2C6CA8, L: 0xBFE1FA, K: 0x14304A, W: 0xFFFFFF, r: 0xF2A7C0 },
    px: [
      '....................', '....................', '.........DD.........', '........DLOD........',
      '.......DLOOOD.......', '......DLOOOOOD......', '.....DLLOOOOOOD.....', '....DLOOOOOOOOOD....',
      '...DOOKKOOOOKKOOD...', '..DOOOKWOOOOKWOOOD..', '.DOOOOOOOKKOOOOOOOD.', '.DOrrOOOOOOOOOOrrOD.',
      'DOOOOOOOOOOOOOOOOOOD', 'DOOOOOOOOOOOOOOOOOOD', '.DDOOOOOOOOOOOOOODD.', '...DDDDDDDDDDDDDD...',
    ],
  },
  {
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
  },
  {
    id: 'GEMINI', nome: 'Gemini', olhos: [6, 7], olho: 'KW', pes: 13, passo: 'onda',
    cores: { O: 0x4A8BF5, M: 0x6F7FE6, V: 0x9B6FD8, D: 0x232C6B, L: 0xC2DBFF, K: 0x14183A, W: 0xFFFFFF, r: 0xF29BB8 },
    px: [
      '.........OO.........', '.........LO.........', '........OLOO........', '........OLOO........',
      '.......OOLOOO.......', '......OOOOOMMM......', '....OOOKWOMKWMMM....', 'OLLLLOOKKMMKKMVVVVVV',
      'OOOOOOrMMMMMMrVVVVVV', '....OMMMMKKVVVVV....', '......MMMMVVVV......', '.......MVVVVV.......',
      '........VVVV........', '........VVVV........', '.........VV.........', '.........VV.........'
    ],
  },
  // no fim da lista: o config.ini guarda o índice, então quem já escolheu um bicho não muda
  gato('GATO_LARANJA', 'Gatinho laranja',
    { O: 0xF29A3E, D: 0x7A3A12, T: 0xC4621C, L: 0xFFE9CF, K: 0x2B1A0E, W: 0xFFFFFF, r: 0xF29BB5, b: 0xF5D7B0 },
    {
      // listras de malhado: costas e rabo de lado; faixas nas costas de quem escala; "M" na testa
      lado: [[9, 6], [10, 6], [9, 9], [10, 9], [9, 12], [5, 1], [7, 3]],
      costas: [[4, 9], [4, 10], [5, 9], [5, 10], [8, 5], [8, 14], [10, 5], [10, 14], [14, 9]],
      frente: [[5, 6], [5, 8], [5, 9], [5, 11], [12, 3], [12, 14], [11, 18], [13, 16]],
    }),
  {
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
  },
  {
    id: 'DOMM', nome: 'Dr. Domm', olhos: [6, 7], olho: 'KW', pes: 14,
    // ao digitar dispara o raio em vez de arremessar na cesta; a luta contra o Tór é só pelo Lutar agora
    // do menu (acao: 'raio' pede as poses RAIO e LUTA). Nas
    // poses à mão com braço longe do corpo, cabeca = colunas do capuz, pro fone não abraçar o braço.
    acao: 'raio',
    // no evento das plataformas ele não sobe a escada de tábuas: voa (pose ESCALANDO, a do voo de costas)
    subida: 'voo',
    pensando: 'Domm trama…',
    // bordões do raio, curtos: o balão é de uma linha só, centrado em cima da cabeça
    bordoes: [
      'Curvem-se diante de Domm!', 'Domm não erra!', 'Ninguém digita como Domm!', 'Domm ordena: digitem!',
      'Domm é implacável!', 'Domm não pede, Domm manda!', 'Admirem o poder de Domm!', 'Domm nunca perde!',
      'Cada tecla serve a Domm!', 'Tremam diante de Domm!',
    ],
    manual: {
      ANDAR: { cabeca: [2, 17], quadros: [domm_passo('juntos', 11, 11), domm_passo('esq', 10, 12), domm_passo('juntos', 11, 11), domm_passo('dir', 12, 10)] },
      CAINDO: { cabeca: [2, 17], quadros: [DOMM_CAINDO] },
      PULO: { montar: domm_pulo },
      ACENO: { montar: domm_aceno },
      ESCALANDO: { olhos: [6, 7], cabeca: [2, 17], quadros: DOMM_VOANDO },
      RAIO: { montar: domm_raio },
      LUTA: { montar: domm_luta },
      CAPA: { montar: domm_capa },
    },
    // no notebook, tramando: olhos apertados (some a linha de cima do olho) e a tampa com a marca verde
    retoque: {
      TRABALHANDO: (q) => q.map((l, y) => (y === 7 ? l.replace(/K/g, 'D') : y >= 10 ? l.replace(/W/g, 'E') : l)),
    },
    cores: {
      O: 0x9AA3AD, D: 0x1B2320, L: 0xD9DFE5, M: 0x5F6872, K: 0x0B0E0C, W: 0xF2F5EE,
      H: 0x2F7D3B, h: 0x1A4A24, b: 0x5A3C1C, B: 0xE0B640,
      E: 0x7CFF5A, e: 0x2BD14A, Q: 0xEFFFE0, q: 0x167A2C,
    },
    px: DOMM,
  },
];

const POSES = ['PARADO', 'ANDAR', 'SENTADO', 'DORMINDO', 'PEGO', 'CAINDO', 'POUSO', 'PULO',
  'ACENO', 'TRABALHANDO', 'ESCALANDO', 'CHUTANDO', 'OUVINDO', 'PEGANDO', 'LEVANTANDO', 'SAQUE', 'ARREMESSO', 'RAIO', 'LUTA', 'CAPA'];
const QUADROS = [2, 4, 1, 2, 2, 1, 1, 3, 3, 3, 2, 1, 2, 1, 1, 6, 9, 6, 3, 2];
// poses do vôlei: o original (sprites.h) também ganha, pelas mesmas regras
const NOVAS = ['PEGANDO', 'LEVANTANDO', 'SAQUE'];
// bicho sem desenho próprio dessas fica com { NULL, 0 }: sem ARREMESSO o main.c monta a cesta com as
// poses que ele já tem; RAIO, LUTA e CAPA (a da Chegada em Wakanda) são obrigatórios pra quem tem acao: 'raio'
const OPCIONAIS = ['ARREMESSO', 'RAIO', 'LUTA', 'CAPA'];
// ação enquanto você digita (ACAO_* em src/pet.h); a cesta é o padrão
const ACOES = { cesta: 'ACAO_CESTA', raio: 'ACAO_RAIO' };
// como sobe no evento das plataformas (SUBIDA_* no pet.h): a escada de tábuas, o padrão, ou voando
const SUBIDAS = { escada: 'SUBIDA_ESCADA', voo: 'SUBIDA_VOO' };
const BORDAO_MAX = 28; // letras: mais que isso não cabe no balão no tamanho pequeno
const RESERVADAS = 'PpGg'; // fone e notebook usam a PALETA global

// ---------- grade ----------

const grade = (linhas) => linhas.map((l) => [...l]);
const copia = (g) => g.map((l) => [...l]);
const vazia = () => Array.from({ length: H }, () => Array(W).fill('.'));
const pintar = (g, x, y, c, so_vazio = false) => {
  if (x < 0 || x >= W || y < 0 || y >= H) return;
  if (so_vazio && g[y][x] !== '.') return;
  g[y][x] = c;
};
const bordas = (linha) => {
  let l = -1, r = -1;
  linha.forEach((c, x) => { if (c !== '.') { if (l < 0) l = x; r = x; } });
  return [l, r];
};
const cheios = (linha) => linha.filter((c) => c !== '.').length;

function deslocar_x(g, linhas, dx, coluna_min = 0) {
  for (const y of linhas) {
    const velha = [...g[y]];
    for (let x = coluna_min; x < W; x++) g[y][x] = '.';
    for (let x = coluna_min; x < W; x++) if (velha[x] !== '.') pintar(g, x + dx, y, velha[x]);
  }
}

// ---------- rosto ----------

function piscar(b, g, dy = 0) {
  const ultima = b.olhos[b.olhos.length - 1] + dy;
  for (const y0 of b.olhos) {
    const y = y0 + dy, l = [...g[y]];
    for (let x = 0; x < W; x++) {
      if (!b.olho.includes(l[x])) continue;
      if (y === ultima) { g[y][x] = b.fechado ?? 'K'; continue; }
      let v = 'O';
      for (let d = 1; d < W; d++) {
        const e = l[x - d], f = l[x + d];
        if (e && !b.olho.includes(e)) { v = e; break; }
        if (f && !b.olho.includes(f)) { v = f; break; }
      }
      g[y][x] = v;
    }
  }
  return g;
}

// olho arregalado: brilho no canto de cada olho escuro da 1ª linha
function surpreso(b, g, dy = 0) {
  const y = b.olhos[0] + dy;
  for (let x = 0; x < W; x++) {
    if (g[y][x] !== 'K' || !b.olho.includes('W')) continue;
    const ini = x;
    while (x + 1 < W && 'KW'.includes(g[y][x + 1])) x++;
    const corrida = g[y].slice(ini, x + 1);
    if (corrida.length >= 2 && !corrida.includes('W')) g[y][x] = 'W';
  }
  return g;
}

// ---------- corpo ----------

const linhas_pe = (b) => Array.from({ length: H - b.pes }, (_, i) => b.pes + i);

function levantar_pe(b, g, esquerdo) {
  for (const y of linhas_pe(b))
    for (let x = esquerdo ? 0 : W / 2; x < (esquerdo ? W / 2 : W); x++) {
      if (g[y][x] === '.') continue;
      g[y][x] = y === H - 1 ? '.' : 'D';
    }
  return g;
}

function andar(b) {
  const base = grade(b.px);
  if (b.passo === 'onda') {
    const q = [0, 1, 0, -1].map((dx) => { const g = copia(base); deslocar_x(g, linhas_pe(b), dx); return g; });
    return q;
  }
  return [copia(base), levantar_pe(b, copia(base), true), copia(base), levantar_pe(b, copia(base), false)];
}

function sentar(b) {
  const base = grade(b.px), g = vazia();
  if (b.passo === 'onda') {
    for (let y = 0; y < H - 1; y++) g[y + 1] = [...base[y]];
    g[H - 1] = g[H - 1].map((c) => (c === '.' ? '.' : 'D'));
    return g;
  }
  for (let y = 0; y < b.pes; y++) g[y + 1] = [...base[y]];
  g[b.pes] = g[b.pes].map((c) => (c === '.' ? '.' : 'D'));
  const [l, r] = bordas(g[b.pes]), pe = b.pe ?? 'O';
  for (let y = b.pes + 1; y < H; y++) {
    ['D', pe, pe, 'D'].forEach((c, i) => { pintar(g, l - 1 + i, y, c); pintar(g, r - 2 + i, y, c); });
  }
  return g;
}

function pego(b) {
  const f0 = surpreso(b, grade(b.px)), f1 = copia(f0);
  deslocar_x(f1, linhas_pe(b), -1);
  return [f0, f1];
}

// amassa tirando 2 linhas do corpo abaixo dos olhos (repetidas primeiro); a cabeça desce 2
function amassar(b) {
  const base = grade(b.px), ini = b.olhos[b.olhos.length - 1] + 1;
  const cand = [];
  for (let y = b.pes - 2; y >= ini; y--) if (base[y].join('') === base[y + 1].join('')) cand.push(y);
  for (let y = b.pes - 2; y >= ini && cand.length < 2; y--) if (!cand.includes(y)) cand.push(y);
  const fica = base.filter((_, y) => !cand.slice(0, 2).includes(y));
  while (fica.length < H) fica.unshift(Array(W).fill('.'));
  return fica;
}

function acenar(b) {
  const base = grade(b.px), [, r] = bordas(base[b.olhos[0]]);
  const x0 = Math.min(r + 1, W - 3), pata = ['.D.', 'DOD', 'DOD'];
  return [-2, -3, -1].map((dy) => {
    const g = copia(base), y0 = Math.max(0, b.olhos[0] + dy);
    pata.forEach((l, j) => [...l].forEach((c, i) => { if (c !== '.') pintar(g, x0 + i, y0 + j, c); }));
    return g;
  });
}

function trabalhar(b, notebook) {
  return notebook.map((nb) => {
    const g = sentar(b);
    nb.forEach((l, y) => [...l].forEach((c, x) => { if ('gGW'.includes(c) && y >= 10) g[y][x] = c; }));
    return g;
  });
}

// de costas: só contorno, corpo e o que ainda aparece por trás (orelha, antena)
function escalar(b) {
  const costas = grade(b.px);
  for (let y = 0; y < b.pes; y++)
    for (let x = 0; x < W; x++) {
      const c = costas[y][x];
      if (c !== '.' && c !== 'D' && !(b.costas ?? '').includes(c)) costas[y][x] = 'O';
    }
  let topo = 0;
  while (topo < H && cheios(costas[topo]) < 6) topo++;
  const y0 = Math.max(0, topo - 2);
  const esq = ['DD.', 'DOD', '.DO'], dir = ['.DD', 'DOD', 'OD.'];
  return [[esq, 1, true], [dir, W - 4, false]].map(([pata, x0, pe_esq]) => {
    const g = copia(costas);
    pata.forEach((l, j) => [...l].forEach((c, i) => { if (c !== '.') pintar(g, x0 + i, y0 + j, c); }));
    if (b.passo === 'onda') deslocar_x(g, linhas_pe(b), pe_esq ? 1 : -1);
    else levantar_pe(b, g, pe_esq);
    return g;
  });
}

function chutar(b) {
  const g = grade(b.px);
  deslocar_x(g, linhas_pe(b), b.passo === 'onda' ? 1 : 2, W / 2);
  return g;
}

// balanço da música: corpo desce 1, pés ficam
function balancar(b) {
  const base = grade(b.px), g = copia(base);
  for (let y = b.pes - 1; y >= 1; y--) g[y] = [...base[y - 1]];
  g[0] = Array(W).fill('.');
  return g;
}

// ---------- vôlei ----------

const PATA_ALTA = ['.D.', 'DOD', 'DOD'];      // a mesma do aceno
const PATA_FRENTE = ['.DD', 'DOD', 'OD.'];    // esticada pra cima e pra frente
const PATA_BAIXO = ['OD.', 'DOD', '.DD'];     // esticada pra baixo e pra frente
const BRACO = ['..DD', '.DOD', 'DOD.', 'OD..']; // braço inteiro esticado pra cima e pra frente
const carimbar = (g, pata, x0, y0) =>
  pata.forEach((l, j) => [...l].forEach((c, i) => { if (c !== '.') pintar(g, x0 + i, y0 + j, c); }));

// agachado (como no pouso), a pata da frente desce até a bola, que está no chão do lado
function pegar_bola(b) {
  const g = amassar(b), y0 = b.pes - 4, [, r] = bordas(g[y0]);
  carimbar(g, PATA_BAIXO, Math.min(r, W - 3), y0);
  return g;
}

// as duas patas no alto, dos lados da cabeça: a bola vai em cima (e é a pose logo depois do lançamento)
function levantar_bola(b) {
  const g = grade(b.px), [l, r] = bordas(g[b.olhos[0]]), y0 = Math.max(0, b.olhos[0] - 3);
  carimbar(g, PATA_ALTA, Math.max(0, l - 3), y0);
  carimbar(g, PATA_ALTA, Math.min(r + 1, W - 3), y0);
  return g;
}

// Saque em 6 quadros, como na sequência de um saque viagem:
// 0 impulso (agachado, braços pra trás), 1 subindo (esticado, braços pro alto), 2 armando (corpo em
// arco, braço do golpe atrás da cabeça), 3 golpe (braço esticado na bola), 4 seguindo (braço desce na
// frente, corpo dobra), 5 pouso (agachado de novo). Quem corre de lado (andar desenhado à mão) saca
// de lado, com o mesmo corpo da corrida; quem anda de frente saca de frente, inclinando o corpo.
const espelho = (pata) => pata.map((l) => [...l].reverse().join(''));

// cisalhamento vertical: a coluna x sobe round(k*(x - piv)); k > 0 levanta a frente (cabeça à direita)
function inclinar_v(g, k, piv) {
  const n = vazia();
  for (let x = 0; x < W; x++) {
    const s = Math.round(k * (x - piv));
    for (let y = 0; y < H; y++) if (g[y][x] !== '.') pintar(n, x, y - s, g[y][x]);
  }
  return n;
}

// cisalhamento horizontal: a linha y anda round(k*(base - y)); k > 0 inclina pra frente (direita)
function inclinar_h(g, k, base) {
  const n = vazia();
  for (let y = 0; y < H; y++) {
    const s = y < base ? Math.round(k * (base - y)) : 0;
    for (let x = 0; x < W; x++) if (g[y][x] !== '.') pintar(n, x + s, y, g[y][x]);
  }
  return n;
}

const topo_em = (g, x0, x1) => {
  for (let y = 0; y < H; y++) for (let x = x0; x <= x1; x++) if (g[y][x] !== '.') return y;
  return 0;
};
const borda_dir = (g, y) => bordas(g[Math.max(0, Math.min(H - 1, y))])[1];

// primeira linha só de pernas, de baixo pra cima (linhas bem mais estreitas que o corpo)
function linha_pernas(g) {
  let y = H - 1;
  while (y > 8 && cheios(g[y - 1]) <= 8) y--;
  return y;
}

// no ar: as pernas encolhem uma linha
function encolher(g) {
  const n = copia(g), L = linha_pernas(g);
  if (L >= H - 1) return n;
  n.splice(L, 1);
  n.push(Array(W).fill('.'));
  return n;
}

// agachado: o corpo desce uma linha e some uma linha de perna
function agachar(g) {
  const L = linha_pernas(g), n = vazia();
  for (let y = 0; y < L; y++) n[y + 1] = [...g[y]];
  for (let y = L + 1; y < H; y++) n[y] = [...g[y]];
  return n;
}

function sacar_lado(b) {
  const m = b.manual.ANDAR, [c0, c1] = m.cabeca, lado = grade(m.quadros[0]);
  const piv = Math.round((c0 + c1) / 2) - 6, meio = (c0 + c1) / 2;
  const sobe = (k) => Math.round(k * (meio - piv)); // quanto a cabeça sobe no cisalhamento
  const quadro = (g, k, dy_extra, patas) => {
    const n = k ? inclinar_v(g, k, piv) : copia(g), ht = topo_em(n, c0, c1);
    patas(n, ht);
    return [n, dy_extra - sobe(k), m];
  };
  const pe = (n, x, y, pata) => carimbar(n, pata, Math.max(0, Math.min(W - pata[0].length, x)), Math.max(0, y));
  const agachado = agachar(lado), noar = encolher(lado);
  return {
    // pega e levanta de lado também, pra não virar de frente no meio da jogada
    pegando: quadro(agachado, -0.1, 1, (n, ht) => pe(n, c1 - 1, ht + 3, PATA_BAIXO)),
    levantando: quadro(lado, 0.2, 0, (n, ht) => { pe(n, c0, ht - 3, PATA_ALTA); pe(n, c1 - 2, ht - 3, PATA_ALTA); }),
    saque: [
      quadro(agachado, 0, 1, (n, ht) => pe(n, c0 - 3, ht + 4, espelho(PATA_BAIXO))),
      quadro(noar, 0.25, 0, (n, ht) => { pe(n, c1 - 2, ht - 3, PATA_ALTA); pe(n, c0 - 1, ht - 3, PATA_ALTA); }),
      quadro(noar, 0.4, 0, (n, ht) => { pe(n, c0 - 2, ht - 4, espelho(BRACO)); pe(n, c1 - 2, ht - 3, PATA_ALTA); }),
      quadro(noar, 0.3, 0, (n, ht) => pe(n, c1 - 3, ht - 4, BRACO)),
      quadro(noar, -0.15, 0, (n, ht) => pe(n, c1 - 1, ht + 3, PATA_BAIXO)),
      quadro(agachado, 0, 1, (n, ht) => pe(n, c1 - 1, ht + 4, PATA_BAIXO)),
    ],
  };
}

function sacar_frente(b) {
  const oy = b.olhos[0], base = grade(b.px);
  const no_ar = (g) => {
    if (b.passo === 'onda') deslocar_x(g, linhas_pe(b), -1);
    else { levantar_pe(b, g, true); levantar_pe(b, g, false); }
    return g;
  };
  // patas pelas bordas da cabeça já inclinada
  const patas = (g, lista) => {
    const [l, r] = bordas(g[oy]);
    for (const [lado, pata, dy] of lista) {
      const x = lado > 0 ? Math.min(r + 1, W - pata[0].length) : Math.max(0, l - pata[0].length);
      carimbar(g, pata, x, Math.max(0, oy + dy));
    }
    return g;
  };
  const agachado = (g) => {
    const y0 = b.pes - 4, [l, r] = bordas(g[y0]);
    carimbar(g, espelho(PATA_BAIXO), Math.max(0, l - 2), y0);
    carimbar(g, PATA_BAIXO, Math.min(r, W - 3), y0);
    return g;
  };
  return {
    pegando: [pegar_bola(b), 2],
    levantando: [levantar_bola(b), 0],
    saque: [
      [agachado(amassar(b)), 2],
      [patas(no_ar(copia(base)), [[-1, PATA_ALTA, -4], [1, PATA_ALTA, -4]]), 0],
      // arco: inclina pra trás, braço do golpe esticado lá atrás, o outro aponta a bola
      [patas(no_ar(inclinar_h(base, -0.25, b.pes)), [[-1, espelho(BRACO), -5], [1, PATA_ALTA, -4]]), 0],
      // golpe: o corpo vem pra frente junto com o braço inteiro esticado na bola
      [patas(no_ar(piscar(b, inclinar_h(base, 0.25, b.pes))), [[1, BRACO, -5]]), 0],
      [patas(no_ar(inclinar_h(base, 0.3, b.pes)), [[1, PATA_BAIXO, 1]]), 0],
      [agachado(amassar(b)), 2],
    ],
  };
}

const lado_ou_frente = (b) => (b.manual?.ANDAR?.cabeca ? sacar_lado(b) : sacar_frente(b));

// coluna do centro da cabeça menos o meio do sprite: a lógica põe a bola e a mão ali (de lado ela fica na ponta)
const cabeca_dx = (b) => (b.manual?.ANDAR?.cabeca ? Math.round((b.manual.ANDAR.cabeca[0] + b.manual.ANDAR.cabeca[1] + 1) / 2 - W / 2) : 0);

// ---------- fone ----------

// cab (poses desenhadas à mão): olhos e colunas da cabeça, pra não abraçar o corpo de lado.
// Pose à mão sem cabeca (de frente, como a parada) leva o fone igual ao das poses derivadas.
function fone(b, g0, dy, cab) {
  const olhos = cab?.olhos ?? b.olhos, x0 = cab?.cabeca[0] ?? 0, x1 = cab?.cabeca[1] ?? W - 1;
  const g = copia(g0), e0 = olhos[0] + dy, e1 = olhos[olhos.length - 1] + dy;
  const bordas = (linha) => {
    let l = -1, r = -1;
    for (let x = x0; x <= x1; x++) if (linha[x] !== '.') { if (l < 0) l = x; r = x; }
    return [l, r];
  };
  const cheios = (linha) => linha.slice(x0, x1 + 1).filter((c) => c !== '.').length;
  // De gorro não há linha livre acima da cabeça pra faixa: ela passa por baixo do gorro e só as
  // conchas aparecem, sem pintar por cima do gorro (o pompom fica na frente da concha).
  if (!b.gorro) {
    let topo = 0;
    while (topo < H && cheios(g[topo]) < (cab ? 3 : 6)) topo++;
    const arco = topo - 1;
    if (arco >= 0) {
      const [l, r] = bordas(g[topo]);
      for (let x = l - 1; x <= r + 1; x++) pintar(g, x, arco, 'P', true);
    }
    for (let y = topo; y < e0 - 1; y++) {
      const [l, r] = bordas(g[y]);
      for (const x of [l - 2, l - 1, r + 1, r + 2]) pintar(g, x, y, 'P', true);
    }
  }
  const concha = (x, y, c) => { if (!b.gorro || !GORRO_LETRAS.includes(g[y]?.[x])) pintar(g, x, y, c); };
  const [l, r] = bordas(g0[e0]);
  for (let y = e0 - 1; y <= e1 + 1; y++) {
    concha(l - 2, y, 'P'); concha(l - 1, y, 'P'); concha(l, y, 'p');
    concha(r, y, 'p'); concha(r + 1, y, 'P'); concha(r + 2, y, 'P');
  }
  return g;
}

// ---------- montagem ----------

function notebook_do_original() {
  const s = readFileSync(`${raiz}src/sprites.h`, 'utf8');
  const bloco = s.match(/SPR_TRABALHANDO\[\]\[SPR_H\] = \{([\s\S]*?)\n\};/)[1];
  return bloco.split(/\n    \},?/).map((q) => [...q.matchAll(/"([^"]+)"/g)].map((m) => m[1])).filter((q) => q.length);
}

// o original é desenhado à mão no sprites.h; aqui ele vira bicho só pra ganhar as poses NOVAS
function o_original() {
  const s = readFileSync(`${raiz}src/sprites.h`, 'utf8');
  const parado = s.match(/SPR_PARADO\[\]\[SPR_H\] = \{([\s\S]*?)\n    \}/)[1];
  const paleta = s.match(/PALETA\[\] = \{([\s\S]*?)\};/)[1];
  const px = [...parado.matchAll(/"([^"]+)"/g)].map((m) => m[1]);
  const usadas = new Set(px.join(''));
  const cores = {};
  for (const [, c, v] of paleta.matchAll(/\{ '(.)', 0x([0-9A-Fa-f]+) \}/g)) if (usadas.has(c) && !RESERVADAS.includes(c)) cores[c] = parseInt(v, 16);
  return { id: 'ORIGINAL', nome: 'Original', olhos: [6, 7], olho: 'K', pes: 14, so: NOVAS, cores, px };
}

function poses(b, notebook) {
  const base = grade(b.px), pulo_meio = pego(b)[0], volei = lado_ou_frente(b);
  const lista = {
    PARADO: [[base, 0], [piscar(b, copia(base)), 0]],
    ANDAR: andar(b).map((g) => [g, 0]),
    SENTADO: [[sentar(b), 1]],
    DORMINDO: [[piscar(b, sentar(b), 1), 1], [piscar(b, sentar(b), 1), 1]],
    PEGO: pego(b).map((g) => [g, 0]),
    CAINDO: [[pulo_meio, 0]],
    POUSO: [[amassar(b), 2]],
    PULO: [[amassar(b), 2], [pulo_meio, 0], [copia(base), 0]],
    ACENO: acenar(b).map((g) => [g, 0]),
    TRABALHANDO: trabalhar(b, notebook).map((g) => [g, 1]),
    ESCALANDO: escalar(b).map((g) => [g, 0]),
    CHUTANDO: [[chutar(b), 0]],
    OUVINDO: [[base, 0], [balancar(b), 1]],
    PEGANDO: [volei.pegando],
    LEVANTANDO: [volei.levantando],
    SAQUE: volei.saque,
  };
  const montadas = {};
  for (const [p, m] of Object.entries(b.manual ?? {})) {
    // montar(f, com): a pose decide onde o fone entra (antes de braço e giro); f(q, dy) põe ou não o
    // fone; com diz qual das duas versões está sendo montada (pra quem desenha o próprio fone)
    if (m.montar) {
      montadas[p] = { sem: m.montar((q) => [...q], false), com: m.montar((q, dy = 0) => fone(b, grade(q), dy).map((l) => l.join('')), true) };
      continue;
    }
    lista[p] = m.quadros.map((q, i) => [grade(q), m.dys?.[i] ?? 0, m.cabeca ? m : undefined]);
  }
  // retoque: muda uma pose derivada (antes do fone), sem precisar redesenhar
  for (const [p, fn] of Object.entries(b.retoque ?? {}))
    lista[p] = lista[p].map(([g, ...resto]) => [grade(fn(g.map((l) => l.join('')))), ...resto]);
  const sem = {}, com = {};
  for (const p of b.so ?? POSES) {
    if (montadas[p]) { sem[p] = montadas[p].sem; com[p] = montadas[p].com; continue; }
    if (!lista[p]) continue; // opcional sem desenho
    sem[p] = lista[p].map(([g]) => g.map((l) => l.join('')));
    com[p] = lista[p].map(([g, dy, cab]) => fone(b, g, dy, cab).map((l) => l.join('')));
  }
  if (com.OUVINDO) sem.OUVINDO = com.OUVINDO;
  return { sem, com };
}

function validar(b, quadros) {
  const ok = new Set([...Object.keys(b.cores), ...RESERVADAS, 'W', '.']);
  for (const c of RESERVADAS) if (c in b.cores) throw new Error(`${b.nome}: '${c}' é reservada`);
  for (const [p, qs] of Object.entries(quadros))
    qs.forEach((q, i) => {
      if (q.length !== H) throw new Error(`${b.nome} ${p}[${i}]: ${q.length} linhas`);
      q.forEach((l, y) => {
        if (l.length !== W) throw new Error(`${b.nome} ${p}[${i}] linha ${y}: ${l.length} colunas`);
        for (const c of l) if (!ok.has(c)) throw new Error(`${b.nome} ${p}[${i}]: letra '${c}' sem cor`);
      });
    });
}

const hex = (n) => `0x${n.toString(16).toUpperCase().padStart(6, '0')}`;
const matriz = (nome, qs) =>
  `static const char *const ${nome}[][SPR_H] = {\n` +
  qs.map((q) => `    {\n${q.map((l) => `        "${l}",`).join('\n')}\n    }`).join(',\n') + '\n};\n';

const notebook = notebook_do_original();
let saida = `/* Gerado por tools/gerar_bichos.mjs; não editar à mão. Incluir depois de pet.h e sprites.h. */
#ifndef BICHOS_H
#define BICHOS_H

#include <stddef.h>

enum { ${POSES.map((p) => `P_${p}`).join(', ')}, N_POSES };
typedef struct { const char *const (*q)[SPR_H]; int n; } Pose;
/* acao: ACAO_* (pet.h); pensando: balão do clique (NULL = "Cerebrando…"); bordoes: balões do raio;
   subida: SUBIDA_* (pet.h), escada de tábuas ou voo no evento das plataformas;
   cabeca: centro da cabeça menos o meio do sprite, em pixels do sprite (de lado, na ponta) */
typedef struct {
    const wchar_t *nome; const Cor *paleta; int ncores; Pose pose[N_POSES], fone[N_POSES];
    int acao; const wchar_t *pensando; const wchar_t *const *bordoes; int nbordoes; int subida; int cabeca;
} Bicho;

`;
const json = [];
const linhas_tabela = [];
const original = o_original();
{
  const { sem, com } = poses(original, notebook);
  validar(original, sem); validar(original, com);
  for (const p of NOVAS) {
    saida += matriz(`B_ORIGINAL_${p}`, sem[p]);
    saida += matriz(`B_ORIGINAL_${p}_FONE`, com[p]);
  }
  json.push({ nome: original.nome, cores: Object.fromEntries(Object.entries(original.cores).map(([c, v]) => [c, `#${hex(v).slice(2)}`])), sem, com });
}
const orig = (p) => (NOVAS.includes(p) ? `B_ORIGINAL_${p}` : `SPR_${p}`);
const orig_fone = (p) => (p === 'OUVINDO' ? 'SPR_OUVINDO' : NOVAS.includes(p) ? `B_ORIGINAL_${p}_FONE` : `SPR_${p}_FONE`);
const ref = (n, tem = true) => (tem ? `{ ${n}, NQ(${n}) }` : '{ NULL, 0 }');
// texto em C: fora do ASCII vira \uXXXX (4 dígitos fixos, não emenda com a letra seguinte como \x faria)
const wtexto = (t) => `L"${[...t].map((c) => (c.codePointAt(0) > 0x7e ? `\\u${c.codePointAt(0).toString(16).padStart(4, '0')}` : c)).join('')}"`;
const extras = (b = {}) => `${ACOES[b.acao ?? 'cesta']}, ${b.pensando ? wtexto(b.pensando) : 'NULL'}, ` +
  (b.bordoes ? `BORDOES_${b.id}, NQ(BORDOES_${b.id})` : 'NULL, 0') + `, ${SUBIDAS[b.subida ?? 'escada']}`;
// o original (sprites.h) não tem as opcionais
linhas_tabela.push(`    { L"Original", PALETA, NQ(PALETA),\n      { ${POSES.map((p) => ref(orig(p), !OPCIONAIS.includes(p))).join(', ')} },\n      { ${POSES.map((p) => ref(orig_fone(p), !OPCIONAIS.includes(p))).join(', ')} },\n      ${extras()}, 0 }`);

for (const b of BICHOS) {
  const { sem, com } = poses(b, notebook);
  validar(b, sem); validar(b, com);
  POSES.forEach((p, i) => {
    if (!sem[p] && OPCIONAIS.includes(p)) return;
    if (!sem[p] || sem[p].length !== QUADROS[i]) throw new Error(`${b.nome} ${p}: ${sem[p]?.length ?? 0} quadros`);
  });
  if (!ACOES[b.acao ?? 'cesta']) throw new Error(`${b.nome}: ação '${b.acao}' não existe`);
  if (!SUBIDAS[b.subida ?? 'escada']) throw new Error(`${b.nome}: subida '${b.subida}' não existe`);
  if (b.acao === 'raio' && (!sem.RAIO || !sem.LUTA || !sem.CAPA)) throw new Error(`${b.nome}: acao 'raio' sem as poses RAIO, LUTA e CAPA`);
  for (const t of b.bordoes ?? []) if ([...t].length > BORDAO_MAX) throw new Error(`${b.nome}: bordão comprido: ${t}`);
  saida += `static const Cor PAL_${b.id}[] = { ${Object.entries(b.cores).map(([c, v]) => `{ '${c}', ${hex(v)} }`).join(', ')} };\n`;
  for (const p of POSES) {
    if (!sem[p]) continue;
    saida += matriz(`B_${b.id}_${p}`, sem[p]);
    if (p !== 'OUVINDO') saida += matriz(`B_${b.id}_${p}_FONE`, com[p]);
  }
  if (b.bordoes) saida += `static const wchar_t *const BORDOES_${b.id}[] = {\n${b.bordoes.map((t) => `    ${wtexto(t)},`).join('\n')}\n};\n`;
  const nome = b.nome.replace(/[^\x20-\x7e]/g, (c) => `\\x${c.charCodeAt(0).toString(16).padStart(4, '0')}`);
  linhas_tabela.push(`    { L"${nome}", PAL_${b.id}, NQ(PAL_${b.id}),\n      { ${POSES.map((p) => ref(`B_${b.id}_${p}`, !!sem[p])).join(', ')} },\n      { ${POSES.map((p) => ref(p === 'OUVINDO' ? `B_${b.id}_OUVINDO` : `B_${b.id}_${p}_FONE`, !!sem[p])).join(', ')} },\n      ${extras(b)}, ${cabeca_dx(b)} }`);
  json.push({ nome: b.nome, cabeca: cabeca_dx(b), acao: b.acao ?? 'cesta', subida: b.subida ?? 'escada', cores: Object.fromEntries(Object.entries(b.cores).map(([c, v]) => [c, `#${hex(v).slice(2)}`])), sem, com });
}

// Tór: só quadros e paleta (o main desenha na janela da luta); as falas saem em wchar_t como os bordões
validar({ nome: 'Tór', cores: TOR.cores }, { LUTA: TOR.quadros });
if (TOR.quadros.length !== 9) throw new Error(`Tór: ${TOR.quadros.length} quadros (são os 9 TQ_* do pet.h)`);
saida += `\n/* Tór, o outro ator da luta do Dr. Domm (TQ_* em pet.h); falas da luta, nessa ordem */\n`;
saida += `static const Cor PAL_TOR[] = { ${Object.entries(TOR.cores).map(([c, v]) => `{ '${c}', ${hex(v)} }`).join(', ')} };\n`;
saida += matriz('TOR_Q', TOR.quadros);
for (const [k, t] of Object.entries(LUTA_FALAS)) saida += `static const wchar_t LUTA_FALA_${k}[] = ${wtexto(t)};\n`;
json.push({ nome: 'Tór', cores: Object.fromEntries(Object.entries(TOR.cores).map(([c, v]) => [c, `#${hex(v).slice(2)}`])), sem: { LUTA: TOR.quadros }, com: {} });

// Chegada em Wakanda: os atores (só quadros e paleta; o main desenha nas janelas da cena), as pontas do galho do
// Grut, o feixe (FEIXE_REF: o pet.c estica cada coluna e rola uma linha por quadro) e o impacto no chão (64x12)
const ATORES_WK = [['TORM', 'Tór de machado', TORM, 5, 'TMQ_*'], ['ROQUE', 'Roque', ROQUE, 3, 'ROQ_*'], ['GRUT', 'Grut', GRUT, 3, 'GRQ_*']];
for (const [, nome, a, n, en] of ATORES_WK) {
  validar({ nome, cores: a.cores }, { WAKANDA: a.quadros });
  if (a.quadros.length !== n) throw new Error(`${nome}: ${a.quadros.length} quadros (são os ${n} ${en} do pet.h)`);
}
const grade_livre = (nome, cores, linhas, w, h) => {
  const ok = new Set([...Object.keys(cores), '.']);
  if (linhas.length !== h) throw new Error(`${nome}: ${linhas.length} linhas, esperado ${h}`);
  linhas.forEach((l, y) => {
    if ([...l].length !== w) throw new Error(`${nome} linha ${y}: ${l.length} colunas, esperado ${w}`);
    for (const c of l) if (!ok.has(c)) throw new Error(`${nome} linha ${y}: letra '${c}' sem cor`);
  });
};
grade_livre('GALHO_TRECHO', GRUT.cores, GALHO_TRECHO, 1, 3);
grade_livre('GALHO_PONTA', GRUT.cores, GALHO_PONTA, 4, 5);
grade_livre('FEIXE_REF', FEIXE_CORES, FEIXE_REF, W, H);
IMPACTO.forEach((q, i) => grade_livre(`IMPACTO${i + 1}`, IMPACTO_CORES, q, 64, 12));
if (IMPACTO.length !== 3) throw new Error('impacto: são 3 quadros');
for (const [c, v] of Object.entries(IMPACTO_CORES)) if (v === 0xFFFFFF) throw new Error(`feixe: '${c}' é branco puro`);
const lista = (nome, linhas) => `static const char *const ${nome}[] = { ${linhas.map((l) => `"${l}"`).join(', ')} };\n`;
saida += `\n/* Chegada em Wakanda: Tór de machado (TMQ_* em pet.h, paleta PAL_TOR), Roque (ROQ_*), Grut (GRQ_*) e as pontas do\n` +
  `   galho dele, o feixe (FEIXE_REF, esticado e rolado pelo pet.c) e o impacto no chão (IMPACTO_Q, 64x12, base na linha 11) */\n`;
for (const [id, , a] of ATORES_WK) {
  if (id !== 'TORM') saida += `static const Cor PAL_${id}[] = { ${Object.entries(a.cores).map(([c, v]) => `{ '${c}', ${hex(v)} }`).join(', ')} };\n`;
  saida += matriz(`${id}_Q`, a.quadros);
}
saida += lista('GALHO_TRECHO', GALHO_TRECHO) + lista('GALHO_PONTA', GALHO_PONTA);
saida += `static const Cor PAL_FEIXE[] = { ${Object.entries(IMPACTO_CORES).map(([c, v]) => `{ '${c}', ${hex(v)} }`).join(', ')} };\n`;
saida += `static const char *const FEIXE_REF[SPR_H] = {\n${FEIXE_REF.map((l) => `    "${l}",`).join('\n')}\n};\n`;
saida += `static const char *const IMPACTO_Q[][WK_IMPACTO_H] = {\n` +
  IMPACTO.map((q) => `    {\n${q.map((l) => `        "${l}",`).join('\n')}\n    }`).join(',\n') + '\n};\n';
for (const [id, nome, a] of ATORES_WK)
  json.push({ nome, cores: Object.fromEntries(Object.entries(a.cores).map(([c, v]) => [c, `#${hex(v).slice(2)}`])), sem: { WAKANDA: a.quadros }, com: {} });

// A cena do martelo: Tanus (TNQ_* em pet.h, TANUS_W x TANUS_H, PAL_TANUS), Tór caído (TCQ_*, 20x16), Capitão Estrela
// (CPQ_*, CAP_W x 16) e o martelo (MTQ_*, MARTELO_T x MARTELO_T) com a PAL_TOR, o portal (PTQ_*, PORTAL_W x PORTAL_H,
// PAL_PORTAL, sem branco) e a fala do Tór. O main desenha cada ator na janela dele.
const ATORES_MT = [['TANUS', 'Tanus', TANUS, 30, 24, 8, 'TNQ_*', 'TANUS_H'], ['TORC', 'Tór caído', TORC, W, H, 4, 'TCQ_*', 'SPR_H'],
  ['CAP', 'Capitão Estrela', CAP, 24, 16, 10, 'CPQ_*', 'SPR_H'], ['MARTELO', 'martelo', MARTELO, 8, 8, 6, 'MTQ_*', 'MARTELO_T'],
  ['PORTAL', 'portal', PORTAL, 24, 28, 5, 'PTQ_*', 'PORTAL_H']];
for (const [id, nome, a, w, h, n, en] of ATORES_MT) {
  if (a.quadros.length !== n) throw new Error(`${nome}: ${a.quadros.length} quadros (são os ${n} ${en} do pet.h)`);
  a.quadros.forEach((q, i) => grade_livre(`${id}[${i}]`, a.cores, q, w, h));
}
for (const [c, v] of Object.entries(PORTAL_CORES)) if (v === 0xFFFFFF) throw new Error(`portal: '${c}' é branco puro`);
// o "A" antigo do capacete e do peito (.L. / LLL / L.L, com A em volta) não volta em quadro nenhum do Capitão
CAP.quadros.forEach((q, i) => {
  for (let y = 0; y + 2 < q.length; y++)
    for (let x = 1; x + 1 < q[y].length; x++)
      if (q[y].slice(x - 1, x + 2) === 'ALA' && q[y + 1].slice(x - 2, x + 3) === 'ALLLA' && q[y + 2].slice(x - 1, x + 2) === 'LAL')
        throw new Error(`Capitão[${i}]: o A antigo na linha ${y}`);
});
// encaixe do empurrão: a base da luva do Tanus (linha 17/18) encosta no cabo do Tór (8 linhas abaixo do topo do Tanus)
[[TANUS_EMPURRA1, TORC_PRESO1], [TANUS_EMPURRA2, TORC_PRESO2]].forEach(([t, c], k) => {
  const base = 17 + k, cabo = c.findIndex((l) => l[1] === 'B');
  if (t[base].slice(20, 27) !== 'DDDDDDD' || cabo + 8 !== base + 1) throw new Error(`empurra ${k + 1}: o encaixe mudou`);
});
const matriz_h = (nome, qs, h) =>
  `static const char *const ${nome}[][${h}] = {\n` +
  qs.map((q) => `    {\n${q.map((l) => `        "${l}",`).join('\n')}\n    }`).join(',\n') + '\n};\n';
saida += `\n/* A cena do martelo: Tanus (TNQ_* em pet.h, 30x24), Tór caído (TCQ_*), Capitão Estrela (CPQ_*, 24x16) e o martelo\n` +
  `   (MTQ_*, 8x8) com a PAL_TOR, o portal (PTQ_*, 24x28) e a fala do Tór sentado */\n`;
saida += `static const Cor PAL_TANUS[] = { ${Object.entries(TANUS_CORES).map(([c, v]) => `{ '${c}', ${hex(v)} }`).join(', ')} };\n`;
saida += `static const Cor PAL_PORTAL[] = { ${Object.entries(PORTAL_CORES).map(([c, v]) => `{ '${c}', ${hex(v)} }`).join(', ')} };\n`;
for (const [id, , a, , , , , h] of ATORES_MT) saida += matriz_h(`${id}_Q`, a.quadros, h);
saida += `static const wchar_t MARTELO_FALA_TOR[] = ${wtexto(MARTELO_FALA_TOR)};\n`;
for (const [, nome, a] of ATORES_MT)
  json.push({ nome, cores: Object.fromEntries(Object.entries(a.cores).map(([c, v]) => [c, `#${hex(v).slice(2)}`])), sem: { MARTELO: a.quadros }, com: {} });
saida += `\nstatic const Bicho BICHOS[] = {\n${linhas_tabela.join(',\n')}\n};\n#define N_BICHOS NQ(BICHOS)\n`;
// índice de cada bicho em BICHOS[] pelo id daqui (o config.ini guarda o número: bicho novo só no fim)
saida += `enum { BICHO_ORIGINAL, ${BICHOS.map((b) => `BICHO_${b.id}`).join(', ')} };\n\n#endif\n`;
writeFileSync(`${raiz}src/bichos.h`, saida);
const i = process.argv.indexOf('--json');
if (i > 0) writeFileSync(process.argv[i + 1], JSON.stringify(json));
console.log(`src/bichos.h: ${BICHOS.length} bichos, ${(saida.length / 1024).toFixed(0)} KB`);
