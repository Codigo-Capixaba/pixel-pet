// Luta do Dr. Domm: o Tór (quadros, paleta e falas). Não é bicho: não aparece no menu.
import { W, por } from '../bichos/comum.mjs';

// ---------- Tór, o outro ator da luta (não é bicho: não aparece no menu) ----------
// Paródia própria de deus nórdico de quadrinho, no estilo chibi dos bichos e no mesmo quadro de 20x16:
// capacete prateado com asinhas, cabelo e barba loiros, capa vermelha, armadura azul-escura com discos
// prateados e martelo de cabeça cinza e cabo marrom. Desenhado virado pra direita (o main espelha quando
// ele está à direita do Domm). Letras: D contorno, S/s/L prata, Y/y loiro, O/o pele, K/W olhos, A/a
// armadura, R/r capa, M/m martelo, B/b cabo; Z/z/W raios do martelo (nos efeitos da janela da luta).
export const TOR_CAB = [
  '.D................D.', 'DLD....DDDDDD....DLD', 'DLLD.DDSSSLLSDD.DLLD', '.DLLDSSSSSSLLSSDLLD.',
  '..DDsSSSSSSSSSSsDD..', '..DYDssssssssssDYD..', '.DYYDOOOOOOOOOODYYD.', '.DYYOOKKOOOOKKOOYYD.',
  '.DYYOOWKOOOOWKOOYYD.', '.DYYOOOOOooOOOOOYYD.',
];
export const TOR_BARBA = '.DYyYYOOOOOOOOYYyYD.';
// parado no ar, falando: boca aberta na barba, martelo pendurado na mão direita
export const TOR_FALA = [...TOR_CAB, TOR_BARBA, '.DRyDYYYYKKYYYYDyRD.', 'DRRDAAADSAASDAADOOD.', 'DRrDOAAAAAAAAAADDBD.',
  'DRrDDaaaDDaaaDDMMMMD', '.DD.DDDD..DDDDDmmmmD'];
// voando: capa esticada pra trás, pernas pra trás, o braço pra frente girando o martelo (dois quadros)
export const tor_voo = (capa) => [...TOR_CAB, TOR_BARBA, ...capa.map((c, i) =>
  (c.padEnd(6, '.').slice(0, 6) + ['DYYYYKKYYYYD', 'DAADSAASDAAO', 'DaAAAAAAAAD.', 'DaaaDDaaDD..', '.DDD..DD....'][i]).padEnd(W, '.'))];
export const TOR_VOO = por(tor_voo(['RD..', 'rRRD', 'RrRR', 'DrRD', '.DD.']), ['DDDD', 'MMMD', 'mmmD', 'BD..'], 16, 9);
export const TOR_VOO2 = por(tor_voo(['RD..', 'RRRD', 'rRrR', 'RRDD', 'DD..']), ['DB...', 'DMMMD', 'DMMMD', 'DmmmD'], 15, 12);
// martelo erguido: o braço sobe por fora do cabelo e a cabeça do martelo cobre a asinha; no segundo
// quadro o metal pisca com a carga
export const TOR_ERGUE_BASE = [...TOR_CAB, TOR_BARBA, '.DRyDYYYYKKYYYYDyDOD', 'DRRDAAADSAASDAADAAD.', 'DRrDOAAAAAAAAAAODD..',
  'DRrDDaaaDDaaaaDDRD..', '.DD.DDDD..DDDD.DD...'];
export const tor_ergue = (cabeca) => por(TOR_ERGUE_BASE, [...cabeca, '.DDBD.', '..DBD.', '..DOOD', '..DOOD', '...DAD', '...DAD'], 14, 0);
export const TOR_ERGUE = tor_ergue(['.DDDD.', 'DMMMLD', 'DMMMMD', 'DmmmmD']);
export const TOR_ERGUE2 = tor_ergue(['.DDDD.', 'DMzMLD', 'DzMMzD', 'DmmzmD']);
// avanço: o martelo vai na frente, na horizontal: cabeça nas colunas 16-19, linhas 9-13 (com o
// contorno), a face na coluna 19 (TOR_MARTELO_* em src/pet.h). Congelado é o mesmo corpo, de olhos
// arregalados e boca aberta, ainda segurando o martelo.
export const tor_avanco = (olhos, boca) => por([...TOR_CAB.slice(0, 7), ...olhos, TOR_CAB[9], TOR_BARBA,
  `RDRyDYYY${boca}YYDOOD....`, 'rRRDAADSAASDAAAD....', 'RrRDaAAAAAAAAD......', 'DrRDaaaDDaaaD.......', '.DD.DDDD.DDDD.......'],
['..DDDD', 'DBMMLD', 'BBMMMD', '..mmmD', '..DDDD'], 14, 9);
export const TOR_AVANCO = tor_avanco(['.DYYOOKKOOOOKKOOYYD.', '.DYYOOWKOOOOWKOOYYD.'], 'KK');
export const TOR_CONGELADO = tor_avanco(['.DYYOWKKOOOOWKKOYYD.', '.DYYOKKWOOOOKKWOYYD.'], 'oo');
// arremessado (o main gira de 90 em 90 graus): tonto, olhos em X, braços e pernas abertos
export const tor_arremessado = (b1, b2) => [...TOR_CAB.slice(0, 6), '.DYYDKOKOOOOKOKDYYD.', '.DYYOOKOOOOOOKOOYYD.',
  '.DYYOKOKOOOOKOKOYYD.', '.DYYOOOOOooOOOOOYYD.', TOR_BARBA, b1, b2, 'DRrDaAAAAAAAAAADrRD.', '.DRDaaaDDDDaaaDDRD..',
  '..DDDD......DDDD....'];
export const TOR_ARREMESSADO = por(tor_arremessado('DOD.DYYYKKYYYYD.DOD.', 'DODDAAADSAASDAADDODD'), ['DDD', 'DMD', 'DmD'], 17, 13);
export const TOR_ARREMESSADO2 = tor_arremessado('..DODYYYKKYYYYDOD...', '..DOAAADSAASDAAAOD..');
export const TOR = {
  // a ordem é a dos TQ_* em src/pet.h
  quadros: [TOR_VOO, TOR_VOO2, TOR_FALA, TOR_ERGUE, TOR_ERGUE2, TOR_AVANCO, TOR_CONGELADO, TOR_ARREMESSADO, TOR_ARREMESSADO2],
  cores: {
    D: 0x1B2030, S: 0xC5CDD6, s: 0x7F8A97, L: 0xF4F7FA, Y: 0xF2C94C, y: 0xB8862A, O: 0xF1C09A, o: 0xCF9470,
    K: 0x141821, W: 0xFFFFFF, A: 0x2C4785, a: 0x182850, R: 0xD3352B, r: 0x8A1C16, M: 0x8E959D, m: 0x5A6169,
    B: 0x7E4C22, b: 0x4C2D12, Z: 0x4DA6FF, z: 0xA8DCFF,
  },
};
// as duas falas da luta, nessa ordem (texto do Davi, não mudar); o balão quebra as linhas no main
export const LUTA_FALAS = {
  TOR: 'Eu juro que você vai implorar pelo inferno antes que eu te mande pra lá!',
  DOMM: 'O inferno responde a mim, pois eu sou Destino.',
};
