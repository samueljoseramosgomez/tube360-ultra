-- 7.2.0: amigos (solicitud y aceptación) y duelos de 7 días entre amigos.
CREATE TABLE IF NOT EXISTS friends (
  a     TEXT NOT NULL,              -- uid de quien la tiene en su lista
  b     TEXT NOT NULL,              -- uid del otro
  state INTEGER NOT NULL DEFAULT 0, -- 0 solicitud enviada por a, 1 amigos (hay fila en los dos sentidos)
  t     INTEGER NOT NULL,
  PRIMARY KEY (a, b)
);
CREATE INDEX IF NOT EXISTS friends_b ON friends (b, state);
CREATE TABLE IF NOT EXISTS duels (
  a     TEXT NOT NULL,              -- quien retó
  b     TEXT NOT NULL,
  kind  INTEGER NOT NULL,           -- 0 EXP ganada, 1 racha
  start INTEGER NOT NULL,
  ends  INTEGER NOT NULL,
  a0    INTEGER NOT NULL DEFAULT 0, -- EXP de cada uno al empezar
  b0    INTEGER NOT NULL DEFAULT 0,
  done  INTEGER NOT NULL DEFAULT 0,
  av    INTEGER NOT NULL DEFAULT 0, -- resultado final de cada uno
  bv    INTEGER NOT NULL DEFAULT 0
);
CREATE INDEX IF NOT EXISTS duels_a ON duels (a, done);
CREATE INDEX IF NOT EXISTS duels_b ON duels (b, done);
-- Avisos de amigos y duelos, victorias, "no recibir solicitudes" y el conteo anónimo de consolas.
CREATE TABLE IF NOT EXISTS events (
  uid   TEXT NOT NULL,
  t     INTEGER NOT NULL,
  kind  INTEGER NOT NULL,
  other INTEGER NOT NULL DEFAULT 0,
  val   INTEGER NOT NULL DEFAULT 0
);
CREATE INDEX IF NOT EXISTS events_uid ON events (uid, t);
ALTER TABLE players ADD COLUMN dwins INTEGER NOT NULL DEFAULT 0;
ALTER TABLE players ADD COLUMN noreq INTEGER NOT NULL DEFAULT 0;
CREATE TABLE IF NOT EXISTS installs (
  inst   TEXT PRIMARY KEY,   -- número al azar de la instalación (el mismo de los informes de error)
  first  INTEGER NOT NULL,
  last   INTEGER NOT NULL,
  ver    TEXT NOT NULL DEFAULT '',
  signed INTEGER NOT NULL DEFAULT 0,
  days   INTEGER NOT NULL DEFAULT 1
);
CREATE INDEX IF NOT EXISTS installs_last ON installs (last);
