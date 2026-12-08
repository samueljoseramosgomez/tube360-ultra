-- Tube360 Ultra 5.2: invitaciones. Se ejecuta una sola vez en la base existente:
--   wrangler d1 execute tube360-rank --remote --file=migrate-5.2.sql
ALTER TABLE players ADD COLUMN code TEXT;
ALTER TABLE players ADD COLUMN ref_by TEXT;
ALTER TABLE players ADD COLUMN refs INTEGER NOT NULL DEFAULT 0;
ALTER TABLE players ADD COLUMN bonus INTEGER NOT NULL DEFAULT 0;
CREATE INDEX IF NOT EXISTS players_code ON players (code);
