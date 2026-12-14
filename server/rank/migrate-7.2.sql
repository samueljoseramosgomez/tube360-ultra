-- 7.2: informes de errores de la app (los lee solo el dueño, con wrangler d1 execute).
CREATE TABLE IF NOT EXISTS reports (
  code     TEXT PRIMARY KEY,        -- T360-XXXXXXXX, el que ve el usuario en la pantalla
  t        INTEGER NOT NULL,        -- fecha en ms
  inst     TEXT NOT NULL,           -- id aleatorio de la instalación (no sale de la consola)
  version  TEXT NOT NULL,
  build    TEXT NOT NULL,
  category TEXT NOT NULL,
  screen   TEXT NOT NULL,
  error    TEXT NOT NULL,
  hardware TEXT NOT NULL,
  log      TEXT NOT NULL
);
CREATE INDEX IF NOT EXISTS reports_t ON reports(t);
CREATE INDEX IF NOT EXISTS reports_inst ON reports(inst, t);
