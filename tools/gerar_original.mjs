// Gera src/original_anim.h: o Original abrindo o notebook, dormindo e dançando, com os roteiros (quadro, duração).
// Uso: node tools/gerar_original.mjs. Parte dos quadros do sprites.h; nada vem de arte de fora.
import { readFileSync, writeFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';

const raiz = fileURLToPath(new URL('..', import.meta.url));
const s = readFileSync(`${raiz}src/sprites.h`, 'utf8');
const primeiro = (nome) => [...s.match(new RegExp(`SPR_${nome}\\[\\]\\[SPR_H\\] = \\{([\\s\\S]*?)\\n    \\}`))[1].matchAll(/"([^"]+)"/g)].map((m) => m[1]);

const MARGEM = 12, TOPO = 5, W = 20 + 2 * MARGEM, H = 16 + TOPO; // a caixa do pet no meio, com folga pros lados e pra cima

const grade = (linhas) => {
  const g = new Map();
  linhas.forEach((l, y) => [...l].forEach((c, x) => { if (c !== '.') g.set(`${x},${y}`, c); }));
  return g;
};
const mover = (g, fx, fy) => new Map([...g].map(([k, c]) => {
  const [x, y] = k.split(',').map(Number);
  return [`${x + fx(x, y)},${y + fy(x, y)}`, c];
}));
const por = (g, linhas, x0, y0) => {
  const n = new Map(g);
  linhas.forEach((l, y) => [...l].forEach((c, x) => {
    if (c === ' ') n.delete(`${x0 + x},${y0 + y}`);
    else if (c !== '.') n.set(`${x0 + x},${y0 + y}`, c);
  }));
  return n;
};
const liso = (g) => new Map([...g].map(([k, c]) => [k, c === 'K' || c === 'L' ? 'O' : c]));

const EM_PE = grade(primeiro('PARADO')), SENTADO = grade(primeiro('SENTADO'));
const FONE = new Map([...grade(primeiro('PARADO_FONE'))].filter(([, c]) => c === 'P' || c === 'p'));

const OLHOS = { aberto: ['KK', 'KK'], fechado: ['OO', 'KK'], feliz: ['KK', 'OO'] };
const BOCAS = {
  normal: ['.KLLK.', 'LLKKLL', 'LLLLLL', '.LLLL.'],
  bocejo: ['.LLLL.', 'LLKKLL', 'LKKKKL', '.LKKL.'],
};
// dy: a linha dos olhos (6 em pé, 7 sentado); lado: quanto o rosto vira
function rosto(corpo, dy, { lado = 0, olhos = 'aberto', boca = 'normal' } = {}) {
  let g = liso(corpo);
  g = por(g, OLHOS[olhos], 6 + lado, dy);
  g = por(g, OLHOS[olhos], 12 + lado, dy);
  return por(g, BOCAS[boca], 7 + lado, dy + 3);
}
const de_fone = (g, dy = 0) => por(g, linhas_de(FONE), 0, dy);
function linhas_de(g) {
  return Array.from({ length: 16 }, (_, y) => Array.from({ length: 20 }, (_, x) => g.get(`${x},${y}`) ?? '.').join(''));
}

const quadros = []; // { nome, g }
const novo = (nome, g) => { quadros.push({ nome, g }); return quadros.length - 1; };

// ---------- notebook: pega atrás de si, põe no chão do lado direito, abre e digita ----------
const FECHADO = ['gggggggg', 'GGGGGGGG'];
const MEIO = ['........gg', '......ggG.', '....ggG...', 'ggggggggg.'];
const ABERTO = ['......gggg', '......gGGg', '.....gGGg.', '.....gGGg.', '....gGGg..', '....gGGg..', 'ggggggg...', 'ggggggggg.'];
const BRACO_ALTO = ['.DDD', 'DOOD', 'DOOD', 'DOD.'];
const DIGITA = [['DDDDD.', 'OOOOOD', 'DDDDD.'], ['DDDD..', 'OOOOD.', 'DDOOOD', '..DDD.']];

function trabalho(fone) {
  const base = (o) => { const g = rosto(SENTADO, 7, o); return fone ? de_fone(g, 1) : g; };
  const nome = (n) => `${n}${fone ? ' de fone' : ''}`;
  const q = [];
  q.push(novo(nome('sentou'), base()));
  q.push(novo(nome('olha pro lado'), base({ lado: 2 })));
  q.push(novo(nome('ergue o notebook'), por(por(base({ lado: 2, olhos: 'feliz' }), BRACO_ALTO, 18, 6), FECHADO, 17, 4)));
  q.push(novo(nome('baixa o notebook'), por(por(base({ lado: 2 }), DIGITA[0], 17, 10), FECHADO, 21, 9)));
  q.push(novo(nome('põe no chão'), por(por(base({ lado: 2, olhos: 'fechado' }), DIGITA[1], 17, 10), FECHADO, 20, 14)));
  q.push(novo(nome('abre a tampa'), por(por(base({ lado: 2 }), MEIO, 20, 12), DIGITA[0], 17, 10)));
  q.push(novo(nome('digita em cima'), por(por(base({ lado: 2 }), ABERTO, 20, 8), DIGITA[0], 17, 10)));
  q.push(novo(nome('digita embaixo'), por(por(base({ lado: 2 }), ABERTO, 20, 8), DIGITA[1], 17, 10)));
  q.push(novo(nome('digita piscando'), por(por(base({ lado: 2, olhos: 'fechado' }), ABERTO, 20, 8), DIGITA[0], 17, 10)));
  q.push(novo(nome('digita olhando pra você'), por(por(base({ olhos: 'feliz' }), ABERTO, 20, 8), DIGITA[1], 17, 10)));
  return q;
}

// ---------- sono: boceja, pesca e respira ----------
const encolhe = (g) => mover(g, () => 0, (x, y) => (y < 12 ? 1 : 0)); // a cabeça baixa uma linha por cima da barriga
function sono(fone) {
  const base = (o) => { const g = rosto(SENTADO, 7, o); return fone ? de_fone(g, 1) : g; };
  const nome = (n) => `${n}${fone ? ' de fone' : ''}`;
  const boceja = base({ olhos: 'fechado', boca: 'bocejo' });
  const cheio = base({ olhos: 'fechado' }), vazio = ordenado(cheio);
  return [novo(nome('sono'), base()), novo(nome('boceja'), boceja), novo(nome('dorme cheio'), cheio), novo(nome('dorme vazio'), vazio)];
}
// encolher sobrepõe linhas: as de baixo ficam, as de cima descem
function ordenado(g) {
  const desce = encolhe(new Map([...g].filter(([k]) => Number(k.split(',')[1]) < 12)));
  return new Map([...desce, ...[...g].filter(([k]) => Number(k.split(',')[1]) > 12)]);
}

// ---------- dança: ginga, braço pro alto, giro e pulinho; sempre de fone, como o OUVINDO ----------
const BRACO_E = ['DDD.', 'DOOD', 'DOOD', '.DOOD', '..DOO'], BRACO_D = BRACO_E.map((l) => [...l.padEnd(5, '.')].reverse().join(''));
function danca() {
  const pe = (o) => de_fone(rosto(EM_PE, 6, o));
  const pende = (g, d) => {
    const m = mover(g, (x, y) => (y < 5 ? 2 * d : y < 11 ? d : 0), () => 0);
    // o pé do outro lado sai do chão
    return new Map([...m].filter(([k]) => { const [x, y] = k.split(',').map(Number); return !(y === 15 && (d > 0 ? x < 10 : x >= 10)); }));
  };
  const ergue = (g, e, d) => {
    let n = g;
    if (e) n = por(n, BRACO_E, -3, 5);
    if (d) n = por(n, BRACO_D, 18, 5);
    return n;
  };
  const sobe = (g, n) => mover(g, () => 0, () => -n);
  const meio = novo('dança', pe({ olhos: 'feliz' }));
  const esq = novo('ginga pra esquerda', pende(pe({ lado: -1 }), -1)), dir = novo('ginga pra direita', pende(pe({ lado: 1 }), 1));
  const be = novo('braço esquerdo', ergue(pende(pe({ lado: -1, olhos: 'feliz' }), -1), 1, 0));
  const bd = novo('braço direito', ergue(pende(pe({ lado: 1, olhos: 'feliz' }), 1), 0, 1));
  const g1 = novo('gira: lado', pe({ lado: 2 })), g2 = novo('gira: costas', de_fone(liso(EM_PE))), g3 = novo('gira: outro lado', pe({ lado: -2 }));
  const pulo = novo('pula', sobe(ergue(pe({ olhos: 'feliz' }), 1, 1), 2));
  return { meio, esq, dir, be, bd, g1, g2, g3, pulo };
}

const t = [trabalho(0), trabalho(1)], z = [sono(0), sono(1)], d = danca();
const rep = (n, l) => Array.from({ length: n }, () => l).flat();

// roteiros: [quadro, décimos de segundo]; volta = de onde recomeça
const do_trabalho = (q) => {
  const ini = [[q[0], 3], [q[1], 4], [q[2], 6], [q[3], 2], [q[4], 3], [q[5], 3]];
  const tec = rep(6, [[q[6], 2], [q[7], 2]]);
  return { passos: [...ini, ...tec, [q[8], 2], [q[7], 2], ...tec, [q[8], 2], ...tec, [q[9], 8]], volta: ini.length };
};
const do_sono = (q) => ({ passos: [[q[0], 4], [q[1], 9], [q[2], 3], [q[0], 4], [q[2], 12], [q[3], 12]], volta: 4 });
const ginga = rep(2, [[d.esq, 2], [d.meio, 1], [d.dir, 2], [d.meio, 1]]);
const da_danca = {
  passos: [...ginga, [d.be, 3], [d.meio, 1], [d.bd, 3], [d.meio, 1], [d.be, 3], [d.meio, 1], [d.bd, 3],
    ...rep(2, [[d.g1, 1], [d.g2, 1], [d.g3, 1], [d.meio, 1]]), [d.pulo, 2], [d.meio, 1], [d.pulo, 2], [d.meio, 2]],
  volta: 0,
};

const letras = new Set('DOKLgGWPp');
const linhas_c = quadros.map(({ nome, g }) => {
  const m = Array.from({ length: H }, () => Array(W).fill('.'));
  for (const [k, c] of g) {
    const [x, y] = k.split(',').map(Number), X = x + MARGEM, Y = y + TOPO;
    if (!letras.has(c) || X < 0 || X >= W || Y < 0 || Y >= H) throw new Error(`${nome}: '${c}' em ${x},${y}`);
    m[Y][X] = c;
  }
  return `    { /* ${nome} */\n${m.map((l) => `        "${l.join('')}",`).join('\n')}\n    },`;
});
const roteiro = (nome, { passos, volta }) =>
  `static const PassoOrig ${nome}[] = {\n${passos.reduce((l, p, i) => l + (i % 12 ? ' ' : `${i ? '\n' : ''}    `) + `{ ${p[0]}, ${p[1]} },`, '')}\n};\n#define ${nome}_VOLTA ${volta}\n`;

// o quadro de um roteiro depois de tantos décimos de segundo
const FUNCAO = `static int roteiro_quadro(const PassoOrig *r, int n, int volta, unsigned long long dec) {
    unsigned ini = 0, laco = 0;
    for (int i = 0; i < n; i++) *(i < volta ? &ini : &laco) += r[i].decimos;
    if (dec >= ini) dec = ini + (dec - ini) % laco;
    for (int i = 0; i < n; i++) {
        if (dec < r[i].decimos) return r[i].quadro;
        dec -= r[i].decimos;
    }
    return r[n - 1].quadro;
}`;

writeFileSync(`${raiz}src/original_anim.h`, `/* Gerado por tools/gerar_original.mjs; não editar à mão. */
#ifndef ORIGINAL_ANIM_H
#define ORIGINAL_ANIM_H

#define ORIG_W ${W}
#define ORIG_H ${H}
#define ORIG_MARGEM ${MARGEM} /* colunas antes da caixa do pet */
#define ORIG_TOPO ${TOPO}

typedef struct { unsigned char quadro, decimos; } PassoOrig;

static const char *const SPR_ORIG[][ORIG_H] = {
${linhas_c.join('\n')}
};

${roteiro('ORIG_TRABALHO', do_trabalho(t[0]))}
${roteiro('ORIG_TRABALHO_FONE', do_trabalho(t[1]))}
${roteiro('ORIG_SONO', do_sono(z[0]))}
${roteiro('ORIG_SONO_FONE', do_sono(z[1]))}
${roteiro('ORIG_DANCA', da_danca)}
/* volta = de onde o roteiro recomeça */
${FUNCAO}

#endif
`);
console.log(`${quadros.length} quadros`);
