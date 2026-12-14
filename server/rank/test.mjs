// Prueba local del Worker con SQLite real (node:sqlite) imitando la API de D1. Uso: node test.mjs
import { DatabaseSync } from 'node:sqlite';
import { readFileSync } from 'node:fs';
import assert from 'node:assert/strict';
import { submit, top, refer, heart, link, join, report } from './src/index.js';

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
const boardFull = async (b, uid) => (await top(new URL(`https://x/v1/top?b=${b}&uid=${uid}&n=10`), env, now)).text();
// Las pruebas de antes miran los 8 campos de cada fila; el perfil (5.5.1) va después y se prueba aparte.
const board = async (b, uid) => (await boardFull(b, uid)).split('\n').map((l) => l.startsWith('#') ? l : l.split('\t').slice(0, 8).join('\t')).join('\n');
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
assert.equal((await sendFull({ ...e, xp: 160 })).split('\t').slice(3, 6).join(','), '100,0,1');
assert.equal((await sendFull({ ...a, xp: 400 })).split('\t').slice(3, 6).join(','), '150,1,0');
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
// Ligas: 8 jugadores nuevos en la misma semana entran en un grupo de Bronce
now += 7 * DAY;
const lw = Math.floor((Math.floor(now / DAY) + 3) / 7);
const lp = Array.from({ length: 8 }, (_, i) => ({ uid: 'f0f0f0f0f0f0f0' + i.toString(16).padStart(2, '0'), key: 'f'.repeat(30) + i.toString(16).padStart(2, '0'),
  name: 'Liga ' + i, xp: 1000, level: 5, streak: 1, week: lw, wxp: 0 }));
