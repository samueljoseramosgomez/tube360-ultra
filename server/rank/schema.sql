-- Ranking de Tube360 Ultra (D1 / SQLite). Una fila por consola: id aleatorio, hash de su clave y apodo generado.
CREATE TABLE IF NOT EXISTS players (
  uid     TEXT PRIMARY KEY,
  keyhash TEXT NOT NULL,
  name    TEXT NOT NULL,
  xp      INTEGER NOT NULL DEFAULT 0,
  base    INTEGER NOT NULL DEFAULT 0,  -- EXP que la consola ya tenía al entrar al ranking; los puntos son xp - base
  level   INTEGER NOT NULL DEFAULT 1,
  streak  INTEGER NOT NULL DEFAULT 0,
  week    INTEGER NOT NULL DEFAULT 0,
  wxp     INTEGER NOT NULL DEFAULT 0,
  frame   INTEGER NOT NULL DEFAULT 0,
  title   INTEGER NOT NULL DEFAULT 0,
  code    TEXT,                        -- código de invitación (8 caracteres, sale del uid)
  ref_by  TEXT,                        -- uid de quien lo invitó
  refs    INTEGER NOT NULL DEFAULT 0,  -- amigos que invitó
  bonus   INTEGER NOT NULL DEFAULT 0,  -- EXP de regalo recibida por invitaciones (ya sumada en xp)
  updated INTEGER NOT NULL,
  created INTEGER NOT NULL
);
CREATE INDEX IF NOT EXISTS players_xp ON players (xp DESC);
CREATE INDEX IF NOT EXISTS players_week ON players (week, wxp DESC);
CREATE INDEX IF NOT EXISTS players_code ON players (code);
