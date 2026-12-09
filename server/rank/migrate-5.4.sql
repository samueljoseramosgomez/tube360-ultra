-- Tube360 Ultra 5.4: ligas semanales. Se ejecuta una sola vez en la base existente:
--   wrangler d1 execute tube360-rank --remote --file=migrate-5.4.sql
ALTER TABLE players ADD COLUMN league INTEGER NOT NULL DEFAULT 0;
ALTER TABLE players ADD COLUMN grp INTEGER NOT NULL DEFAULT 0;
ALTER TABLE players ADD COLUMN pweek INTEGER NOT NULL DEFAULT 0;
ALTER TABLE players ADD COLUMN pgrp INTEGER NOT NULL DEFAULT 0;
ALTER TABLE players ADD COLUMN pwxp INTEGER NOT NULL DEFAULT 0;
ALTER TABLE players ADD COLUMN lres INTEGER NOT NULL DEFAULT 0;
CREATE INDEX IF NOT EXISTS players_group ON players (week, grp);
CREATE INDEX IF NOT EXISTS players_pgroup ON players (pweek, pgrp);
CREATE INDEX IF NOT EXISTS players_league ON players (week, league);