for (const o of lp) await send(o);
let lb = await rows('league', lp[0].uid);
console.log(lb.join('\n'));
assert.equal(lb[0], '#\t8\t1\t0\t0\t2\t2\t0');
now += 2 * HOUR;
for (const [i, o] of lp.entries()) await send({ ...o, xp: 1000 + i * 10, wxp: i * 10 });  // el 7 gana más
lb = await rows('league', lp[0].uid);
assert.match(lb[1], /^1\tLiga 7\t/);
assert.equal(lb[0], '#\t8\t8\t0\t0\t2\t2\t0');
// Semana siguiente: los 2 primeros suben a Plata, los demás siguen en Bronce (no se baja de Bronce)
now += 7 * DAY;
const lw2 = lw + 1;
for (const [i, o] of lp.entries()) await send({ ...o, xp: 1000 + i * 10, week: lw2, wxp: 0 });
const lg = (u) => db.prepare('SELECT league, lres FROM players WHERE uid = ?').get(u);
assert.deepEqual([lg(lp[7].uid).league, lg(lp[6].uid).league, lg(lp[5].uid).league], [1, 1, 0]);
assert.equal(lg(lp[7].uid).lres, 1);
assert.match((await rows('league', lp[7].uid))[0], /^#\t2\t[12]\t0\t1\t1\t0\t1$/);  // empate a 0: por orden de llegada
assert.equal((await rows('league', lp[0].uid))[0], '#\t6\t1\t0\t0\t1\t1\t0');
// En Plata, el último del grupo de 4 baja la semana siguiente
const extra = lp.slice(0, 2).map((o, i) => ({ ...o, uid: 'abababababab00' + i.toString(16).padStart(2, '0'), key: 'ab'.repeat(15) + i.toString(16).padStart(2, '0') }));
db.prepare('UPDATE players SET league = 1 WHERE uid IN (?, ?)').run(lp[5].uid, lp[4].uid);  // dos más en Plata (como si hubieran subido)
db.prepare('UPDATE players SET grp = (SELECT grp FROM players WHERE uid = ?) WHERE uid IN (?, ?)').run(lp[7].uid, lp[5].uid, lp[4].uid);
now += 2 * HOUR;
await send({ ...lp[7], xp: 1200, week: lw2, wxp: 100 }); await send({ ...lp[6], xp: 1150, week: lw2, wxp: 50 });
await send({ ...lp[5], xp: 1080, week: lw2, wxp: 30 });
now += 7 * DAY;
for (const o of [lp[7], lp[6], lp[5], lp[4]]) await send({ ...o, xp: 1300, week: lw2 + 1, wxp: 0 });
assert.deepEqual([lg(lp[7].uid).league, lg(lp[6].uid).league, lg(lp[5].uid).league, lg(lp[4].uid).league], [2, 1, 1, 0]);
assert.equal(lg(lp[4].uid).lres, -1);
void extra;
console.log('PASS');

// ---- 5.5.1: perfiles y corazones ----
{
  const h1 = { uid: '1111111111111111', key: '1'.repeat(32), name: 'Corazon Uno', xp: 2000, level: 9, streak: 2, week, wxp: 0, videos: 50, minutes: 300, best: 8, ach: 5, act: 3, ach2: 6 };
  const h2 = { uid: '2222222222222222', key: '2'.repeat(32), name: 'Corazon Dos', xp: 10, level: 1, streak: 1, week, wxp: 0 };
  now += DAY;
  await sendFull(h1); await sendFull(h2);
  const idOf = (u) => db.prepare('SELECT rowid AS id FROM players WHERE uid = ?').get(u).id;
  const id1 = idOf(h1.uid), id2 = idOf(h2.uid);
  // El perfil viaja al final de cada fila
  const line = (await boardFull('week', h1.uid)).trim().split('\n').find((l) => l.includes('Corazon Uno')).split('\t');
  assert.deepEqual(line.slice(8), [String(id1), '0', '50', '300', '8', '5', '3', '6']);
  const give = async (who, to) => (await heart(form({ uid: who.uid, key: who.key, to }), env, now)).text();
  assert.equal(await give(h1, id1), 'err\tself');
  assert.equal(await give(h2, id1), 'err\tlevel');           // nivel bajo: no puede dar
  assert.equal(await give({ ...h1, key: '9'.repeat(32) }, id2), 'err\tbad_key');
  assert.equal(await give(h1, id2), 'ok\t1');
  assert.equal(await give(h1, id2), 'err\talready');         // uno por día
  // Diez corazones: +100 EXP en su fila y en la respuesta del envío
  db.prepare('UPDATE players SET hearts = 9 WHERE rowid = ?').run(id2);
  now += DAY;
  const before = db.prepare('SELECT xp, wxp FROM players WHERE rowid = ?').get(id2);
  assert.equal(await give(h1, id2), 'ok\t10');
  const after = db.prepare('SELECT xp, wxp, hbonus FROM players WHERE rowid = ?').get(id2);
  assert.equal(after.xp - before.xp, 100); assert.equal(after.hbonus, 100);
  const giveDay = Math.floor(now / DAY);
  now += HOUR;
  const r2 = (await sendFull({ ...h2, xp: 10 })).split('\t');
  assert.equal(r2[6], '10'); assert.equal(r2[7], '100');
  // Los corazones de días viejos se borran
  assert.equal(db.prepare('SELECT COUNT(*) AS n FROM hearts WHERE day < ?').get(giveDay - 1).n, 0);
  console.log('corazones: ok');
}

// ---- 5.6: Xbox vinculadas ----
{
  now += DAY;
  const x1 = { uid: '3333333333333333', key: '3'.repeat(32), name: 'Vinculo Uno', xp: 500, level: 5, streak: 2, week, wxp: 0 };
  const x2 = { uid: '4444444444444444', key: '4'.repeat(32), name: 'Consola Nueva', xp: 300, level: 4, streak: 1, week, wxp: 0 };
  await sendFull(x1); await sendFull(x2);
  const count = () => db.prepare('SELECT COUNT(*) AS n FROM players').get().n;
  const before = count();
  // Sin pv, la respuesta no cambia (consolas no vinculadas: nada de progreso)
  assert.equal((await sendFull({ ...x1, xp: 500 })).split('\t').length, 8);
  const P1 = 'xp=500\nstreak=2\nach=5';
  assert.equal(await (await link(form({ uid: x1.uid, key: x1.key, prog: 'uid=x\nxp=1' }), env, now)).text(), 'err\tbad_prog');
  const lk = (await (await link(form({ uid: x1.uid, key: x1.key, prog: P1 }), env, now)).text()).split('\t');
  assert.equal(lk[0], 'ok'); assert.match(lk[1], /^[2-9A-HJ-NP-Z]{8}$/); assert.equal(lk[2], '1'); assert.equal(lk[3], '600');
  // Código equivocado o caducado
  assert.equal(await (await join(form({ code: 'ZZZZZZZZ', uid: x2.uid, key: x2.key }), env, now)).text(), 'err\tnot_found');
  assert.equal(await (await join(form({ code: lk[1], uid: x2.uid, key: x2.key }), env, now + 11 * 60_000)).text(), 'err\tnot_found');
  // La Xbox nueva recibe id, clave y progreso; su fila vieja se borra y el código no sirve dos veces
  const j = await (await join(form({ code: lk[1], uid: x2.uid, key: x2.key }), env, now)).text();
  assert.equal(j, `ok\t${x1.uid}\t${x1.key}\t1\tVinculo Uno\n${P1}`);
  assert.equal(count(), before - 1);
  assert.equal(await (await join(form({ code: lk[1], uid: x2.uid, key: x2.key }), env, now)).text(), 'err\tnot_found');
  // Sincronizar: al día -> guarda y sube la versión; atrasada -> recibe el progreso del servidor
  now += HOUR;
  const P2 = 'xp=520\nstreak=2\nach=7';
  assert.equal((await sendFull({ ...x1, xp: 520, pv: 1, prog: P2 })).split('\t')[8], '2');
  now += HOUR;
  const late = await sendFull({ ...x1, xp: 510, pv: 1, prog: 'xp=510' });
  assert.equal(late.split('\n')[0].split('\t')[8], '2'); assert.equal(late.split('\n').slice(1).join('\n'), P2);
  now += HOUR;
  assert.equal(await sendFull({ ...x1, xp: 520, pv: 2 }).then((r) => r.split('\t')[8]), '2');  // sin cambios: nada que escribir
  const stored = () => db.prepare('SELECT prog FROM players WHERE uid = ?').get(x1.uid).prog;
  // Trampa: progreso editado. El servidor lo corrige: EXP hasta lo que acepta el ranking, sin regalos que no dio, sin
  // logros de nivel 50 ni de amigos, racha limitada.
  now += HOUR;
  await sendFull({ ...x1, xp: 99999, pv: 2, prog: 'xp=99999\nweek_xp=99999\nstreak=400\nbest=400\nbonus=5000\ninvited=9\nhearts=50\nreferred=1\nreferrer=Nadie\nach=' + ((1 << 12) | (1 << 15) | (1 << 16) | 1) + '\nach2=' + ((1 << 4) | (1 << 11) | 1) + '\nvideos=7' });
  const cheat = Object.fromEntries(stored().split('\n').map((l) => l.split('=')));
  const accepted = db.prepare('SELECT xp FROM players WHERE uid = ?').get(x1.uid).xp;
  assert.ok(Number(cheat.xp) <= accepted + 40 && Number(cheat.xp) < 1000, cheat.xp);
  assert.ok(Number(cheat.week_xp) <= Number(cheat.xp));
  assert.ok(Number(cheat.streak) <= 10 && Number(cheat.best) <= 10);
  assert.equal(cheat.bonus, '0'); assert.equal(cheat.invited, '0'); assert.equal(cheat.hearts, '0');
  assert.equal(cheat.referred, '0'); assert.equal(cheat.referrer, '');
  assert.equal(cheat.ach, '1'); assert.equal(cheat.ach2, '1'); assert.equal(cheat.videos, '7');  // lo que no se puede comprobar se queda
  // Máximo 3 Xbox nuevas en 30 días (la de antes ya cuenta 1)
  const newLink = async (t = now) => (await (await link(form({ uid: x1.uid, key: x1.key, prog: 'xp=500' }), env, t)).text()).split('\t')[1];
  const ipReq = (o, ip) => { const r = form(o); r.headers = new Headers({ 'cf-connecting-ip': ip }); return r; };
  for (let i = 0; i < 2; i++) assert.match(await (await join(ipReq({ code: await newLink() }, '10.0.0.' + i), env, now)).text(), /^ok\t/);
  const c4 = await newLink();
  assert.equal(await (await join(ipReq({ code: c4 }, '10.0.0.9'), env, now)).text(), 'err\tfull');
  assert.match(await (await join(ipReq({ code: c4 }, '10.0.0.9'), env, now + 31 * DAY)).text(), /^err\tnot_found/);  // caducó el código...
  assert.match(await (await join(ipReq({ code: await newLink(now + 31 * DAY) }, '10.0.0.9'), env, now + 31 * DAY)).text(), /^ok\t/);  // ...pero ya hay sitio
  // Probar códigos a lo bruto: tras 10 fallos en una hora desde la misma IP, no deja ni con el bueno
  for (let i = 0; i < 10; i++) assert.equal(await (await join(ipReq({ code: 'ZZZZZZZ' + 'ABCDEFGHJK'[i] }, '7.7.7.7'), env, now)).text(), 'err\tnot_found');
  const good = await newLink();
  assert.equal(await (await join(ipReq({ code: good }, '7.7.7.7'), env, now)).text(), 'err\tbusy');
  assert.match(await (await join(ipReq({ code: good }, '8.8.8.8'), env, now)).text(), /^(ok|err\tfull)/);  // otra IP sí puede
  assert.equal(await (await join(ipReq({ code: good }, '7.7.7.7'), env, now + 2 * HOUR)).text(), 'err\tnot_found');  // la hora siguiente vuelve a probar
  assert.ok(db.prepare('SELECT COUNT(*) AS n FROM tries WHERE hour < ?').get(Math.floor(now / HOUR)).n === 0);
  console.log('vincular: ok');
}

// 7.2: informes de errores
{
  const rep = (o) => report({ text: async () => (typeof o === 'string' ? o : JSON.stringify(o)) }, env, now);
  const good = { version: '7.2.0', build: '62000', hardware: 'exploit=rgh\nmodel=corona', screen: 'Home', error: 'unclean session', log: 'linea 1\nlinea 2', category: 'crash', installation_id: 'f'.repeat(32) };
  const r1 = await rep(good); assert.equal(r1.status, 200);
  const c1 = (await r1.json()).code; assert.match(c1, /^T360-[A-Z2-9]{8}$/);
  const saved = db.prepare('SELECT * FROM reports WHERE code = ?').get(c1);
  assert.equal(saved.inst, 'f'.repeat(32)); assert.equal(saved.category, 'crash'); assert.equal(saved.log, 'linea 1\nlinea 2');
  assert.equal((await rep('no json')).status, 400);
  assert.equal((await rep({ ...good, log: 5 })).status, 400);
  assert.equal((await rep({ ...good, installation_id: 'x' })).status, 400);
  assert.equal((await rep({ ...good, log: 'x'.repeat(70 * 1024) })).status, 413);
  for (let i = 0; i < 4; i++) assert.equal((await rep(good)).status, 200);
  assert.equal((await rep(good)).status, 429);  // 5 al día por instalación
  assert.equal((await rep({ ...good, installation_id: 'e'.repeat(32) })).status, 200);
  now += 91 * DAY; await rep({ ...good, installation_id: 'd'.repeat(32) });
  assert.equal(db.prepare('SELECT COUNT(*) AS n FROM reports').get().n, 1);  // se borran a los 90 días
  console.log('informes: ok');
}
