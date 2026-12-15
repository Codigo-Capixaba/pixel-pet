// Gera src/bichos.h: cada bicho é descrito uma vez e as poses saem das mesmas regras do original.
// Uso: node tools/gerar_bichos.mjs [--json saida.json]  (o json alimenta uma folha de conferência)
import { readFileSync, writeFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import { GORRO_LETRAS } from './bichos/basquete.mjs';
import { LUTA_FALAS, TOR } from './cenas/luta.mjs';
import { CAP, MARTELO, MARTELO_FALA_TOR, PORTAL, PORTAL_CORES, TANUS, TANUS_CORES, TANUS_EMPURRA1, TANUS_EMPURRA2, TORC, TORC_PRESO1, TORC_PRESO2 } from './cenas/martelo.mjs';
import { FEIXE_CORES, FEIXE_REF, GALHO_PONTA, GALHO_TRECHO, GRUT, IMPACTO, IMPACTO_CORES, ROQUE, TORM } from './cenas/wakanda.mjs';
import { H, W, por } from './bichos/comum.mjs';
import BICHOS from './bichos/index.mjs';

const raiz = fileURLToPath(new URL('..', import.meta.url));

const POSES = ['PARADO', 'ANDAR', 'SENTADO', 'DORMINDO', 'PEGO', 'CAINDO', 'POUSO', 'PULO',
  'ACENO', 'TRABALHANDO', 'ESCALANDO', 'CHUTANDO', 'OUVINDO', 'PEGANDO', 'LEVANTANDO', 'SAQUE', 'ARREMESSO', 'RAIO', 'LUTA', 'CAPA'];
const QUADROS = [2, 4, 1, 2, 2, 1, 1, 3, 3, 3, 2, 1, 2, 1, 1, 6, 9, 6, 3, 2];
// poses do vôlei: o original (sprites.h) também ganha, pelas mesmas regras
const NOVAS = ['PEGANDO', 'LEVANTANDO', 'SAQUE'];
// bicho sem desenho próprio dessas fica com { NULL, 0 }: sem ARREMESSO o main.c monta a cesta com as
// poses que ele já tem; RAIO, LUTA e CAPA (a da Chegada em Wakanda) são obrigatórios pra quem tem acao: 'raio'
const OPCIONAIS = ['ARREMESSO', 'RAIO', 'LUTA', 'CAPA'];
// ação enquanto você digita (ACAO_* em src/pet.h); a cesta é o padrão
const ACOES = { cesta: 'ACAO_CESTA', raio: 'ACAO_RAIO', arroto: 'ACAO_ARROTO' };
// efeitos extras por bicho (EF_* em src/pet.h)
const EFEITOS = { fumaca: 'EF_FUMACA', binario: 'EF_SONO_BINARIO', clique_bordao: 'EF_CLIQUE_BORDAO' };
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
    const g = sentar(b.frente ? { ...b, px: b.frente } : b);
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
    TRABALHANDO: trabalhar(b, notebook).map((g) => [g, 1, null]),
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
    com[p] = lista[p].map(([g, dy, cab]) => fone(b, g, dy, cab === null ? undefined : cab ?? b.cabeca_base).map((l) => l.join('')));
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
/* acao: ACAO_* (pet.h); pensando: balão do clique (NULL = "Cerebrando…"); bordoes: balões do raio/arroto;
   subida: SUBIDA_* (pet.h), escada de tábuas ou voo no evento das plataformas;
   ritmo: de cada 10 decisões, quantas são fazer alguma coisa (0 = o padrão do pet.c);
   cabeca: centro da cabeça menos o meio do sprite, em pixels do sprite (de lado, na ponta);
   efeitos: combinação de EF_* (pet.h) */
typedef struct {
    const wchar_t *nome; const Cor *paleta; int ncores; Pose pose[N_POSES], fone[N_POSES];
    int acao; const wchar_t *pensando; const wchar_t *const *bordoes; int nbordoes; int subida; int cabeca; int ritmo; int efeitos;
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
const efeitos_c = (b = {}) => (b.efeitos?.length ? b.efeitos.map((e) => {
  if (!EFEITOS[e]) throw new Error(`${b.nome}: efeito '${e}' não existe`);
  return EFEITOS[e];
}).join(' | ') : '0');
// o original (sprites.h) não tem as opcionais
linhas_tabela.push(`    { L"Original", PALETA, NQ(PALETA),\n      { ${POSES.map((p) => ref(orig(p), !OPCIONAIS.includes(p))).join(', ')} },\n      { ${POSES.map((p) => ref(orig_fone(p), !OPCIONAIS.includes(p))).join(', ')} },\n      ${extras()}, 0, 0, 0 }`);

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
  linhas_tabela.push(`    { L"${nome}", PAL_${b.id}, NQ(PAL_${b.id}),\n      { ${POSES.map((p) => ref(`B_${b.id}_${p}`, !!sem[p])).join(', ')} },\n      { ${POSES.map((p) => ref(p === 'OUVINDO' ? `B_${b.id}_OUVINDO` : `B_${b.id}_${p}_FONE`, !!sem[p])).join(', ')} },\n      ${extras(b)}, ${cabeca_dx(b)}, ${b.ritmo ?? 0}, ${efeitos_c(b)} }`);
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
