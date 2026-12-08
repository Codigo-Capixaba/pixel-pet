// Entra na sala SEM o segredo e manda mensagens de estado bem formadas, mas com selo errado.
// Se o pet mostrar um boneco por causa dele, a autenticação está quebrada.
// Uso: node intruso.mjs "<convite>"   (o fragmento #segredo é ignorado de propósito)
import { WebSocket } from 'ws';

const convite = process.argv[2];
if (!convite) { console.error('uso: node intruso.mjs "<convite>"'); process.exit(1); }
const ws = new WebSocket(convite.split('#')[0]);
let slot = -1, seq = 0;
ws.on('message', (d) => { if (d[0] === 3) slot = d[1]; });
ws.on('close', () => process.exit(0));
ws.on('error', (e) => { console.error(e.message); process.exit(1); });
setInterval(() => {
    if (ws.readyState !== ws.OPEN || slot < 0) return;
    const b = Buffer.alloc(38, 0);
    b[0] = 1; b[2] = slot; b.writeUInt32LE(seq++, 4); b[8] = 2; b[9] = 1;
    b.writeUInt16LE(5000, 10); b.writeUInt16LE(10000, 12);
    ws.send(b); // os 16 últimos bytes são zeros: selo inválido
}, 66);
console.log('intruso mandando mensagens sem selo válido; Ctrl+C pra sair');
