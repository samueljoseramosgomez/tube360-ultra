// Prueba local del Worker con SQLite real (node:sqlite) imitando la API de D1. Uso: node test.mjs
import { DatabaseSync } from 'node:sqlite';
import { readFileSync } from 'node:fs';
import assert from 'node:assert/strict';
import { submit, top } from './src/index.js';

const db = new DatabaseSync(':memory:');
db.exec(readFileSync(new URL('./schema.sql', import.meta.url), 'utf8'));
let reads = 0, writes = 0;  // filas devueltas por SELECT (aprox. de lo que cobra D1) y escrituras
const stmt = (sql) => {
  const s = { args: [], bind(...a) { s.args = a; return s; },
    first() { const r = db.prepare(sql).get(...s.args) ?? null; reads += r ? 1 : 0; return r; },
    all() { const r = db.prepare(sql).all(...s.args); reads += r.length; return { results: r }; },
    run() { writes++; db.prepare(sql).run(...s.args); return {}; } };
  return s;
};
const env = { DB: { prepare: stmt } };
const DAY = 86_400_000;
let now = Date.UTC(2026, 11, 7, 12);  // lunes
const week = Math.floor((Math.floor(now / DAY) + 3) / 7);
const form = (o) => { const f = new FormData(); for (const [k, v] of Object.entries(o)) f.set(k, String(v)); return { formData: async () => f }; };
const send = async (o) => (await submit(form(o), env, now)).text();
const board = async (b, uid) => (await top(new URL(`https://x/v1/top?b=${b}&uid=${uid}&n=10`), env, now)).text();

const a = { uid: 'aaaaaaaaaaaaaaaa', key: 'a'.repeat(32), name: 'Zorro Veloz 42', xp: 300, level: 4, streak: 3, week, wxp: 120 };
const b = { uid: 'bbbbbbbbbbbbbbbb', key: 'b'.repeat(32), name: 'Panda Feliz 10', xp: 900, level: 7, streak: 9, week, wxp: 40 };
assert.equal(await send(a), 'ok\t300\t120');
assert.equal(await send(b), 'ok\t900\t40');
// Otra consola no puede pisar la fila de A
assert.match(await send({ ...a, key: 'c'.repeat(32), xp: 99999 }), /^err\tbad_key/);
// Tope: 1 hora después no se puede saltar a 50 000
now += 3_600_000;
assert.equal(await send({ ...a, xp: 50000, wxp: 50000 }), 'ok\t338\t158');
// Nombre con caracteres raros -> se limpian; marco y título se guardan
now += 3_600_000;
await send({ ...b, name: 'x\t<script>', xp: 950, wxp: 90, frame: 3, title: 5 });
let all = await board('all', a.uid);
console.log(all);
const lines = all.trim().split('\n');
assert.equal(lines[0], '#\t2\t2\t338');
assert.match(lines[1], /^1\tx script\t8\t950\t9\t0\t3\t5$/);
assert.match(lines[2], /^2\tZorro Veloz 42\t4\t338\t3\t1\t0\t0$/);
// Nombre demasiado corto -> nombre neutro (la tabla en memoria tarda 5 min; se mira la fila propia)
now += 3_600_000;
await send({ ...b, name: '<>', xp: 960, wxp: 95, frame: 3, title: 5 });
assert.match((await board('all', b.uid)).split('\n')[1], /^1\tPlayer bbbb\t/);
const wk = await board('week', a.uid);
console.log(wk);
assert.equal(wk.trim().split('\n')[1].split('\t')[1], 'Zorro Veloz 42');
// Escrituras: un envío sin cambios (consola quieta en un menú) no escribe
now += 3_600_000;
let w0 = writes;
assert.equal(await send(a), 'ok\t338\t158');
assert.equal(writes, w0);
// Lecturas: 100 jugadores más; abrir la tabla 50 veces en 5 minutos recorre la base una sola vez
for (let i = 0; i < 100; i++) {
  const h = i.toString(16).padStart(4, '0');
  await send({ uid: 'c'.repeat(12) + h, key: 'c'.repeat(28) + h, name: 'Jugador ' + i, xp: 10 + i, level: 1, streak: 1, week, wxp: 10 + i });
}
now += 6 * 60_000;
reads = 0;
for (let i = 0; i < 50; i++) await board('all', a.uid);
console.log('lecturas para 50 aperturas con 102 jugadores:', reads);
assert.ok(reads <= 102 + 50, `demasiadas lecturas: ${reads}`);
all = (await board('all', a.uid)).trim().split('\n');
assert.equal(all[0], '#\t102\t2\t338');
// Mis puntos nuevos se ven al momento aunque la tabla en memoria tenga unos minutos
now += 3_600_000;
assert.equal(await send({ ...a, xp: 400, wxp: 220 }), 'ok\t400\t220');
all = (await board('all', a.uid)).trim().split('\n');
assert.equal(all[0], '#\t102\t2\t400');
assert.match(all[2], /^2\tZorro Veloz 42\t5\t400\t3\t1\t0\t0$/);
// Un jugador nuevo cuenta en el total aunque la tabla en memoria todavía no lo tenga
const d = { uid: 'dddddddddddddddd', key: 'd'.repeat(32), name: 'Nuevo Jugador', xp: 5000, level: 1, streak: 1, week, wxp: 100 };
await send(d);
all = (await board('all', d.uid)).trim().split('\n');
assert.equal(all[0], '#\t103\t1\t5000');
assert.match(all[1], /^1\tNuevo Jugador\t\d+\t5000\t1\t1\t0\t0$/);
assert.equal(all.length, 11);
// Semana nueva: la tabla semanal arranca vacía
now += 7 * DAY;
assert.equal((await board('week', a.uid)).trim(), '#\t0\t0\t0');
console.log('PASS');
