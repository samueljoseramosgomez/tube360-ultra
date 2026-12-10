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
  ach2    INTEGER NOT NULL DEFAULT 0,  -- logros de la 5.7.1 (bit = índice - 27)
  act     INTEGER NOT NULL DEFAULT 0,
  hearts  INTEGER NOT NULL DEFAULT 0,  -- corazones recibidos (total)
  hbonus  INTEGER NOT NULL DEFAULT 0,  -- EXP de corazones recibida (ya sumada en xp): +100 cada 10
  prog    TEXT NOT NULL DEFAULT '',    -- 5.6: progreso completo de las Xbox vinculadas (texto clave=valor); vacío si no hay
  pver    INTEGER NOT NULL DEFAULT 0,  -- 5.6: versión de prog (sube en cada cambio)
  joins   TEXT NOT NULL DEFAULT '',    -- 5.6: cuándo entró cada Xbox vinculada (ms, separados por comas; solo los últimos 30 días)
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
-- Vincular Xbox (5.6): código de 8 caracteres que muestra una Xbox y se escribe en la otra. Caduca en 10 minutos.
-- Guarda la clave de esa Xbox solo hasta que se usa el código (la otra Xbox la recibe para ser el mismo jugador).
CREATE TABLE IF NOT EXISTS links (
  code    TEXT PRIMARY KEY,
  uid     TEXT NOT NULL,
  key     TEXT NOT NULL,
  expires INTEGER NOT NULL
);
-- Intentos fallidos de código de vínculo (5.6), por hash de la IP y hora. Solo se guardan la hora en curso y la anterior.
CREATE TABLE IF NOT EXISTS tries (
  ip   TEXT NOT NULL,
  hour INTEGER NOT NULL,
  n    INTEGER NOT NULL DEFAULT 0,
  PRIMARY KEY (ip, hour)
);
