// Ranking compartido de Tube360 Ultra: Cloudflare Worker + base D1 (SQLite).
//
//   POST /v1/submit  (formulario) uid, key, name, xp, level, streak, week, wxp, frame, title, v
//        ->  "ok\t<xp>\t<wxp>\t<EXP de regalo total>\t<amigos invitados>\t<ya fue invitado 0/1>"
//   POST /v1/refer   (formulario) uid, key, code  ->  "ok\t<EXP de regalo total>\t<nombre de quien invitó>"  o  "err\t<motivo>"
//   GET  /v1/top?b=week|all&uid=<uid>&n=10                                        ->  texto con tabulaciones:
//        "#\t<jugadores>\t<mi puesto>\t<mis puntos>"  y luego  "<puesto>\t<apodo>\t<nivel>\t<puntos>\t<racha>\t<soy yo 0/1>\t<marco>\t<título>"
//   GET  /v1/top?b=league&uid=<uid>  (5.4) mi grupo de la liga de esta semana, misma forma, con la cabecera
//        "#\t<jugadores>\t<mi puesto>\t<mis puntos>\t<liga 0-4>\t<suben>\t<bajan>\t<resultado de la semana pasada -1/0/1>"
//   5.5.1: /v1/submit también recibe videos, minutes, best, ach, act y responde además "\t<corazones>\t<EXP de corazones>";
//        cada fila de /v1/top suma "\t<id>\t<corazones>\t<vídeos>\t<minutos>\t<mejor racha>\t<logros>\t<días activos>".
//   POST /v1/heart   (formulario) uid, key, to=<id>  ->  "ok\t<corazones de ese jugador>"  o  "err\t<motivo>"
//   5.6 (Xbox vinculadas): /v1/submit también recibe pv=<versión del progreso que tiene la consola> y, si cambió,
//        prog=<progreso>; responde además "\t<versión>" y, si el servidor tiene una más nueva, "\n<progreso>".
//   POST /v1/link    (formulario) uid, key, prog  ->  "ok\t<código>\t<versión>\t<segundos de validez>"
//   POST /v1/join    (formulario) code, uid, key (los de la Xbox nueva)  ->  "ok\t<uid>\t<clave>\t<versión>\t<nombre>\n<progreso>"
//        o "err\tnot_found" (código malo o caducado), "err\tfull" (ya entraron JOIN_MAX Xbox en 30 días), "err\tbusy" (demasiados intentos)
//
//   POST /v1/friend  (7.2.0) uid, key, op=req|accept|decline|remove, to=<id>  ->  "ok\t<friends|pending|none>"
//   POST /v1/friends (7.2.0) uid, key  ->  amigos, solicitudes y duelos (ver friends())
//   POST /v1/ping    (7.2.0) inst=<32 hex anónimo>, v, s=<sesión 0/1>  ->  "ok"   (conteo de consolas)
//   GET  /v1/top?b=friends&uid=  (7.2.0) yo y mis amigos por EXP de la semana
//   POST /v1/duel    (7.2.0) uid, key, to=<id>, kind=xp|streak  ->  "ok\t<duelo>\t<segundos>"
//
//   POST /v1/report  (7.2, JSON del lanzador) version, build, hardware, screen, error, log, category, installation_id
//        ->  {"code":"T360-XXXXXXXX"}  o  {"error":"<motivo>"}. Solo el dueño los lee (wrangler d1 execute).
//
// Texto plano en vez de JSON: la Xbox 360 lo lee sin un analizador. Privacidad: un id aleatorio y el nombre que el
// jugador elige mostrar (el de su cuenta o un apodo generado); ningún correo ni dato de la consola.
// Antitrampas: la clave secreta de cada consola protege su fila, y la EXP solo puede subir lo que la app da como
// máximo en el tiempo transcurrido (la app tiene topes diarios; aquí el tope es más generoso).

const MAX_PER_DAY = 900;     // EXP máxima por día que acepta el servidor
const MIN_GAP_MS = 30_000;   // un envío cada 30 s por consola
// Invitaciones: el invitado escribe el código de quien lo invitó en sus primeros días en el ranking.
const INVITEE_XP = 100, INVITER_XP = 150, MAX_INVITES = 20, INVITE_DAYS = 14;
// Corazones: uno por día a cada jugador; cada 10 recibidos dan HEART_XP. Contra cuentas falsas: quien da necesita
// nivel HEART_LEVEL y puede dar como mucho HEARTS_PER_DAY al día.
const HEART_XP = 100, HEARTS_FOR_XP = 10, HEARTS_PER_DAY = 10, HEART_LEVEL = 3;
// Xbox vinculadas: el código dura LINK_MS; el progreso son líneas "clave=valor" (sin uid ni clave), como mucho PROG_MAX.
const LINK_MS = 10 * 60_000, PROG_MAX = 4096;
// Contra trampas al vincular: como mucho JOIN_MAX Xbox nuevas por jugador cada JOIN_DAYS días (sin dejar a nadie
// bloqueado para siempre si cambia de consola), y TRIES_MAX códigos fallidos por hora desde una misma IP.
const JOIN_MAX = 3, JOIN_DAYS = 30, TRIES_MAX = 10;
const validProg = (p) => p.length > 0 && p.length <= PROG_MAX
  && p.split('\n').every((l) => l === '' || (/^[a-z][a-z0-9_]{0,23}=[^\t\r]{0,200}$/.test(l) && !/^(uid|key)=/.test(l)));
// El progreso que se sincroniza lo escribe la consola, así que el servidor lo corrige antes de guardarlo: la EXP no pasa
// de lo que el ranking acepta en ese tiempo, la racha tampoco, los regalos (invitaciones, corazones) no pasan de lo que
// el servidor dio, y se quitan los logros que se pueden comprobar aquí y no se han ganado (nivel, racha, amigos, invitado).
// Índices de achInfo() en client/src/progress.hpp.
const ACH_CHECK = [[7, 'streak', 3], [8, 'streak', 7], [9, 'streak', 30], [10, 'level', 10], [11, 'level', 25], [12, 'level', 50],
  [14, 'friends', 1], [15, 'friends', 5], [16, 'referred', 1]];
