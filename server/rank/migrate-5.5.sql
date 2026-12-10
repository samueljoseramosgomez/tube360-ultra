-- Tube360 Ultra 5.5.1: perfiles y corazones. Se ejecuta una sola vez en la base existente:
--   wrangler d1 execute tube360-rank --remote --file=migrate-5.5.sql
ALTER TABLE players ADD COLUMN videos INTEGER NOT NULL DEFAULT 0;
ALTER TABLE players ADD COLUMN minutes INTEGER NOT NULL DEFAULT 0;
ALTER TABLE players ADD COLUMN best INTEGER NOT NULL DEFAULT 0;
ALTER TABLE players ADD COLUMN ach INTEGER NOT NULL DEFAULT 0;
ALTER TABLE players ADD COLUMN act INTEGER NOT NULL DEFAULT 0;
ALTER TABLE players ADD COLUMN hearts INTEGER NOT NULL DEFAULT 0;
ALTER TABLE players ADD COLUMN hbonus INTEGER NOT NULL DEFAULT 0;
CREATE TABLE IF NOT EXISTS hearts (
  giver  TEXT NOT NULL,
  target INTEGER NOT NULL,
  day    INTEGER NOT NULL,
  PRIMARY KEY (giver, day, target)
);
CREATE INDEX IF NOT EXISTS hearts_day ON hearts (day);
