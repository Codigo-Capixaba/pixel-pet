// Finge ser o pet de um colega numa sala, pra testar o cliente sem duas máquinas.
// Uso: node pet-falso.mjs "<convite>" [bicho]
import { createHmac } from 'node:crypto';
import { WebSocket } from 'ws';

const convite = process.argv[2];
const bicho = Number(process.argv[3] ?? 1);
if (!convite) { console.error('uso: node pet-falso.mjs "<convite>" [bicho]'); process.exit(1); }

const url = new URL(convite);
const sala = url.searchParams.get('sala');
const segredo = Buffer.from(url.hash.slice(1), 'hex'); // o fragmento nunca vai pro relay
if (!/^[0-9a-f]{32}$/.test(sala ?? '') || segredo.length !== 16) { console.error('convite inválido'); process.exit(1); }
let meuSlot = -1;

const RA = { PARADO: 0, ANDANDO: 1, SENTADO: 2, DORMINDO: 3, ACENANDO: 5, PEGO: 8, NO_AR: 9 };

function mensagem(seq, acao, x, y, tipo = 0, vx = 0, vy = 0) {
    const b = Buffer.alloc(22);
    b[0] = 1; b[1] = tipo; b[2] = meuSlot; b.writeUInt32LE(seq, 4);
    b[8] = bicho; b[9] = acao;
    b.writeUInt16LE(Math.round(x), 10);
    b.writeUInt16LE(Math.round(y), 12);
    b.writeInt16LE(vx, 14);
    b.writeInt16LE(vy, 16);
    b.writeUInt32LE(Date.now() >>> 0, 18);
    const selo = createHmac('sha256', segredo).update(Buffer.concat([Buffer.from(sala, 'ascii'), b])).digest().subarray(0, 16);
    return Buffer.concat([b, selo]);
}

const ws = new WebSocket(convite.split('#')[0]);
ws.on('open', () => console.log('conectado'));
ws.on('message', (d) => {
    if (d[0] === 3) meuSlot = d[1];
    console.log('relay:', [...d.subarray(0, 2)].join(','));
});
ws.on('close', () => { console.log('fechou'); process.exit(0); });
ws.on('error', (e) => { console.error(e.message); process.exit(1); });

let seq = 0, t = 0;
setInterval(() => {
    if (ws.readyState !== ws.OPEN || meuSlot < 0) return;
    t += 1 / 15;
    const ciclo = t % 24;
    let acao = RA.PARADO, x = 50 * 100, y = 10000;
    if (ciclo < 8) { acao = RA.ANDANDO; x = (1000 + (ciclo / 8) * 8000); }
    else if (ciclo < 10) { acao = RA.ACENANDO; x = 9000; }
    else if (ciclo < 14) { acao = RA.PEGO; x = 9000 - ((ciclo - 10) / 4) * 4000; y = 10000 - Math.sin(((ciclo - 10) / 4) * Math.PI) * 5000; }
    else if (ciclo < 16) { acao = RA.NO_AR; x = 5000; y = 10000 - 2500 * (1 - (ciclo - 14) / 2); }
    else if (ciclo < 20) { acao = RA.SENTADO; x = 5000; }
    else { acao = RA.DORMINDO; x = 5000; }
    ws.send(mensagem(seq++, acao, x, y));
    // a cada 12 s o "colega" chuta a bola: ela faz um arco de 3 s e depois fica parada
    const c = t % 12;
    if (c < 3) { const u = c / 3; ws.send(mensagem(seq++, 0, 2000 + u * 6000, 9300 - 4 * u * (1 - u) * 4000, 1, 8, u < 0.5 ? -6 : 6)); }
    else if (c < 4) ws.send(mensagem(seq++, 0, 8000, 9300, 1, 0, 0));
}, 66);
console.log('boneco pronto; Ctrl+C pra sair');