// Logros de la 5.7.1 (índices 27 en adelante): van en `ach2`, con el bit = índice - 27.
const ACH2_CHECK = [[2, 'streak', 100], [3, 'level', 75], [4, 'level', 99], [10, 'friends', 10], [11, 'hearts', 10], [12, 'hearts', 50]];
function cleanProg(prog, cap) {
  const lines = prog.split('\n'), at = {};
  lines.forEach((l, i) => { const e = l.indexOf('='); if (e > 0) at[l.slice(0, e)] = i; });
  const get = (k) => (k in at ? Number.parseInt(lines[at[k]].slice(k.length + 1), 10) || 0 : null);
  const set = (k, v) => { if (k in at) lines[at[k]] = `${k}=${v}`; };
  const clamp = (k, hi) => { const v = get(k); if (v !== null && (v > hi || v < 0)) set(k, Math.max(0, Math.min(v, hi))); };
  clamp('xp', cap.xp);
  const xp = Math.max(0, get('xp') ?? 0);
  clamp('week_xp', xp); clamp('today_xp', xp);
  clamp('streak', cap.streak); clamp('best', cap.best);
  clamp('bonus', cap.bonus); clamp('heart_xp', cap.hbonus); clamp('hearts', cap.hearts); clamp('invited', cap.refs);
  if (!cap.refBy && get('referred')) { set('referred', 0); set('referrer', ''); }
  const val = { streak: Math.max(get('streak') ?? 0, get('best') ?? 0), level: levelOf(xp), friends: get('invited') ?? 0,
    referred: get('referred') ?? 0, hearts: get('hearts') ?? 0 };
  for (const [k, checks] of [['ach', ACH_CHECK], ['ach2', ACH2_CHECK]]) {
    const v = get(k);
    if (v === null) continue;
    let a = v >>> 0;
    for (const [bit, kind, need] of checks) if (val[kind] < need) a &= ~(1 << bit);
    set(k, a >>> 0);
  }
  return lines.join('\n');
}
// Código de invitación: 8 caracteres sin letras que se confunden (0/O, 1/I), sacados de los primeros 40 bits del id.
const CODE_ABC = '23456789ABCDEFGHJKLMNPQRSTUVWXYZ';
const codeOf = (uid) => { let v = BigInt('0x' + uid.slice(0, 10)), s = ''; for (let i = 0; i < 8; i++) { s = CODE_ABC[Number(v & 31n)] + s; v >>= 5n; } return s; };
// Nombre de la cuenta (o apodo): letras, números, espacios y . ' - _; hasta 24 caracteres.
const cleanName = (raw, uid) => {
  const n = [...String(raw || '').normalize('NFC').replace(/[^\p{L}\p{N}\p{M} .'_-]/gu, ' ').replace(/\s+/g, ' ').trim()]
    .slice(0, 24).join('').trim();
  return [...n].length >= 3 ? n : 'Player ' + uid.slice(0, 4);
};

// Ligas (5.4): Bronce, Plata, Oro, Diamante y Ultra. Cada semana el jugador entra en un grupo de hasta 20 de su liga
// (por orden de llegada). Al empezar la semana siguiente, el primer cuarto del grupo sube y el último cuarto baja.
const LEAGUES = 5, GROUP = 20;
const promoteN = (n) => (n >= 2 ? Math.max(1, Math.floor(n / 4)) : 0);
const demoteN = (n) => (n >= 4 ? Math.floor(n / 4) : 0);

const dayNow = () => Math.floor(Date.now() / 86_400_000);
const weekOf = (day) => Math.floor((day + 3) / 7);  // semanas de lunes a domingo, igual que la app
const xpAt = (level) => { const l = Math.min(Math.max(level, 1), 99) - 1; return 60 * l + 10 * l * (l - 1); };
const levelOf = (xp) => { let l = 1; while (l < 99 && xp >= xpAt(l + 1)) l++; return l; };
const int = (v, lo, hi) => { const n = Number.parseInt(String(v ?? ''), 10); return Number.isFinite(n) ? Math.min(hi, Math.max(lo, n)) : lo; };

function text(body, status = 200) {
  return new Response(body, { status, headers: { 'content-type': 'text/plain; charset=utf-8', 'cache-control': 'no-store' } });
}
async function sha256(s) {
  const d = await crypto.subtle.digest('SHA-256', new TextEncoder().encode(s));
  return [...new Uint8Array(d)].map((b) => b.toString(16).padStart(2, '0')).join('');
}

export async function submit(req, env, now = Date.now()) {
  const f = await req.formData();
  const uid = String(f.get('uid') || ''), key = String(f.get('key') || '');
  if (!/^[0-9a-f]{16}$/.test(uid) || !/^[0-9a-f]{32}$/.test(key)) return text('err\tbad_id', 400);
  const name = cleanName(f.get('name'), uid);
  const frame = int(f.get('frame'), 0, 31), title = int(f.get('title'), 0, 31);
  const xp = int(f.get('xp'), 0, 100_000_000), streak = int(f.get('streak'), 0, 100_000);
  const week = int(f.get('week'), 0, 10_000_000), wxp = int(f.get('wxp'), 0, 100_000_000);
  // Perfil (5.5.1). Las consolas viejas no los mandan: se queda lo que había.
  const has = f.get('videos') !== null;
  const videos = int(f.get('videos'), 0, 10_000_000), minutes = int(f.get('minutes'), 0, 100_000_000);
  const best = int(f.get('best'), 0, 100_000), ach = int(f.get('ach'), 0, 2_147_483_647), act = int(f.get('act'), 0, 127);
  const hasAch2 = f.get('ach2') !== null, ach2 = int(f.get('ach2'), 0, 2_147_483_647);  // logros de la 5.7.1
  const serverWeek = weekOf(Math.floor(now / 86_400_000));
  const hash = await sha256(key);

  const row = await env.DB.prepare(
    'SELECT keyhash, name, frame, title, xp, streak, week, wxp, code, ref_by, refs, bonus, updated, created, league, grp, pweek, videos, minutes, best, ach, act, ach2, hearts, hbonus, prog, pver FROM players WHERE uid = ?').bind(uid).first();
  if (row && row.keyhash !== hash) return text('err\tbad_key', 403);
  const pv = has ? { videos, minutes, best, ach, act } : row ? { videos: row.videos, minutes: row.minutes, best: row.best, ach: row.ach, act: row.act } : { videos: 0, minutes: 0, best: 0, ach: 0, act: 0 };
  pv.ach2 = has && hasAch2 ? ach2 : row ? row.ach2 : 0;
  // Cada jugador empieza el ranking en 0: la EXP que la consola ya tenía al entrar se guarda en `base` y los
  // puntos son xp - base. Así solo cuenta lo ganado desde que entró (y no hace falta un tope para el primer envío).
  const prevXp = row ? row.xp : xp;
  const days = row ? Math.max(0, now - row.updated) / 86_400_000 : 0;
  const allowed = prevXp + Math.ceil(MAX_PER_DAY * Math.max(days, 1 / 24));
  // Xbox vinculadas (5.6): si la consola está al día, guarda su progreso (corregido); si no, le devuelve el del servidor
  // para que lo combine con el suyo. Solo las consolas vinculadas mandan pv; las demás no gastan nada aquí.
  let sync = '';
  if (row && f.get('pv') !== null) {
    const base = int(f.get('pv'), 0, 2_000_000_000), raw = f.get('prog') === null ? null : String(f.get('prog'));
    const streakCap = row.streak + Math.ceil(days) + 1;
    const prog = raw !== null && validProg(raw) ? cleanProg(raw, { xp: allowed, streak: streakCap, best: Math.max(row.best, streakCap),
      bonus: row.bonus, hbonus: row.hbonus, hearts: row.hearts, refs: row.refs, refBy: !!row.ref_by }) : null;
    if (base !== row.pver) sync = `\t${row.pver}\n${row.prog}`;
    else if (prog !== null && prog !== row.prog) {
      const r = await env.DB.prepare('UPDATE players SET prog = ?1, pver = pver + 1 WHERE uid = ?2 AND pver = ?3').bind(prog, uid, base).run();
      if (r.meta && r.meta.changes === 1) sync = `\t${base + 1}`;
      else { const fresh = await env.DB.prepare('SELECT prog, pver FROM players WHERE uid = ?').bind(uid).first(); sync = `\t${fresh.pver}\n${fresh.prog}`; }
    } else sync = `\t${row.pver}`;
  }
  // Regalos de invitaciones: la consola suma la diferencia con lo que ya recibió.
  const reply = (x, w) => text(`ok\t${x}\t${w}\t${row ? row.bonus : 0}\t${row ? row.refs : 0}\t${row && row.ref_by ? 1 : 0}\t${row ? row.hearts : 0}\t${row ? row.hbonus : 0}${sync}`);
  if (row && now - row.updated < MIN_GAP_MS) return reply(row.xp, row.wxp);
  const newXp = row ? Math.max(prevXp, Math.min(xp, allowed)) : xp;
  const gained = newXp - prevXp;
  // Semana: solo cuenta si la consola está en la misma semana que el servidor (UTC); no puede crecer más que el total.
  const prevWxp = row && row.week === serverWeek ? row.wxp : 0;
  const newWxp = week === serverWeek ? Math.max(prevWxp, Math.min(wxp, prevWxp + gained, MAX_PER_DAY * 7, newXp)) : prevWxp;
  const newStreak = row ? Math.min(streak, row.streak + Math.ceil(days) + 1) : Math.min(streak, 3650);
  // Liga: primer envío de la semana (o primero desde la 5.4): cierra el grupo anterior y entra en uno nuevo.
  const lg = !row || row.week !== serverWeek || !row.grp ? await joinWeek(env, row, serverWeek) : null;
  // Escrituras: si nada cambió (consola abierta en un menú), no se escribe; D1 cobra cada fila e índice escritos.
  if (!lg && row && newXp === row.xp && newWxp === row.wxp && serverWeek === row.week && newStreak === row.streak && name === row.name
      && frame === row.frame && title === row.title && row.code && pv.videos === row.videos && pv.minutes === row.minutes
      && pv.best === row.best && pv.ach === row.ach && pv.act === row.act && pv.ach2 === row.ach2)
    return reply(newXp, newWxp);

  await env.DB.prepare(
    `INSERT INTO players (uid, keyhash, name, xp, base, level, streak, week, wxp, frame, title, code, updated, created, videos, minutes, best, ach, act, ach2)
     VALUES (?1, ?2, ?3, ?4, ?4, ?5, ?6, ?7, ?8, ?10, ?11, ?12, ?9, ?9, ?13, ?14, ?15, ?16, ?17, ?18)
     ON CONFLICT(uid) DO UPDATE SET name = excluded.name, xp = excluded.xp, level = excluded.level, streak = excluded.streak,
       week = excluded.week, wxp = excluded.wxp, frame = excluded.frame, title = excluded.title, code = excluded.code,
       updated = excluded.updated, videos = excluded.videos, minutes = excluded.minutes, best = excluded.best, ach = excluded.ach,
       act = excluded.act, ach2 = excluded.ach2`
  ).bind(uid, hash, name, newXp, levelOf(newXp), newStreak, serverWeek, newWxp, now, frame, title, codeOf(uid),
    pv.videos, pv.minutes, Math.max(pv.best, newStreak), pv.ach, pv.act, pv.ach2).run();
  if (lg) await env.DB.prepare('UPDATE players SET league = ?2, grp = ?3, pweek = ?4, pgrp = ?5, pwxp = ?6, lres = ?7 WHERE uid = ?1')
    .bind(uid, lg.league, lg.grp, lg.pweek, lg.pgrp, lg.pwxp, lg.lres).run();
  return reply(newXp, newWxp);
}

// Resultado del grupo de la semana anterior y grupo nuevo. Los que ya pasaron a la semana nueva guardaron sus puntos
// en pwxp/pgrp; los que no, siguen con wxp/grp.
async function joinWeek(env, row, serverWeek) {
  let league = row ? row.league || 0 : 0, lres = 0;
  const closing = row && row.grp && row.week < serverWeek;
  if (closing) {
    const q = await env.DB.prepare(
      `SELECT COUNT(*) AS n, SUM(CASE WHEN score > ?3 THEN 1 ELSE 0 END) AS ahead FROM (
         SELECT wxp AS score FROM players WHERE week = ?1 AND grp = ?2
         UNION ALL SELECT pwxp AS score FROM players WHERE pweek = ?1 AND pgrp = ?2)`).bind(row.week, row.grp, row.wxp).first();
    const n = q ? q.n : 1, place = (q && q.ahead ? q.ahead : 0) + 1;
    if (place <= promoteN(n) && row.wxp > 0 && league < LEAGUES - 1) { league++; lres = 1; }
    else if (place > n - demoteN(n) && league > 0) { league--; lres = -1; }
  }
  const c = await env.DB.prepare('SELECT COUNT(*) AS n FROM players WHERE week = ?1 AND league = ?2 AND grp > 0').bind(serverWeek, league).first();
  const grp = league * 1_000_000 + Math.floor((c ? c.n : 0) / GROUP) + 1;
  return { league, grp, lres, pweek: closing ? row.week : row ? row.pweek || 0 : 0, pgrp: closing ? row.grp : 0, pwxp: closing ? row.wxp : 0 };
}

// Perfil al final de cada fila (5.5.1); las consolas viejas leen solo los 8 primeros campos.
const prof = (r) => `\t${r.id ?? 0}\t${r.hearts ?? 0}\t${r.videos ?? 0}\t${r.minutes ?? 0}\t${r.best ?? 0}\t${r.ach ?? 0}\t${r.act ?? 0}\t${r.ach2 ?? 0}`;

// Top de amigos (7.2.0): yo y mis amigos por EXP de esta semana, con el mismo formato que /v1/top.
async function friendsBoard(uid, env, now) {
  if (!/^[0-9a-f]{16}$/.test(uid)) return text('#\t0\t0\t0\n');
  const wk = weekOf(Math.floor(now / 86_400_000));
  const cols = 'p.uid, p.name, p.week, p.wxp, p.level, p.streak, p.frame, p.title, p.rowid AS id, p.hearts, p.videos, p.minutes, p.best, p.ach, p.act, p.ach2';
  const rs = await env.DB.prepare(
    `SELECT ${cols} FROM players p WHERE p.uid = ?1
     UNION ALL SELECT ${cols} FROM friends f JOIN players p ON p.uid = f.b WHERE f.a = ?1 AND f.state = 1`).bind(uid).all();
  const rows = rs.results.map((r) => ({ ...r, score: r.week === wk ? r.wxp : 0 }))
    .sort((x, y) => y.score - x.score || (x.uid === uid ? -1 : y.uid === uid ? 1 : 0));
  const mine = rows.findIndex((r) => r.uid === uid);
  if (mine < 0) return text('#\t0\t0\t0\n');
  const clean = (v) => String(v).replace(/[\t\r\n]/g, ' ');
  const lines = [`#\t${rows.length}\t${mine + 1}\t${rows[mine].score}`];
  rows.slice(0, 51).forEach((r, i) => lines.push(`${i + 1}\t${clean(r.name)}\t${r.level}\t${r.score}\t${r.streak}\t${r.uid === uid ? 1 : 0}\t${r.frame ?? 0}\t${r.title ?? 0}${prof(r)}`));
  return text(lines.join('\n') + '\n');
}

// Mi grupo de la liga: como mucho ~20 filas, sin tabla en memoria.
async function leagueBoard(uid, env, now) {
  const wk = weekOf(Math.floor(now / 86_400_000));
  const me = /^[0-9a-f]{16}$/.test(uid) ? await env.DB.prepare('SELECT league, grp, week, lres FROM players WHERE uid = ?').bind(uid).first() : null;
  if (!me || me.week !== wk || !me.grp) return text(`#\t0\t0\t0\t${me ? me.league || 0 : 0}\t0\t0\t0\n`);
  const { results } = await env.DB.prepare(
    'SELECT uid, name, level, wxp AS score, streak, frame, title, rowid AS id, hearts, videos, minutes, best, ach, act, ach2 FROM players WHERE week = ?1 AND grp = ?2 ORDER BY wxp DESC, updated ASC LIMIT 60').bind(wk, me.grp).all();
  const n = results.length, i = results.findIndex((r) => r.uid === uid);
  const clean = (v) => String(v).replace(/[\t\r\n]/g, ' ');
  const lines = [`#\t${n}\t${i + 1}\t${i >= 0 ? results[i].score : 0}\t${me.league}\t${promoteN(n)}\t${demoteN(n)}\t${me.lres || 0}`];
  results.slice(0, TOP_MAX).forEach((r, k) => lines.push(`${k + 1}\t${clean(r.name)}\t${r.level}\t${r.score}\t${r.streak}\t${r.uid === uid ? 1 : 0}\t${r.frame ?? 0}\t${r.title ?? 0}${prof(r)}`));
  return text(lines.join('\n') + '\n');
}

// Invitación: el invitado manda el código de quien lo invitó. Los dos reciben EXP de regalo, que se suma aquí a su
// fila (cuenta para el ranking) y la consola la suma a su progreso al ver el total en la respuesta de /v1/submit.
// Límites: una sola vez por jugador, en sus primeros INVITE_DAYS días, nunca a sí mismo ni de ida y vuelta, y hasta
// MAX_INVITES amigos por jugador.
export async function refer(req, env, now = Date.now()) {
  const f = await req.formData();
  const uid = String(f.get('uid') || ''), key = String(f.get('key') || '');
  if (!/^[0-9a-f]{16}$/.test(uid) || !/^[0-9a-f]{32}$/.test(key)) return text('err\tbad_id', 400);
  const code = String(f.get('code') || '').toUpperCase().replace(/[^0-9A-Z]/g, '');
  if (code.length !== 8 || [...code].some((c) => !CODE_ABC.includes(c))) return text('err\tbad_code');
  const me = await env.DB.prepare('SELECT keyhash, ref_by, week, created FROM players WHERE uid = ?').bind(uid).first();
  if (!me) return text('err\tnot_ready');
  if (me.keyhash !== await sha256(key)) return text('err\tbad_key', 403);
  if (me.ref_by) return text('err\talready');
  if (now - me.created > INVITE_DAYS * 86_400_000) return text('err\ttoo_old');
  if (code === codeOf(uid)) return text('err\tself');
  const inviter = await env.DB.prepare('SELECT uid, name, ref_by, refs, week FROM players WHERE code = ?').bind(code).first();
  if (!inviter) return text('err\tnot_found');
  if (inviter.ref_by === uid) return text('err\tloop');
  if (inviter.refs >= MAX_INVITES) return text('err\tlimit');
  const wk = weekOf(Math.floor(now / 86_400_000));
  // La condición ref_by IS NULL evita cobrar dos veces si llegan dos pedidos a la vez.
  const done = await env.DB.prepare(
    `UPDATE players SET ref_by = ?2, xp = xp + ?3, bonus = bonus + ?3, wxp = CASE WHEN week = ?4 THEN wxp + ?3 ELSE wxp END
     WHERE uid = ?1 AND ref_by IS NULL`).bind(uid, inviter.uid, INVITEE_XP, wk).run();
  if (!done.meta || done.meta.changes !== 1) return text('err\talready');
  await env.DB.prepare(
    `UPDATE players SET refs = refs + 1, xp = xp + ?2, bonus = bonus + ?2, wxp = CASE WHEN week = ?3 THEN wxp + ?2 ELSE wxp END
     WHERE uid = ?1`).bind(inviter.uid, INVITER_XP, wk).run();
  const after = await env.DB.prepare('SELECT bonus FROM players WHERE uid = ?').bind(uid).first();
  return text(`ok\t${after.bonus}\t${String(inviter.name).replace(/[\t\r\n]/g, ' ')}`);
}

// Lecturas: D1 cobra cada fila que recorre, y contar el total o el puesto de un jugador recorre la tabla entera.
// Por eso cada copia del Worker guarda en memoria la tabla ordenada (solo los puntos y los 20 primeros) durante
// CACHE_MS y calcula los puestos con búsqueda binaria: la base se recorre como mucho una vez cada 5 minutos
// por tabla, abra Progreso quien lo abra. (La Cache API de Cloudflare no funciona en *.workers.dev.)
const CACHE_MS = 5 * 60_000;
const TOP_MAX = 20;
const boards = new Map();

async function standings(env, weekly, wk, now) {
  const key = weekly ? 'week' : 'all';
  const c = boards.get(key);
  if (c && c.wk === wk && now - c.at < CACHE_MS && now >= c.at) return c;
  const stmt = env.DB.prepare(weekly
    ? 'SELECT uid, name, level, wxp AS score, streak, frame, title, rowid AS id, hearts, videos, minutes, best, ach, act, ach2 FROM players WHERE week = ?1 ORDER BY wxp DESC, updated ASC'
    : 'SELECT uid, name, level, xp - base AS score, streak, frame, title, rowid AS id, hearts, videos, minutes, best, ach, act, ach2 FROM players ORDER BY xp - base DESC, updated ASC');
  const { results } = await (weekly ? stmt.bind(wk) : stmt).all();
  const fresh = { at: now, wk, top: results.slice(0, TOP_MAX), scores: results.map((r) => r.score),
    uids: new Set(results.map((r) => r.uid)) };
  boards.set(key, fresh);
  return fresh;
}
// Jugadores con más puntos que `v` en una lista ordenada de mayor a menor.
function above(scores, v) {
  let lo = 0, hi = scores.length;
  while (lo < hi) { const m = (lo + hi) >> 1; if (scores[m] > v) lo = m + 1; else hi = m; }
  return lo;
}

export async function top(url, env, now = Date.now()) {
  if (url.searchParams.get('b') === 'league') return leagueBoard(String(url.searchParams.get('uid') || ''), env, now);
  if (url.searchParams.get('b') === 'friends') return friendsBoard(String(url.searchParams.get('uid') || ''), env, now);
  const weekly = url.searchParams.get('b') === 'week';
  const n = int(url.searchParams.get('n') || 10, 1, TOP_MAX);
  const uid = String(url.searchParams.get('uid') || '');
  const wk = weekOf(Math.floor(now / 86_400_000));
  const s = await standings(env, weekly, wk, now);
  let total = s.scores.length, myRank = 0, myScore = 0;
  let rows = s.top.slice(0, n);
  if (/^[0-9a-f]{16}$/.test(uid)) {
    // Una sola fila: los puntos actuales del jugador, que pueden ser más nuevos que la tabla en memoria.
    const me = await env.DB.prepare('SELECT name, xp, base, week, wxp, level, streak, frame, title, rowid AS id, hearts, videos, minutes, best, ach, act, ach2 FROM players WHERE uid = ?').bind(uid).first();
    const mine = me ? (weekly ? (me.week === wk ? me.wxp : 0) : me.xp - me.base) : 0;
    // Todos aparecen, también con 0 puntos (en la semanal, si ya entraron esta semana).
    if (me && (!weekly || me.week === wk)) {
      myScore = mine;
      myRank = 1 + above(s.scores, mine);
      if (!s.uids.has(uid)) total++;
      // En la lista, el jugador ve sus puntos de ahora y no los de hace unos minutos.
      const self = { ...me, uid, score: mine };
      rows = rows.filter((r) => r.uid !== uid);
      if (myRank <= n) rows.splice(myRank - 1, 0, self);
      rows = rows.slice(0, n);
    }
  }
  const clean = (v) => String(v).replace(/[\t\r\n]/g, ' ');
  const lines = [`#\t${total}\t${myRank}\t${myScore}`];
  rows.forEach((r, i) => lines.push(`${i + 1}\t${clean(r.name)}\t${r.level}\t${r.score}\t${r.streak}\t${r.uid === uid ? 1 : 0}\t${r.frame ?? 0}\t${r.title ?? 0}${prof(r)}`));
  return text(lines.join('\n') + '\n');
}

// Corazón: uno por día de cada jugador a cada otro (nunca a sí mismo). Cada HEARTS_FOR_XP recibidos suman HEART_XP
// a su fila (cuenta para el ranking); su consola la suma al ver el total en la respuesta de /v1/submit.
export async function heart(req, env, now = Date.now()) {
  const f = await req.formData();
  const uid = String(f.get('uid') || ''), key = String(f.get('key') || '');
  if (!/^[0-9a-f]{16}$/.test(uid) || !/^[0-9a-f]{32}$/.test(key)) return text('err\tbad_id', 400);
  const to = int(f.get('to'), 0, 2_147_483_647);
  const me = await env.DB.prepare('SELECT rowid AS id, keyhash, level FROM players WHERE uid = ?').bind(uid).first();
  if (!me) return text('err\tnot_ready');
  if (me.keyhash !== await sha256(key)) return text('err\tbad_key', 403);
  if (to <= 0) return text('err\tnot_found');
  if (me.id === to) return text('err\tself');
  if (me.level < HEART_LEVEL) return text('err\tlevel');
  const day = Math.floor(now / 86_400_000);
  const given = await env.DB.prepare('SELECT COUNT(*) AS n FROM hearts WHERE giver = ?1 AND day = ?2').bind(uid, day).first();
  if (given && given.n >= HEARTS_PER_DAY) return text('err\tlimit');
  const target = await env.DB.prepare('SELECT hearts FROM players WHERE rowid = ?').bind(to).first();
  if (!target) return text('err\tnot_found');
  const ins = await env.DB.prepare('INSERT OR IGNORE INTO hearts (giver, target, day) VALUES (?1, ?2, ?3)').bind(uid, to, day).run();
  if (!ins.meta || ins.meta.changes !== 1) return text('err\talready');
  const wk = weekOf(day);
  await env.DB.prepare(
    `UPDATE players SET hearts = hearts + 1,
       xp = xp + CASE WHEN (hearts + 1) % ?2 = 0 THEN ?3 ELSE 0 END,
       hbonus = hbonus + CASE WHEN (hearts + 1) % ?2 = 0 THEN ?3 ELSE 0 END,
       wxp = CASE WHEN week = ?4 AND (hearts + 1) % ?2 = 0 THEN wxp + ?3 ELSE wxp END
     WHERE rowid = ?1`).bind(to, HEARTS_FOR_XP, HEART_XP, wk).run();
  // Limpieza: los corazones de días viejos ya no sirven (el índice por día hace que sea barato).
  if (given && given.n === 0) await env.DB.prepare('DELETE FROM hearts WHERE day < ?').bind(day - 1).run();
  return text(`ok\t${target.hearts + 1}`);
}

// Código para vincular otra Xbox: guarda el progreso de esta consola y crea un código de un solo uso.
export async function link(req, env, now = Date.now()) {
  const f = await req.formData();
  const uid = String(f.get('uid') || ''), key = String(f.get('key') || ''), prog = String(f.get('prog') || '');
  if (!/^[0-9a-f]{16}$/.test(uid) || !/^[0-9a-f]{32}$/.test(key)) return text('err\tbad_id', 400);
  if (!validProg(prog)) return text('err\tbad_prog', 400);
  const me = await env.DB.prepare('SELECT keyhash, pver, xp, streak, best, bonus, hbonus, hearts, refs, ref_by FROM players WHERE uid = ?').bind(uid).first();
  if (!me) return text('err\tnot_ready');
  if (me.keyhash !== await sha256(key)) return text('err\tbad_key', 403);
  const clean = cleanProg(prog, { xp: me.xp, streak: me.streak, best: Math.max(me.best, me.streak), bonus: me.bonus, hbonus: me.hbonus,
    hearts: me.hearts, refs: me.refs, refBy: !!me.ref_by });
  const bytes = crypto.getRandomValues(new Uint8Array(8));
  const code = [...bytes].map((b) => CODE_ABC[b & 31]).join('');
  await env.DB.prepare('DELETE FROM links WHERE uid = ?1 OR expires < ?2').bind(uid, now).run();
  await env.DB.prepare('INSERT INTO links (code, uid, key, expires) VALUES (?1, ?2, ?3, ?4)').bind(code, uid, key, now + LINK_MS).run();
  await env.DB.prepare('UPDATE players SET prog = ?1, pver = pver + 1 WHERE uid = ?2').bind(clean, uid).run();
  return text(`ok\t${code}\t${me.pver + 1}\t${LINK_MS / 1000}`);
}

// Usar el código en la Xbox nueva: recibe el id, la clave y el progreso de la otra. La fila que tenía esta Xbox en el
// ranking se borra (si su clave es correcta), para no salir dos veces.
export async function join(req, env, now = Date.now()) {
  const f = await req.formData();
  const code = String(f.get('code') || '').toUpperCase(), uid = String(f.get('uid') || ''), key = String(f.get('key') || '');
  // Intentos fallidos por IP y hora (la IP se guarda con hash, y solo la hora en curso y la anterior)
  const ip = await sha256('tube360:' + ((req.headers && req.headers.get && req.headers.get('cf-connecting-ip')) || 'x'));
  const hour = Math.floor(now / 3_600_000);
  const tried = await env.DB.prepare('SELECT n FROM tries WHERE ip = ?1 AND hour = ?2').bind(ip, hour).first();
  if (tried && tried.n >= TRIES_MAX) return text('err\tbusy');
  const fail = async (why) => {
    await env.DB.prepare('INSERT INTO tries (ip, hour, n) VALUES (?1, ?2, 1) ON CONFLICT(ip, hour) DO UPDATE SET n = n + 1').bind(ip, hour).run();
    if (!tried) await env.DB.prepare('DELETE FROM tries WHERE hour < ?').bind(hour - 1).run();
    return text('err\t' + why);
  };
  if (!/^[2-9A-HJ-NP-Z]{8}$/.test(code)) return fail('not_found');
  const l = await env.DB.prepare('SELECT uid, key, expires FROM links WHERE code = ?').bind(code).first();
  if (!l || l.expires < now) return fail('not_found');
  const p = await env.DB.prepare('SELECT name, prog, pver, joins FROM players WHERE uid = ?').bind(l.uid).first();
  if (!p || !p.prog) return fail('not_found');
  // Como mucho JOIN_MAX Xbox nuevas en JOIN_DAYS días: un código no sirve para repartir una cuenta con nivel alto.
  const recent = String(p.joins || '').split(',').map(Number).filter((t) => t > now - JOIN_DAYS * 86_400_000);
  if (recent.length >= JOIN_MAX) return text('err\tfull');
  await env.DB.prepare('DELETE FROM links WHERE code = ?').bind(code).run();
  await env.DB.prepare('UPDATE players SET joins = ?1 WHERE uid = ?2').bind([...recent, now].join(','), l.uid).run();
  if (/^[0-9a-f]{16}$/.test(uid) && /^[0-9a-f]{32}$/.test(key) && uid !== l.uid) {
    await env.DB.prepare('DELETE FROM players WHERE uid = ?1 AND keyhash = ?2').bind(uid, await sha256(key)).run();
  }
  return text(`ok\t${l.uid}\t${l.key}\t${p.pver}\t${p.name}\n${p.prog}`);
}

// Informes de errores (7.2). La app ya los limpia (IPs, ids de vídeo, nombres, tokens) antes de enviarlos.
const REPORT_MAX = 64 * 1024, REPORTS_PER_DAY = 5, REPORTS_DAY_ALL = 2000, REPORT_KEEP_DAYS = 90;
const REPORT_FIELDS = ['version', 'build', 'hardware', 'screen', 'error', 'log', 'category', 'installation_id'];
const json = (o, status = 200) => new Response(JSON.stringify(o), { status, headers: { 'content-type': 'application/json' } });
const reportCode = () => {
  const abc = 'ABCDEFGHJKLMNPQRSTUVWXYZ23456789', b = crypto.getRandomValues(new Uint8Array(8));
  return 'T360-' + [...b].map((x) => abc[x % abc.length]).join('');
};
export async function report(req, env, now = Date.now()) {
  const body = await req.text();
  if (body.length > REPORT_MAX) return json({ error: 'too_large' }, 413);
  let d; try { d = JSON.parse(body); } catch { return json({ error: 'bad_json' }, 400); }
  if (!d || typeof d !== 'object' || !REPORT_FIELDS.every((k) => typeof d[k] === 'string')) return json({ error: 'bad_fields' }, 400);
  if (!/^[0-9a-f]{32}$/.test(d.installation_id)) return json({ error: 'bad_id' }, 400);
  const day = now - 86_400_000;
  const mine = await env.DB.prepare('SELECT COUNT(*) AS n FROM reports WHERE inst = ?1 AND t > ?2').bind(d.installation_id, day).first();
  if (mine && mine.n >= REPORTS_PER_DAY) return json({ error: 'busy' }, 429);
  const all = await env.DB.prepare('SELECT COUNT(*) AS n FROM reports WHERE t > ?1').bind(day).first();
  if (all && all.n >= REPORTS_DAY_ALL) return json({ error: 'busy' }, 429);
  const cut = (v, n) => v.slice(0, n);
  const code = reportCode();
  await env.DB.prepare('INSERT INTO reports (code, t, inst, version, build, category, screen, error, hardware, log) VALUES (?1,?2,?3,?4,?5,?6,?7,?8,?9,?10)')
    .bind(code, now, d.installation_id, cut(d.version, 40), cut(d.build, 20), cut(d.category, 20), cut(d.screen, 40), cut(d.error, 2000), cut(d.hardware, 8000), cut(d.log, REPORT_MAX)).run();
  await env.DB.prepare('DELETE FROM reports WHERE t < ?1').bind(now - REPORT_KEEP_DAYS * 86_400_000).run();
  return json({ code });
}

// ----- Amigos y duelos (7.2.0) -----
// Solicitud desde el perfil de un jugador del top (su id = rowid). Al aceptarla son amigos y pueden retarse a un duelo
// de 7 días: "xp" (quién gana más EXP desde que empieza) o "streak" (quién tiene la racha más larga al terminar).
// La racha de quien lleva más de 2 días sin enviar cuenta como 0 (su consola no la ha podido actualizar).
const FRIENDS_MAX = 50, REQS_PER_DAY = 20, DUEL_DAYS = 7, DUELS_MAX = 6, DUEL_KEEP_DAYS = 7;
const KIND = { xp: 0, streak: 1 };
// Avisos (tabla events): 1 me pidieron amistad, 2 aceptaron mi solicitud, 3 me retaron (val = tipo),
// 4 terminó un duelo (val = tipo * 10 + resultado + 1: 0 perdí, 1 empate, 2 gané). Se borran a los 14 días.
// 5 me recomendaron un vídeo (txt = id del vídeo + espacio + título), 6 reaccionaron a un duelo (val = 0 fuego, 1 corazón, 2 estrella, 3 GG).
const EV_REQ = 1, EV_ACCEPTED = 2, EV_DUEL = 3, EV_DUEL_END = 4, EV_SHARE = 5, EV_REACT = 6, EV_KEEP_DAYS = 14;
const SHARES_PER_DAY = 20, REACT_GAP_MS = 10 * 60_000;
const event = (env, uid, kind, other, val, now, txt = '') =>
  env.DB.prepare('INSERT INTO events (uid, t, kind, other, val, txt) VALUES (?1, ?2, ?3, ?4, ?5, ?6)').bind(uid, now, kind, other, val, txt).run();
async function me(f, env) {
  const uid = String(f.get('uid') || ''), key = String(f.get('key') || '');
  if (!/^[0-9a-f]{16}$/.test(uid) || !/^[0-9a-f]{32}$/.test(key)) return { err: text('err\tbad_id', 400) };
  const row = await env.DB.prepare('SELECT rowid AS id, uid, keyhash, noreq, dwins FROM players WHERE uid = ?').bind(uid).first();
  if (!row) return { err: text('err\tnot_ready') };
  if (row.keyhash !== await sha256(key)) return { err: text('err\tbad_key', 403) };
  return { row };
}
const liveStreak = (p, now) => (now - p.updated > 2 * 86_400_000 ? 0 : p.streak);
const duelValue = (d, p, isA, now) => (d.kind === KIND.xp ? Math.max(0, p.xp - (isA ? d.a0 : d.b0)) : liveStreak(p, now));

export async function friend(req, env, now = Date.now()) {
  const f = await req.formData();
  const { row, err } = await me(f, env); if (err) return err;
  const op = String(f.get('op') || ''), to = int(f.get('to'), 0, 2_147_483_647);
  if (op === 'noreq' || op === 'allowreq') {  // recibir solicitudes o no
    await env.DB.prepare('UPDATE players SET noreq = ? WHERE uid = ?').bind(op === 'noreq' ? 1 : 0, row.uid).run();
    return text(`ok\t${op}`);
  }
  if (to <= 0) return text('err\tnot_found');
  if (to === row.id) return text('err\tself');
  const them = await env.DB.prepare('SELECT uid, noreq FROM players WHERE rowid = ?').bind(to).first();
  if (!them) return text('err\tnot_found');
  const a = row.uid, b = them.uid;
  const edge = (x, y) => env.DB.prepare('SELECT state FROM friends WHERE a = ?1 AND b = ?2').bind(x, y).first();
  const mine = await edge(a, b), theirs = await edge(b, a);
  const makeFriends = async () => {
    await env.DB.prepare('INSERT INTO friends (a, b, state, t) VALUES (?1, ?2, 1, ?3) ON CONFLICT(a, b) DO UPDATE SET state = 1, t = ?3').bind(a, b, now).run();
    await env.DB.prepare('INSERT INTO friends (a, b, state, t) VALUES (?1, ?2, 1, ?3) ON CONFLICT(a, b) DO UPDATE SET state = 1, t = ?3').bind(b, a, now).run();
    await event(env, b, EV_ACCEPTED, row.id, 0, now);
    return text('ok\tfriends');
  };
  const unlink = async () => {
    await env.DB.prepare('DELETE FROM friends WHERE (a = ?1 AND b = ?2) OR (a = ?2 AND b = ?1)').bind(a, b).run();
    await env.DB.prepare('DELETE FROM duels WHERE done = 0 AND ((a = ?1 AND b = ?2) OR (a = ?2 AND b = ?1))').bind(a, b).run();
  };
  if (op === 'block') {  // corta la amistad, los duelos y sus solicitudes; él no se entera
    await unlink();
    await env.DB.prepare('INSERT INTO friends (a, b, state, t) VALUES (?1, ?2, 2, ?3)').bind(a, b, now).run();
    return text('ok\tblocked');
  }
  if (op === 'unblock') {
    await env.DB.prepare('DELETE FROM friends WHERE a = ?1 AND b = ?2 AND state = 2').bind(a, b).run();
    return text('ok\tnone');
  }
  if (mine && mine.state === 2) return text('err\tblocked');
  if (op === 'req') {
    if (mine && mine.state === 1) return text('ok\tfriends');
    if (theirs && theirs.state === 2) return text('ok\tpending');  // me bloqueó: no se lo digo
    if (theirs && theirs.state === 0) return makeFriends();  // ya me la había pedido: aceptar
    if (mine) return text('ok\tpending');
    if (them.noreq) return text('err\tclosed');
    const n = await env.DB.prepare('SELECT COUNT(*) AS n FROM friends WHERE a = ? AND state < 2').bind(a).first();
    if (n && n.n >= FRIENDS_MAX) return text('err\tlimit');
    const today = await env.DB.prepare('SELECT COUNT(*) AS n FROM friends WHERE a = ?1 AND state = 0 AND t > ?2').bind(a, now - 86_400_000).first();
    if (today && today.n >= REQS_PER_DAY) return text('err\tbusy');
    await env.DB.prepare('INSERT INTO friends (a, b, state, t) VALUES (?1, ?2, 0, ?3)').bind(a, b, now).run();
    await event(env, b, EV_REQ, row.id, 0, now);
    return text('ok\tpending');
  }
  if (op === 'accept') {
    if (mine && mine.state === 1) return text('ok\tfriends');
    if (!theirs || theirs.state !== 0) return text('err\tnot_found');
    const n = await env.DB.prepare('SELECT COUNT(*) AS n FROM friends WHERE a = ? AND state = 1').bind(a).first();
    if (n && n.n >= FRIENDS_MAX) return text('err\tlimit');
    return makeFriends();
  }
  if (op === 'decline' || op === 'remove') {
    await unlink();
    return text('ok\tnone');
  }
  return text('err\tbad_op', 400);
}

// Lista: "#\t<amigos>\t<solicitudes>\t<no recibo 0/1>\t<duelos ganados>" y luego líneas
//   F\t<id>\t<nombre>\t<nivel>\t<racha>\t<marco>\t<título>\t<días sin conectarse>
//   R\t<id>\t<nombre>\t<nivel>            (me la pidieron)       P\t<id>  (la pedí yo)
//   B\t<id>  (bloqueado por mí)
//   E\t<momento>\t<tipo>\t<id>\t<nombre>\t<valor>   avisos más nuevos que since= (ver EV_*)
//   D\t<duelo>\t<id del amigo>\t<0 xp|1 racha>\t<segundos que faltan>\t<mi valor>\t<su valor>\t<terminado 0/1>\t<1 gané, 0 empate, -1 perdí>
export async function friends(req, env, now = Date.now()) {
  const f = await req.formData();
  const { row, err } = await me(f, env); if (err) return err;
  const uid = row.uid, out = [];
  const fr = await env.DB.prepare(
    `SELECT p.rowid AS id, p.uid, p.name, p.level, p.streak, p.frame, p.title, p.updated, p.week, p.wxp, f.state
     FROM friends f JOIN players p ON p.uid = f.b WHERE f.a = ?1 ORDER BY p.xp DESC`).bind(uid).all();
  const reqs = await env.DB.prepare(
    `SELECT p.rowid AS id, p.name, p.level FROM friends f JOIN players p ON p.uid = f.a
     WHERE f.b = ?1 AND f.state = 0 ORDER BY f.t DESC LIMIT 20`).bind(uid).all();
  const list = fr.results.filter((r) => r.state === 1);
  const clean = (s) => String(s).replace(/[\t\r\n]/g, ' ');
  const head = out.length;
  out.push('');
  const wk = weekOf(Math.floor(now / 86_400_000));
  for (const r of list) out.push(`F\t${r.id}\t${clean(r.name)}\t${r.level}\t${liveStreak(r, now)}\t${r.frame}\t${r.title}\t${Math.max(0, Math.floor((now - r.updated) / 86_400_000))}\t${r.week === wk ? r.wxp : 0}`);
  for (const r of reqs.results) out.push(`R\t${r.id}\t${clean(r.name)}\t${r.level}`);
  for (const r of fr.results) if (r.state === 0) out.push(`P\t${r.id}`);
  for (const r of fr.results) if (r.state === 2) out.push(`B\t${r.id}`);
  // Duelos: cierra los que terminaron y borra los viejos.
  await env.DB.prepare('DELETE FROM duels WHERE done = 1 AND ends < ?').bind(now - DUEL_KEEP_DAYS * 86_400_000).run();
  const ds = await env.DB.prepare('SELECT rowid AS id, * FROM duels WHERE a = ?1 OR b = ?1 ORDER BY ends').bind(uid).all();
  for (const d of ds.results) {
    const isA = d.a === uid, other = isA ? d.b : d.a;
    const ps = await env.DB.prepare('SELECT rowid AS id, uid, xp, streak, updated FROM players WHERE uid IN (?1, ?2)').bind(uid, other).all();
    const mineP = ps.results.find((p) => p.uid === uid), theirP = ps.results.find((p) => p.uid === other);
    if (!mineP || !theirP) continue;
    let mv, tv, done = d.done;
    if (done) { mv = isA ? d.av : d.bv; tv = isA ? d.bv : d.av; }
    else {
      mv = duelValue(d, mineP, isA, now); tv = duelValue(d, theirP, !isA, now);
      if (now >= d.ends) {
        const av = isA ? mv : tv, bv = isA ? tv : mv;
        const r = await env.DB.prepare('UPDATE duels SET done = 1, av = ?2, bv = ?3 WHERE rowid = ?1 AND done = 0').bind(d.id, av, bv).run();
        done = 1;
        if (r.meta && r.meta.changes === 1) {  // solo quien lo cierra cuenta la victoria y avisa
          if (av !== bv) await env.DB.prepare('UPDATE players SET dwins = dwins + 1 WHERE uid = ?').bind(av > bv ? d.a : d.b).run();
          const aId = isA ? mineP.id : theirP.id, bId = isA ? theirP.id : mineP.id;
          await event(env, d.a, EV_DUEL_END, bId, d.kind * 10 + (av > bv ? 2 : av === bv ? 1 : 0), now);
          await event(env, d.b, EV_DUEL_END, aId, d.kind * 10 + (bv > av ? 2 : av === bv ? 1 : 0), now);
        }
      }
    }
    out.push(`D\t${d.id}\t${theirP.id}\t${d.kind}\t${Math.max(0, Math.ceil((d.ends - now) / 1000))}\t${mv}\t${tv}\t${done}\t${mv > tv ? 1 : mv < tv ? -1 : 0}`);
  }
  // Avisos nuevos (la consola manda el momento del último que vio).
  const since = int(f.get('since'), 0, Number.MAX_SAFE_INTEGER);
  await env.DB.prepare('DELETE FROM events WHERE t < ?').bind(now - EV_KEEP_DAYS * 86_400_000).run();
  const ev = await env.DB.prepare(
    `SELECT e.t, e.kind, e.other, e.val, p.name FROM events e LEFT JOIN players p ON p.rowid = e.other
     WHERE e.uid = ?1 AND e.t > ?2 ORDER BY e.t DESC LIMIT 20`).bind(uid, since).all();
  for (const e of ev.results) out.push(`E\t${e.t}\t${e.kind}\t${e.other}\t${clean(e.name ?? '')}\t${e.val}`);
  // Vídeos recomendados por amigos (los de los últimos 14 días, aunque ya se hayan avisado).
  const sh = await env.DB.prepare(
    `SELECT e.t, e.other, e.txt, p.name FROM events e LEFT JOIN players p ON p.rowid = e.other
     WHERE e.uid = ?1 AND e.kind = ?2 ORDER BY e.t DESC LIMIT 20`).bind(uid, EV_SHARE).all();
  for (const e of sh.results) {
    const sp = String(e.txt || '').indexOf(' ');
    if (sp === 11) out.push(`S\t${e.t}\t${e.other}\t${clean(e.name ?? '')}\t${e.txt.slice(0, 11)}\t${clean(e.txt.slice(12))}`);
  }
  const mine = await env.DB.prepare('SELECT dwins, week, wxp FROM players WHERE uid = ?').bind(uid).first();
  out[head] = `#\t${list.length}\t${reqs.results.length}\t${row.noreq ? 1 : 0}\t${mine ? mine.dwins : 0}\t${mine && mine.week === wk ? mine.wxp : 0}`;
  return text(out.join('\n') + '\n');
}

// Amigo aceptado (los dos lados), o null.
async function friendOf(env, row, to) {
  const them = await env.DB.prepare('SELECT uid FROM players WHERE rowid = ?').bind(to).first();
  if (!them || to === row.id) return null;
  const fr = await env.DB.prepare('SELECT state FROM friends WHERE a = ?1 AND b = ?2').bind(row.uid, them.uid).first();
  return fr && fr.state === 1 ? them : null;
}

// Recomendar un vídeo a un amigo: POST uid, key, to=<id>, v=<id del vídeo>, title=<título>  ->  "ok\tshared"
export async function share(req, env, now = Date.now()) {
  const f = await req.formData();
  const { row, err } = await me(f, env); if (err) return err;
  const to = int(f.get('to'), 0, 2_147_483_647), v = String(f.get('v') || '');
  const title = String(f.get('title') || '').replace(/[\t\r\n]/g, ' ').trim().slice(0, 100);
  if (!/^[A-Za-z0-9_-]{11}$/.test(v)) return text('err\tbad_video', 400);
  const them = await friendOf(env, row, to);
  if (!them) return text('err\tnot_friends');
  const n = await env.DB.prepare('SELECT COUNT(*) AS n FROM events WHERE other = ?1 AND kind = ?2 AND t > ?3').bind(row.id, EV_SHARE, now - 86_400_000).first();
  if (n && n.n >= SHARES_PER_DAY) return text('err\tbusy');
  const dup = await env.DB.prepare('SELECT 1 FROM events WHERE uid = ?1 AND other = ?2 AND kind = ?3 AND txt LIKE ?4').bind(them.uid, row.id, EV_SHARE, v + ' %').first();
  if (dup) return text('ok\tshared');  // ya se lo había recomendado
  await event(env, them.uid, EV_SHARE, row.id, 0, now, v + ' ' + title);
  return text('ok\tshared');
}

// Reaccionar a un amigo (desde sus duelos): POST uid, key, to=<id>, r=0..3  ->  "ok\treacted"; una cada 10 min por amigo.
export async function react(req, env, now = Date.now()) {
  const f = await req.formData();
  const { row, err } = await me(f, env); if (err) return err;
  const to = int(f.get('to'), 0, 2_147_483_647), r = Number(String(f.get('r') ?? ''));
  if (!Number.isInteger(r) || r < 0 || r > 3) return text('err\tbad_reaction', 400);
  const them = await friendOf(env, row, to);
  if (!them) return text('err\tnot_friends');
  const last = await env.DB.prepare('SELECT 1 FROM events WHERE uid = ?1 AND other = ?2 AND kind = ?3 AND t > ?4').bind(them.uid, row.id, EV_REACT, now - REACT_GAP_MS).first();
  if (last) return text('err\tbusy');
  await event(env, them.uid, EV_REACT, row.id, r, now);
  return text('ok\treacted');
}

// Retar a un amigo: POST uid, key, to=<id>, kind=xp|streak  ->  "ok\t<duelo>\t<segundos>"
export async function duel(req, env, now = Date.now()) {
  const f = await req.formData();
  const { row, err } = await me(f, env); if (err) return err;
  const to = int(f.get('to'), 0, 2_147_483_647), kind = KIND[String(f.get('kind') || '')];
  if (kind === undefined) return text('err\tbad_kind', 400);
  const them = await env.DB.prepare('SELECT uid, xp FROM players WHERE rowid = ?').bind(to).first();
  if (!them || to === row.id) return text('err\tnot_found');
  const fr = await env.DB.prepare('SELECT state FROM friends WHERE a = ?1 AND b = ?2').bind(row.uid, them.uid).first();
  if (!fr || fr.state !== 1) return text('err\tnot_friends');
  const same = await env.DB.prepare('SELECT 1 FROM duels WHERE done = 0 AND kind = ?3 AND ((a = ?1 AND b = ?2) OR (a = ?2 AND b = ?1))').bind(row.uid, them.uid, kind).first();
  if (same) return text('err\talready');
  const n = await env.DB.prepare('SELECT COUNT(*) AS n FROM duels WHERE done = 0 AND (a = ?1 OR b = ?1)').bind(row.uid).first();
  if (n && n.n >= DUELS_MAX) return text('err\tlimit');
  const mine = await env.DB.prepare('SELECT xp FROM players WHERE uid = ?').bind(row.uid).first();
  const ends = now + DUEL_DAYS * 86_400_000;
  const r = await env.DB.prepare('INSERT INTO duels (a, b, kind, start, ends, a0, b0) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7)')
    .bind(row.uid, them.uid, kind, now, ends, mine.xp, them.xp).run();
  const id = await env.DB.prepare('SELECT MAX(rowid) AS id FROM duels WHERE a = ?').bind(row.uid).first();
  await event(env, them.uid, EV_DUEL, row.id, kind, now);
  return text(`ok\t${id ? id.id : 0}\t${DUEL_DAYS * 86400}`);
}

// Conteo anónimo de consolas (7.2.0): una por instalación, sin cuenta ni nombre. La consola lo manda al abrir
// (si el usuario no lo apagó en Configuración). Sirve para saber cuántas consolas usan la app por día.
export async function ping(req, env, now = Date.now()) {
  const f = await req.formData();
  const inst = String(f.get('inst') || ''), ver = String(f.get('v') || '').slice(0, 16).replace(/[^0-9A-Za-z.\-]/g, '');
  if (!/^[0-9a-f]{32}$/.test(inst)) return text('err\tbad_id', 400);
  const signed = f.get('s') === '1' ? 1 : 0;
  await env.DB.prepare(
    `INSERT INTO installs (inst, first, last, ver, signed, days) VALUES (?1, ?2, ?2, ?3, ?4, 1)
     ON CONFLICT(inst) DO UPDATE SET days = days + CASE WHEN CAST(?2 AS INTEGER) / 86400000 > CAST(last AS INTEGER) / 86400000 THEN 1 ELSE 0 END,
       last = ?2, ver = ?3, signed = ?4`).bind(inst, now, ver, signed).run();
  if (Math.random() < 0.01) await env.DB.prepare('DELETE FROM installs WHERE last < ?').bind(now - 180 * 86_400_000).run();
  return text('ok');
}

export default {
  async fetch(req, env) {
    const url = new URL(req.url);
    try {
      if (req.method === 'POST' && url.pathname === '/v1/submit') return await submit(req, env);
      if (req.method === 'GET' && url.pathname === '/v1/top') return await top(url, env);
      if (req.method === 'POST' && url.pathname === '/v1/refer') return await refer(req, env);
      if (req.method === 'POST' && url.pathname === '/v1/heart') return await heart(req, env);
      if (req.method === 'POST' && url.pathname === '/v1/link') return await link(req, env);
      if (req.method === 'POST' && url.pathname === '/v1/join') return await join(req, env);
      if (req.method === 'POST' && url.pathname === '/v1/report') return await report(req, env);
      if (req.method === 'POST' && url.pathname === '/v1/friend') return await friend(req, env);
      if (req.method === 'POST' && url.pathname === '/v1/friends') return await friends(req, env);
      if (req.method === 'POST' && url.pathname === '/v1/duel') return await duel(req, env);
      if (req.method === 'POST' && url.pathname === '/v1/share') return await share(req, env);
      if (req.method === 'POST' && url.pathname === '/v1/react') return await react(req, env);
      if (req.method === 'POST' && url.pathname === '/v1/ping') return await ping(req, env);
      if (req.method === 'GET' && url.pathname === '/') return text('Tube360 Ultra rank: ok\n');
      return text('err\tnot_found', 404);
    } catch (e) {
      console.error(e);
      return text('err\tserver', 500);
    }
  },
};
