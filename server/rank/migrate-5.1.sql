-- Tube360 Ultra 5.1: marco y título de cada jugador en el ranking. Se ejecuta una sola vez en la base existente:
--   wrangler d1 execute tube360-rank --remote --file=migrate-5.1.sql
ALTER TABLE players ADD COLUMN frame INTEGER NOT NULL DEFAULT 0;
ALTER TABLE players ADD COLUMN title INTEGER NOT NULL DEFAULT 0;
