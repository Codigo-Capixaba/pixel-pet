import test from 'node:test';
import assert from 'node:assert/strict';
import { WebSocket } from 'ws';
import { criarRelay, T_DADO, T_ENTROU, T_SAIU, T_BEMVINDO } from './relay.mjs';

const SALA = 'a'.repeat(32);
const OUTRA = 'b'.repeat(32);
const TAM = 38;
const msg = (n = 1) => Buffer.alloc(TAM, n);

async function subir(opcoes) {
    const relay = criarRelay({ porta: 0, ...opcoes });
    const porta = await relay.iniciar();
    return { relay, url: (sala = SALA) => `ws://127.0.0.1:${porta}/?sala=${sala}` };
}

// guarda tudo que chega desde o primeiro instante, pra nenhum teste perder mensagem por corrida
function conectar(url) {
    return new Promise((ok, falha) => {
        const ws = new WebSocket(url);
        ws.recebidas = [];
        ws.on('message', (d) => ws.recebidas.push(Buffer.from(d)));
        ws.on('open', () => ok(ws));
        ws.on('error', falha);
    });
}

const esperar = async (cond, ms = 1000) => {
    const fim = Date.now() + ms;
    while (!cond()) {
        if (Date.now() > fim) throw new Error('timeout');
        await new Promise((r) => setTimeout(r, 5));
    }
};
const fechou = (ws) => new Promise((ok) => (ws.readyState === ws.CLOSED ? ok(null) : ws.on('close', (c) => ok(c))));
const recusada = (url) => new Promise((ok) => {
    const ws = new WebSocket(url);
    ws.on('unexpected-response', (_q, r) => ok(r.statusCode));
    ws.on('error', () => {});
});

test('repassa pros outros da sala, sem eco, com o slot de quem mandou', async () => {
    const { relay, url } = await subir();
    const a = await conectar(url());
    const b = await conectar(url());
    await esperar(() => a.recebidas.length >= 2 && b.recebidas.length >= 2);
    assert.deepEqual([...a.recebidas[0]], [T_BEMVINDO, 0]);
    assert.deepEqual([...b.recebidas[0]], [T_BEMVINDO, 1]);
    a.send(msg(7));
    await esperar(() => b.recebidas.length === 3);
    assert.deepEqual([...b.recebidas[2]], [T_DADO, 0, ...msg(7)]);
    await new Promise((r) => setTimeout(r, 50));
    assert.equal(a.recebidas.length, 2); // só bem-vindo e entrou do b
    a.close(); b.close();
    await relay.parar();
});

test('avisa quando alguém entra e quando sai', async () => {
    const { relay, url } = await subir();
    const a = await conectar(url());
    const b = await conectar(url());
    await esperar(() => a.recebidas.some((m) => m[0] === T_ENTROU));
    assert.deepEqual([...a.recebidas.find((m) => m[0] === T_ENTROU)], [T_ENTROU, 1]);
    b.close();
    await esperar(() => a.recebidas.some((m) => m[0] === T_SAIU));
    assert.deepEqual([...a.recebidas.find((m) => m[0] === T_SAIU)], [T_SAIU, 1]);
    a.close();
    await relay.parar();
});

test('salas são isoladas e a vazia some', async () => {
    const { relay, url } = await subir();
    const a = await conectar(url(SALA));
    const b = await conectar(url(OUTRA));
    a.send(msg());
    await new Promise((r) => setTimeout(r, 50));
    assert.equal(b.recebidas.length, 1); // só o bem-vindo
    assert.equal(relay.salas(), 2);
    a.close(); b.close();
    await esperar(() => relay.salas() === 0);
    await relay.parar();
});

test('código de sala inválido ou ausente é recusado', async () => {
    const { relay, url } = await subir();
    assert.equal(await recusada(url('curto')), 400);
    assert.equal(await recusada(url('G'.repeat(32))), 400);
    assert.equal(await recusada(url('')), 400);
    await relay.parar();
});

test('o quinto peer é recusado', async () => {
    const { relay, url } = await subir();
    const peers = [];
    for (let i = 0; i < 4; i++) peers.push(await conectar(url()));
    assert.equal(await recusada(url()), 409);
    peers.forEach((p) => p.close());
    await relay.parar();
});

test('tamanho errado e texto fecham a conexão', async () => {
    const { relay, url } = await subir();
    const a = await conectar(url());
    a.send(Buffer.alloc(TAM + 1));
    assert.equal(await fechou(a), 1009);
    const b = await conectar(url());
    b.send('oi');
    assert.equal(await fechou(b), 1003);
    await relay.parar();
});

test('flood fecha a conexão e quem mandou direito continua', async () => {
    const { relay, url } = await subir({ msgPorSegundo: 10 });
    const a = await conectar(url());
    const b = await conectar(url());
    for (let i = 0; i < 100; i++) a.send(msg());
    assert.equal(await fechou(a), 1008);
    assert.equal(b.readyState, b.OPEN);
    b.close();
    await relay.parar();
});
