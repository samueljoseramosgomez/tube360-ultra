-- Tube360 Ultra 5.6: vincular varias Xbox a un mismo progreso. Se ejecuta una sola vez en la base existente:
--   wrangler d1 execute tube360-rank --remote --file=migrate-5.6.sql
ALTER TABLE players ADD COLUMN prog TEXT NOT NULL DEFAULT '';
ALTER TABLE players ADD COLUMN pver INTEGER NOT NULL DEFAULT 0;
ALTER TABLE players ADD COLUMN joins TEXT NOT NULL DEFAULT '';
-- Vincular Xbox (5.6): código de 8 caracteres que muestra una Xbox y se escribe en la otra. Caduca en 10 minutos.
-- Guarda la clave de esa Xbox solo hasta que se usa el código (la otra Xbox la recibe para ser el mismo jugador).
CREATE TABLE IF NOT EXISTS links (
  code    TEXT PRIMARY KEY,
  uid     TEXT NOT NULL,
  key     TEXT NOT NULL,
  expires INTEGER NOT NULL
);
-- Intentos fallidos de código de vínculo, por hash de la IP y hora.
CREATE TABLE IF NOT EXISTS tries (
  ip   TEXT NOT NULL,
  hour INTEGER NOT NULL,
  n    INTEGER NOT NULL DEFAULT 0,
  PRIMARY KEY (ip, hour)
);
