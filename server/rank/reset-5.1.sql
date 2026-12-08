-- Tube360 Ultra 5.1: ranking desde cero. Añade la columna `base` (EXP que la consola tenía al entrar) y vacía
-- la tabla; cada consola vuelve a entrar con 0 puntos en su próximo envío.
--   wrangler d1 execute tube360-rank --remote --file=reset-5.1.sql
ALTER TABLE players ADD COLUMN base INTEGER NOT NULL DEFAULT 0;
DELETE FROM players;
