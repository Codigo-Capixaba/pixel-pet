// Helpers de desenho usados por mais de um bicho ou cena. Quadros de 20x16, uma letra por pixel.

export const W = 20, H = 16;

// ---------- poses desenhadas à mão (de lado e de costas) ----------

// passada de lado: perna de trás e da frente avançam alternadas
export function passada(corpo, linhas_perna, x_tras, x_frente) {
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

export const subir = (q, dy) => [...q.slice(-dy), ...Array(-dy).fill('.'.repeat(W))].slice(0, H);

// ginga: o corpo pende pro lado e um pé sai do chão
export function ginga(q, pes) {
  return [0, 1, 0, -1].map((dx) => q.map((l, y) => {
    if (y >= pes) {
      if (dx === 0 || y < H - 1) return l;
      return [...l].map((c, x) => ((dx > 0) === (x < W / 2) ? '.' : c)).join('');
    }
    return dx > 0 ? '.' + l.slice(0, -1) : dx < 0 ? l.slice(1) + '.' : l;
  }));
}

// de costas na parede: uma pata da frente alta, a outra baixa, trocando
export function escalada(q, xe, xd) {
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



// tira linhas (amassa) e completa com linhas vazias por cima
export const tirar_linhas = (q, ys) => [...Array(ys.length).fill('.'.repeat(W)), ...q.filter((_, y) => !ys.includes(y))];


// cola uma forma a partir da linha y0: '.' mantém o que estava embaixo
export const colar = (q, forma, y0 = 0) => q.map((l, y) => {
  const f = forma[y - y0];
  return f ? [...l].map((c, x) => (f[x] && f[x] !== '.' ? f[x] : c)).join('') : l;
});

export const espelhar = (forma) => forma.map((l) => [...l].reverse().join(''));

// ---------- Dr. Domm ----------
// Vilão caricato de máscara de metal e capa verde, personagem próprio. Capuz e capa: H verde, h verde
// escuro. Máscara: O metal, L brilho e rebites, M sombra; fendas dos olhos escuras (D) com os olhos
// dentro (K e W, pra piscar e arregalar como os outros) e grade na boca. Manoplas de metal, cinto b com
// fivela B. Energia do raio: Q miolo, E verde vivo, e brilho, q verde escuro (faísca apagando).
// De frente em quase tudo; voa em vez de escalar (de costas, capa aberta e propulsão verde nos pés).

// cola uma forma a partir de (x0, y0): '.' mantém o que estava embaixo
export const por = (q, forma, x0, y0) => q.map((l, y) => {
  const f = forma[y - y0];
  return f ? [...l].map((c, x) => (f[x - x0] && f[x - x0] !== '.' ? f[x - x0] : c)).join('') : l;
});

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

export const vazio = (w, h) => Array(h).fill('.'.repeat(w));

export const girar90 = (f) => [...f[0]].map((_, x) => f.map((l) => l[x]).reverse().join(''));   // 90° no sentido horário
