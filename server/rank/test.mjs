// Prueba local del Worker con SQLite real (node:sqlite) imitando la API de D1. Uso: node test.mjs
import { DatabaseSync } from 'node:sqlite';
import { readFileSync } from 'node:fs';
import assert from 'node:assert/strict';
import { submit, top, refer } from './src/index.js';

const db = new DatabaseSync(':memory:');
db.exec(readFileSync(new URL('./schema.sql', import.meta.url), 'utf8'));
let reads = 0, writes = 0;  // filas devueltas por SELECT (aprox. de lo que cobra D1) y escrituras
const stmt = (sql) => {
  const s = { args: [], bind(...a) { s.args = a; return s; },
    first() { const r = db.prepare(sql).get(...s.args) ?? null; reads += r ? 1 : 0; return r; },
    all() { const r = db.prepare(sql).all(...s.args); reads += r.length; return { results: r }; },
    run() { writes++; const r = db.prepare(sql).run(...s.args); return { meta: { changes: Number(r.changes) } }; } };
  return s;
};
const env = { DB: { prepare: stmt } };
const DAY = 86_400_000, HOUR = 3_600_000;
let now = Date.UTC(2026, 11, 7, 12);  // lunes
const week = Math.floor((Math.floor(now / DAY) + 3) / 7);
const form = (o) => { const f = new FormData(); for (const [k, v] of Object.entries(o)) f.set(k, String(v)); return { formData: async () => f }; };
// send: "ok\txp\twxp" (los campos de invitaciones se miran con sendFull)
const sendFull = async (o) => (await submit(form(o), env, now)).text();
const send = async (o) => (await sendFull(o)).split('\t').slice(0, 3).join('\t');
const invite = async (o, code) => (await refer(form({ uid: o.uid, key: o.key, code }), env, now)).text();
const board = async (b, uid) => (await top(new URL(`https://x/v1/top?b=${b}&uid=${uid}&n=10`), env, now)).text();
const rows = async (b, uid) => (await board(b, uid)).trim().split('\n');

