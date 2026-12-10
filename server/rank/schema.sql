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
  league  INTEGER NOT NULL DEFAULT 0,  -- liga (5.4): 0 Bronce, 1 Plata, 2 Oro, 3 Diamante, 4 Ultra
  grp     INTEGER NOT NULL DEFAULT 0,  -- grupo de la liga en la semana `week`
  pweek   INTEGER NOT NULL DEFAULT 0,  -- semana, grupo y puntos de la semana anterior (para cerrar el grupo)
  pgrp    INTEGER NOT NULL DEFAULT 0,
  pwxp    INTEGER NOT NULL DEFAULT 0,
  lres    INTEGER NOT NULL DEFAULT 0,  -- resultado de la semana anterior: 1 subió, -1 bajó, 0 se quedó
  videos  INTEGER NOT NULL DEFAULT 0,  -- perfil (5.5.1): vídeos vistos, minutos, mejor racha, logros (bits) y días activos (7 bits)
  minutes INTEGER NOT NULL DEFAULT 0,
  best    INTEGER NOT NULL DEFAULT 0,
  ach     INTEGER NOT NULL DEFAULT 0,
  act     INTEGER NOT NULL DEFAULT 0,
  hearts  INTEGER NOT NULL DEFAULT 0,  -- corazones recibidos (total)
  hbonus  INTEGER NOT NULL DEFAULT 0,  -- EXP de corazones recibida (ya sumada en xp): +100 cada 10
  updated INTEGER NOT NULL,
  created INTEGER NOT NULL
);
CREATE INDEX IF NOT EXISTS players_xp ON players (xp DESC);
CREATE INDEX IF NOT EXISTS players_week ON players (week, wxp DESC);
CREATE INDEX IF NOT EXISTS players_code ON players (code);
CREATE INDEX IF NOT EXISTS players_group ON players (week, grp);
CREATE INDEX IF NOT EXISTS players_pgroup ON players (pweek, pgrp);
CREATE INDEX IF NOT EXISTS players_league ON players (week, league);
-- Corazones (5.5.1): uno por día de cada jugador a cada otro. Las filas de días viejos se borran solas.
CREATE TABLE IF NOT EXISTS hearts (
  giver  TEXT NOT NULL,
  target INTEGER NOT NULL,  -- rowid del jugador que lo recibe
  day    INTEGER NOT NULL,
  PRIMARY KEY (giver, day, target)
);
CREATE INDEX IF NOT EXISTS hearts_day ON hearts (day);
