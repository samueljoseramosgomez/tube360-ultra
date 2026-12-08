// Ranking compartido de Tube360 Ultra: Cloudflare Worker + base D1 (SQLite).
//
//   POST /v1/submit  (formulario) uid, key, name, xp, level, streak, week, wxp, frame, title, v  ->  "ok\t<xp>\t<wxp>"
//   GET  /v1/top?b=week|all&uid=<uid>&n=10                                        ->  texto con tabulaciones:
//        "#\t<jugadores>\t<mi puesto>\t<mis puntos>"  y luego  "<puesto>\t<apodo>\t<nivel>\t<puntos>\t<racha>\t<soy yo 0/1>\t<marco>\t<título>"
//
// Texto plano en vez de JSON: la Xbox 360 lo lee sin un analizador. Privacidad: un id aleatorio y el nombre que el
// jugador elige mostrar (el de su cuenta o un apodo generado); ningún correo ni dato de la consola.
// Antitrampas: la clave secreta de cada consola protege su fila, y la EXP solo puede subir lo que la app da como
// máximo en el tiempo transcurrido (la app tiene topes diarios; aquí el tope es más generoso).

const MAX_PER_DAY = 900;     // EXP máxima por día que acepta el servidor
const MIN_GAP_MS = 30_000;   // un envío cada 30 s por consola
// Nombre de la cuenta (o apodo): letras, números, espacios y . ' - _; hasta 24 caracteres.
const cleanName = (raw, uid) => {
  const n = [...String(raw || '').normalize('NFC').replace(/[^\p{L}\p{N}\p{M} .'_-]/gu, ' ').replace(/\s+/g, ' ').trim()]
    .slice(0, 24).join('').trim();
  return [...n].length >= 3 ? n : 'Player ' + uid.slice(0, 4);
};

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
  const serverWeek = weekOf(Math.floor(now / 86_400_000));
  const hash = await sha256(key);

  const row = await env.DB.prepare('SELECT keyhash, name, frame, title, xp, streak, week, wxp, updated, created FROM players WHERE uid = ?').bind(uid).first();
  if (row && row.keyhash !== hash) return text('err\tbad_key', 403);
  if (row && now - row.updated < MIN_GAP_MS) return text(`ok\t${row.xp}\t${row.wxp}`);

  // Cada jugador empieza el ranking en 0: la EXP que la consola ya tenía al entrar se guarda en `base` y los
  // puntos son xp - base. Así solo cuenta lo ganado desde que entró (y no hace falta un tope para el primer envío).
  const prevXp = row ? row.xp : xp;
  const days = row ? Math.max(0, now - row.updated) / 86_400_000 : 0;
  const allowed = prevXp + Math.ceil(MAX_PER_DAY * Math.max(days, 1 / 24));
  const newXp = row ? Math.max(prevXp, Math.min(xp, allowed)) : xp;
  const gained = newXp - prevXp;
  // Semana: solo cuenta si la consola está en la misma semana que el servidor (UTC); no puede crecer más que el total.
  const prevWxp = row && row.week === serverWeek ? row.wxp : 0;
  const newWxp = week === serverWeek ? Math.max(prevWxp, Math.min(wxp, prevWxp + gained, MAX_PER_DAY * 7, newXp)) : prevWxp;
  const newStreak = row ? Math.min(streak, row.streak + Math.ceil(days) + 1) : Math.min(streak, 3650);
  // Escrituras: si nada cambió (consola abierta en un menú), no se escribe; D1 cobra cada fila e índice escritos.
  if (row && newXp === row.xp && newWxp === row.wxp && serverWeek === row.week && newStreak === row.streak && name === row.name
      && frame === row.frame && title === row.title)
    return text(`ok\t${newXp}\t${newWxp}`);

  await env.DB.prepare(
    `INSERT INTO players (uid, keyhash, name, xp, base, level, streak, week, wxp, frame, title, updated, created)
     VALUES (?1, ?2, ?3, ?4, ?4, ?5, ?6, ?7, ?8, ?10, ?11, ?9, ?9)
     ON CONFLICT(uid) DO UPDATE SET name = excluded.name, xp = excluded.xp, level = excluded.level, streak = excluded.streak,
       week = excluded.week, wxp = excluded.wxp, frame = excluded.frame, title = excluded.title, updated = excluded.updated`
  ).bind(uid, hash, name, newXp, levelOf(newXp), newStreak, serverWeek, newWxp, now, frame, title).run();
  return text(`ok\t${newXp}\t${newWxp}`);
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
    ? 'SELECT uid, name, level, wxp AS score, streak, frame, title FROM players WHERE week = ?1 AND wxp > 0 ORDER BY wxp DESC, updated ASC'
    : 'SELECT uid, name, level, xp - base AS score, streak, frame, title FROM players WHERE xp > base ORDER BY xp - base DESC, updated ASC');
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
  const weekly = url.searchParams.get('b') === 'week';
  const n = int(url.searchParams.get('n') || 10, 1, TOP_MAX);
  const uid = String(url.searchParams.get('uid') || '');
  const wk = weekOf(Math.floor(now / 86_400_000));
  const s = await standings(env, weekly, wk, now);
  let total = s.scores.length, myRank = 0, myScore = 0;
  let rows = s.top.slice(0, n);
  if (/^[0-9a-f]{16}$/.test(uid)) {
    // Una sola fila: los puntos actuales del jugador, que pueden ser más nuevos que la tabla en memoria.
    const me = await env.DB.prepare('SELECT name, xp, base, week, wxp, level, streak, frame, title FROM players WHERE uid = ?').bind(uid).first();
    const mine = me ? (weekly ? (me.week === wk ? me.wxp : 0) : me.xp - me.base) : 0;
    if (mine > 0) {
      myScore = mine;
      myRank = 1 + above(s.scores, mine);
      if (!s.uids.has(uid)) total++;
      // En la lista, el jugador ve sus puntos de ahora y no los de hace unos minutos.
      const self = { uid, name: me.name, level: me.level, score: mine, streak: me.streak, frame: me.frame, title: me.title };
      rows = rows.filter((r) => r.uid !== uid);
      if (myRank <= n) rows.splice(myRank - 1, 0, self);
      rows = rows.slice(0, n);
    }
  }
  const clean = (v) => String(v).replace(/[\t\r\n]/g, ' ');
  const lines = [`#\t${total}\t${myRank}\t${myScore}`];
  rows.forEach((r, i) => lines.push(`${i + 1}\t${clean(r.name)}\t${r.level}\t${r.score}\t${r.streak}\t${r.uid === uid ? 1 : 0}\t${r.frame ?? 0}\t${r.title ?? 0}`));
  return text(lines.join('\n') + '\n');
}

export default {
  async fetch(req, env) {
    const url = new URL(req.url);
    try {
      if (req.method === 'POST' && url.pathname === '/v1/submit') return await submit(req, env);
      if (req.method === 'GET' && url.pathname === '/v1/top') return await top(url, env);
      if (req.method === 'GET' && url.pathname === '/') return text('Tube360 Ultra rank: ok\n');
      return text('err\tnot_found', 404);
    } catch (e) {
      console.error(e);
      return text('err\tserver', 500);
    }
  },
};
