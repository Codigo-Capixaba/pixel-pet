// Relay de salas de pets (docs/rede.md). Burro de propósito: não interpreta, não guarda, não loga IP.
import { createServer } from 'node:http';
import { pathToFileURL } from 'node:url';
import { WebSocketServer } from 'ws';

export const MAX_PEERS = 4;
export const T_DADO = 0, T_ENTROU = 1, T_SAIU = 2, T_BEMVINDO = 3;
const CODIGO = /^[0-9a-f]{32}$/; // 128 bits em hex: a sala só é achada por quem recebeu o convite
const BUFFER_MAX = 64 * 1024;

export function criarRelay({
    porta = 8080,
    host = '127.0.0.1',
    tamMsg = 38, // 22 da mensagem + 16 do selo (docs/rede.md)
    msgPorSegundo = 60,
    maxSalas = 1000,
    maxConexoes = 2000,
    batidaMs = 30_000,
} = {}) {
    const salas = new Map(); // codigo -> [ws|null x MAX_PEERS]
    const http = createServer((_req, res) => res.writeHead(404).end());
    const wss = new WebSocketServer({ noServer: true, maxPayload: tamMsg });

    const recusar = (socket, status) => {
        socket.end(`HTTP/1.1 ${status}\r\nConnection: close\r\nContent-Length: 0\r\n\r\n`);
    };

    http.on('upgrade', (req, socket, head) => {
        socket.on('error', () => {});
        const url = new URL(req.url, 'http://relay');
        const codigo = url.searchParams.get('sala') ?? '';
        if (url.pathname !== '/' || !CODIGO.test(codigo)) return recusar(socket, '400 Bad Request');
        if (wss.clients.size >= maxConexoes) return recusar(socket, '503 Service Unavailable');
        const sala = salas.get(codigo);
        if (!sala && salas.size >= maxSalas) return recusar(socket, '503 Service Unavailable');
        if (sala && !sala.includes(null)) return recusar(socket, '409 Conflict');
        wss.handleUpgrade(req, socket, head, (ws) => entrar(ws, codigo));
    });

    function enviar(ws, bytes) {
        if (ws.readyState === ws.OPEN && ws.bufferedAmount < BUFFER_MAX) ws.send(bytes, { binary: true });
    }

    function entrar(ws, codigo) {
        let sala = salas.get(codigo);
        if (!sala) salas.set(codigo, (sala = new Array(MAX_PEERS).fill(null)));
        const slot = sala.indexOf(null);
        if (slot < 0) return ws.close(1013, 'sala cheia');
        sala[slot] = ws;
        ws.vivo = true;
        ws.fichas = msgPorSegundo;
        ws.ultimaFicha = Date.now();
        ws.on('error', () => {});
        ws.on('pong', () => { ws.vivo = true; });

        enviar(ws, Buffer.from([T_BEMVINDO, slot]));
        sala.forEach((p, i) => {
            if (!p || i === slot) return;
            enviar(ws, Buffer.from([T_ENTROU, i]));
            enviar(p, Buffer.from([T_ENTROU, slot]));
        });

        ws.on('message', (dado, binario) => {
            if (!binario) return ws.close(1003, 'só binário');
            if (dado.length !== tamMsg) return ws.close(1009, 'tamanho');
            const agora = Date.now();
            ws.fichas = Math.min(msgPorSegundo, ws.fichas + ((agora - ws.ultimaFicha) / 1000) * msgPorSegundo);
            ws.ultimaFicha = agora;
            if (ws.fichas < 1) return ws.close(1008, 'muitas mensagens');
            ws.fichas -= 1;
            const quadro = Buffer.concat([Buffer.from([T_DADO, slot]), dado]);
            sala.forEach((p, i) => { if (p && i !== slot) enviar(p, quadro); });
        });

        ws.on('close', () => {
            sala[slot] = null;
            sala.forEach((p) => { if (p) enviar(p, Buffer.from([T_SAIU, slot])); });
            if (sala.every((p) => !p)) salas.delete(codigo);
        });
    }

    // quem não responde ao ping some da sala
    const batida = setInterval(() => {
        for (const ws of wss.clients) {
            if (!ws.vivo) { ws.terminate(); continue; }
            ws.vivo = false;
            ws.ping();
        }
    }, batidaMs);
    batida.unref();

    return {
        iniciar: () => new Promise((ok) => http.listen(porta, host, () => ok(http.address().port))),
        parar: () => new Promise((ok) => {
            clearInterval(batida);
            for (const ws of wss.clients) ws.terminate();
            http.close(() => ok());
        }),
        salas: () => salas.size,
    };
}

if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href) {
    const relay = criarRelay({ porta: Number(process.env.PORT) || 8080, host: process.env.HOST || '127.0.0.1' });
    relay.iniciar().then((p) => console.log(`relay ouvindo na porta ${p}`));
}
