-- 7.2.0 (segunda parte): recomendaciones de vídeos y reacciones entre amigos.
ALTER TABLE events ADD COLUMN txt TEXT NOT NULL DEFAULT '';
CREATE INDEX IF NOT EXISTS events_other ON events (other, kind, t);
