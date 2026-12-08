// Prueba local del Worker con SQLite real (node:sqlite) imitando la API de D1. Uso: node test.mjs
import { DatabaseSync } from 'node:sqlite';
import { readFileSync } from 'node:fs';
import assert from 'node:assert/strict';
import { submit, top } from './src/index.js';

const db = new DatabaseSync(':memory:');
db.exec(readFileSync(new URL('./schema.sql', import.meta.url), 'utf8'));
const stmt = (sql) => {
  const s = { args: [], bind(...a) { s.args = a; return s; },
    first() { return db.prepare(sql).get(...s.args) ?? null; },
    all() { return { results: db.prepare(sql).all(...s.args) }; },
    run() { db.prepare(sql).run(...s.args); return {}; } };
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
// Nombre con caracteres raros -> nombre neutro
now += 3_600_000;
await send({ ...b, name: 'x\t<script>', xp: 950, wxp: 90 });
let all = await board('all', a.uid);
console.log(all);
const lines = all.trim().split('\n');
assert.equal(lines[0], '#\t2\t2\t338');
assert.match(lines[1], /^1\tPlayer bbbb\t8\t950\t9\t0$/);
assert.match(lines[2], /^2\tZorro Veloz 42\t4\t338\t3\t1$/);
const wk = await board('week', a.uid);
console.log(wk);
assert.equal(wk.trim().split('\n')[1].split('\t')[1], 'Zorro Veloz 42');
// Semana nueva: la tabla semanal arranca vacía
now += 7 * DAY;
assert.equal((await board('week', a.uid)).trim(), '#\t0\t0\t0');
console.log('PASS');