const a = { uid: 'aaaaaaaaaaaaaaaa', key: 'a'.repeat(32), name: 'Zorro Veloz 42', xp: 300, level: 4, streak: 3, week, wxp: 120 };
const b = { uid: 'bbbbbbbbbbbbbbbb', key: 'b'.repeat(32), name: 'Panda Feliz 10', xp: 900, level: 7, streak: 9, week, wxp: 40 };
// Al entrar, la EXP que la consola ya tenía no cuenta: todos empiezan el ranking en 0
assert.equal(await send(a), 'ok\t300\t0');
assert.equal(await send(b), 'ok\t900\t0');
// Todos aparecen desde el principio, también con 0 puntos
assert.equal((await board('all', a.uid)).trim(), '#\t2\t1\t0\n1\tZorro Veloz 42\t4\t0\t3\t1\t0\t0\n2\tPanda Feliz 10\t8\t0\t9\t0\t0\t0');
// Otra consola no puede pisar la fila de A
assert.match(await send({ ...a, key: 'c'.repeat(32), xp: 99999 }), /^err\tbad_key/);
// Tope: 1 hora después solo puede ganar lo de 1 hora (900/24 -> 38)
now += HOUR;
assert.equal(await send({ ...a, xp: 50000, wxp: 50000 }), 'ok\t338\t38');
// Nombre con caracteres raros -> se limpian; marco y título se guardan
now += HOUR;
assert.equal(await send({ ...b, name: 'x\t<script>', xp: 950, wxp: 90, frame: 3, title: 5 }), 'ok\t950\t50');
let all = await rows('all', a.uid);
console.log(all.join('\n'));
assert.equal(all[0], '#\t2\t2\t38');
assert.match(all[1], /^1\tx script\t\d+\t50\t9\t0\t3\t5$/);
assert.match(all[2], /^2\tZorro Veloz 42\t4\t38\t3\t1\t0\t0$/);
// Nombre demasiado corto -> nombre neutro (la tabla en memoria tarda 5 min; se mira la fila propia)
now += HOUR;
assert.equal(await send({ ...b, name: '<>', xp: 960, wxp: 95, frame: 3, title: 5 }), 'ok\t960\t60');
assert.match((await rows('all', b.uid))[1], /^1\tPlayer bbbb\t\d+\t60\t/);
assert.equal((await rows('week', a.uid))[0], '#\t2\t2\t38');
// Escrituras: un envío sin cambios (consola quieta en un menú) no escribe
now += HOUR;
const w0 = writes;
assert.equal(await send(a), 'ok\t338\t38');
assert.equal(writes, w0);
// Lecturas: 100 jugadores más que ganan 5 EXP; abrir la tabla 50 veces en 5 minutos recorre la base una sola vez
const others = Array.from({ length: 100 }, (_, i) => {
  const h = i.toString(16).padStart(4, '0');
  return { uid: 'c'.repeat(12) + h, key: 'c'.repeat(28) + h, name: 'Jugador ' + i, xp: 10 + i, level: 1, streak: 1, week, wxp: 0 };
});
for (const o of others) await send(o);
now += 60_000;
for (const o of others) await send({ ...o, xp: o.xp + 5, wxp: 5 });
now += 6 * 60_000;
reads = 0;
for (let i = 0; i < 50; i++) await board('all', a.uid);
console.log('lecturas para 50 aperturas con 102 jugadores:', reads);
assert.ok(reads <= 102 + 50, `demasiadas lecturas: ${reads}`);
assert.equal((await rows('all', a.uid))[0], '#\t102\t2\t38');
// Mis puntos nuevos se ven al momento aunque la tabla en memoria tenga unos minutos
now += HOUR;
assert.equal(await send({ ...a, xp: 400, wxp: 220 }), 'ok\t400\t100');
all = await rows('all', a.uid);
assert.equal(all[0], '#\t102\t1\t100');
assert.match(all[1], /^1\tZorro Veloz 42\t\d+\t100\t3\t1\t0\t0$/);
// Un jugador nuevo con mucha EXP entra con 0 y cuenta en cuanto gana algo
const d = { uid: 'dddddddddddddddd', key: 'd'.repeat(32), name: 'Nuevo Jugador', xp: 5000, level: 1, streak: 1, week, wxp: 100 };
assert.equal(await send(d), 'ok\t5000\t0');
assert.equal((await rows('all', d.uid))[0], '#\t103\t103\t0');  // ya aparece, al final, con 0
now += HOUR;
await send({ ...d, xp: 5030, wxp: 130 });
all = await rows('all', d.uid);
assert.equal(all[0], '#\t103\t3\t30');
assert.match(all[3], /^3\tNuevo Jugador\t\d+\t30\t1\t1\t0\t0$/);
// Invitaciones
const codeA = 'AAAAAAAAAAAAAAAA'.length && (() => { const A = '23456789ABCDEFGHJKLMNPQRSTUVWXYZ'; let v = BigInt('0xaaaaaaaaaa'), s = ''; for (let i = 0; i < 8; i++) { s = A[Number(v & 31n)] + s; v >>= 5n; } return s; })();
console.log('código de A:', codeA);
const e = { uid: 'eeeeeeeeeeeeeeee', key: 'e'.repeat(32), name: 'Amiga Nueva', xp: 50, level: 1, streak: 1, week, wxp: 0 };
assert.equal(await invite(e, codeA), 'err\tnot_ready');               // primero tiene que entrar al ranking
await send(e);
assert.equal(await invite({ ...e, key: 'f'.repeat(32) }, codeA), 'err\tbad_key');
assert.equal(await invite(e, 'XYZ'), 'err\tbad_code');
assert.equal(await invite(e, 'OOOOOOOO'), 'err\tbad_code');           // O no existe en el alfabeto
assert.equal(await invite(e, '22222222'), 'err\tnot_found');
const codeE = (await sendFull(e), (() => { const A = '23456789ABCDEFGHJKLMNPQRSTUVWXYZ'; let v = BigInt('0xeeeeeeeeee'), s = ''; for (let i = 0; i < 8; i++) { s = A[Number(v & 31n)] + s; v >>= 5n; } return s; })());
assert.equal(await invite(e, codeE), 'err\tself');
const aBefore = db.prepare('SELECT xp, bonus, refs FROM players WHERE uid = ?').get(a.uid);
assert.equal(await invite(e, codeA.toLowerCase().slice(0, 4) + '-' + codeA.slice(4)), 'ok\t100\tZorro Veloz 42');
assert.equal(await invite(e, codeA), 'err\talready');
const aAfter = db.prepare('SELECT xp, bonus, refs FROM players WHERE uid = ?').get(a.uid);
assert.deepEqual([aAfter.xp - aBefore.xp, aAfter.bonus, aAfter.refs], [150, 150, 1]);
// Las consolas ven el regalo en el siguiente envío: total de regalo, amigos invitados y si ya fue invitado
now += HOUR;
assert.equal((await sendFull({ ...e, xp: 160 })).split('\t').slice(3).join(','), '100,0,1');
assert.equal((await sendFull({ ...a, xp: 400 })).split('\t').slice(3).join(','), '150,1,0');
// El regalo cuenta en el ranking: E ganó 10 jugando + 100 de regalo
assert.match((await rows('all', e.uid))[0], /^#\t\d+\t\d+\t110$/);
// De ida y vuelta no: A no puede usar el código de E
const aRow = db.prepare('SELECT ref_by FROM players WHERE uid = ?').get(a.uid); assert.equal(aRow.ref_by, null);
assert.equal(await invite(a, codeE), 'err\tloop');
// Solo en los primeros 14 días
const g = { uid: '9999999999999999', key: '9'.repeat(32), name: 'Tardío', xp: 0, level: 1, streak: 1, week, wxp: 0 };
await send(g); now += 15 * DAY;
assert.equal(await invite(g, codeA), 'err\ttoo_old');
// Semana nueva: la tabla semanal arranca vacía
now += 7 * DAY;
assert.equal((await board('week', a.uid)).trim(), '#\t0\t0\t0');
console.log('PASS');
