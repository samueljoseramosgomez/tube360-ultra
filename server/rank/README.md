# Servidor del ranking de Tube360 Ultra

Tabla semanal y top global compartidos entre todas las consolas. Es un Cloudflare Worker con una base D1 (SQLite). El plan gratuito alcanza de sobra: 100 000 peticiones al día y 5 millones de lecturas.

## Qué guarda

Por cada consola guarda:

- un id aleatorio;
- el hash de una clave secreta, generada por la app y guardada en `progress.txt`;
- un apodo generado al azar (por ejemplo, «Zorro Veloz 42»);
- la EXP, el nivel, la racha y la EXP de la semana.
- el resumen del perfil: vídeos vistos, minutos, mejor racha, logros y días activos de la semana;
- los corazones recibidos. Cada jugador puede dar uno al día a cada otro, y como mucho 10 al día. Cada 10 corazones recibidos suman +100 EXP.

No guarda nada de la cuenta de YouTube ni de la consola.

### Protección contra trampas

- La clave protege la fila: otra consola no puede pisarla.
- La EXP solo puede subir 900 al día como máximo. La app da mucho menos, porque tiene topes diarios.
- La EXP semanal no puede crecer más que la total.

## Publicarlo (una sola vez)

1. Crea una cuenta gratis en <https://dash.cloudflare.com/sign-up>.
2. Instala Wrangler e inicia sesión. Se abre el navegador para autorizarlo.
   ```powershell
   npm install -g wrangler
   ```
   ```powershell
   wrangler login
   ```
3. Crea la base de datos:
   ```powershell
   wrangler d1 create tube360-rank
   ```
   Copia el `database_id` que muestra el comando y pégalo en `wrangler.toml`, en lugar de `PON_AQUI_EL_ID_DE_LA_BASE`.
4. Crea la tabla:
   ```powershell
   wrangler d1 execute tube360-rank --remote --file=schema.sql
   ```
5. Publica el Worker:
   ```powershell
   wrangler deploy
   ```
   El comando muestra la dirección, por ejemplo `https://tube360-rank.TU-SUBDOMINIO.workers.dev`. Si la abres en el navegador, debe responder `Tube360 Ultra rank: ok`.
6. Escribe esa dirección en `updates/rank-url.txt` del repositorio y súbelo a GitHub. La app la lee de ahí. Así se puede cambiar de servidor sin publicar otra versión.

Mientras ese archivo no exista, las pestañas Semana y Top global muestran «El ranking aún no está disponible». La EXP, la racha y los objetos funcionan igual sin servidor.

## Actualizar a perfiles y corazones (5.5.1)

Se hace una vez, antes de publicar el Worker nuevo:
```powershell
wrangler d1 execute tube360-rank --remote --file=migrate-5.5.sql
```
```powershell
wrangler deploy
```
Las consolas con versiones anteriores siguen funcionando: no envían el perfil e ignoran los campos nuevos.

## Actualizar a Xbox vinculadas (5.6)

```powershell
wrangler d1 execute tube360-rank --remote --file=migrate-5.6.sql
```
```powershell
wrangler deploy
```
Solo las Xbox vinculadas guardan su progreso completo en el servidor (unos 2–3 KB por jugador). El código para vincular dura 10 minutos y se borra al usarlo.

## Probar en local

Hace falta Node.js 22 o superior:

```powershell
node test.mjs
```

## Probar con una consola o PC concreta

Pon la dirección en un archivo `rank-url.txt` junto a `default.xex`. Este archivo tiene prioridad sobre el de GitHub.

## Informes de errores (7.1.7)

Si la app se cierra de golpe o no arranca, la próxima vez que se abre el lanzador envía un informe limpio a `POST /v1/report`. Antes de enviarlo borra IPs, ids de vídeo, nombres y tokens. El usuario ve en pantalla un código `T360-XXXXXXXX` que puede pegar en un issue. Como mucho 5 informes al día por consola, y se borran a los 90 días. Se apaga en **Configuración → Informes de errores** o con un archivo `no-error-reports.txt` junto a `default.xex`.

Activarlo, una sola vez:
```powershell
wrangler d1 execute tube360-rank --remote --file=migrate-7.2.sql
```
```powershell
wrangler deploy
```

Leer los últimos informes (solo tú, con tu sesión de wrangler):
```powershell
wrangler d1 execute tube360-rank --remote --command "SELECT code, datetime(t/1000,'unixepoch') AS fecha, version, category, screen, error FROM reports ORDER BY t DESC LIMIT 20"
```
Ver uno completo, con su registro:
```powershell
wrangler d1 execute tube360-rank --remote --command "SELECT * FROM reports WHERE code = 'T360-XXXXXXXX'"
```
