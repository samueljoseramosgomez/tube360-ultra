# Error reports / Relatórios de erro / Informes de errores

## English

Since 7.1.7, Tube360 Ultra error reports are **on by default**. Turn them off in
**Settings → Error reports**, or create an empty `no-error-reports.txt` file next
to `default.xex` before launching.

**When:** only after a crash, hang, failed start or sudden power loss. A normal
exit sends nothing. On the next launch, `default.xex` sends one report before it
opens the app.

**What is sent:** app version and build, console model/board as already known by
the boot logs, the last screen, the error or last startup checkpoint, a category
(`crash`, `startup`, `network`, `youtube` or `other`), up to about 300 recent log
lines, and a random installation ID created by the app (not taken from the
hardware). Before sending, the app removes IPv4/IPv6 addresses, video IDs, long
identifiers, and whole lines that mention accounts, logins, searches, tokens,
cookies, Cast/Nest devices, Wi-Fi, e-mail or user folders. It never reads your
account, history, library or Cast files.

**Where it goes:** `https://tube360-rank.tube360ultra.workers.dev/v1/report`, the
Tube360 Ultra server (a Cloudflare Worker). Reports are **never** sent to the
original Tube360 project. Uploads are limited to 64 KiB. The server keeps the
fields above (not your IP address), accepts at most 5 reports a day per
installation, and **deletes reports after 90 days**. Only the Tube360 Ultra
maintainer can read them.

**Receipt code:** after a report is accepted, the console shows a `T360-…` code
for a few seconds. Paste it in an
[issue](https://github.com/samueljoseramosgomez/tube360-ultra/issues) so the
report can be found.

If the network is down, the sanitized report waits in `error-report.json` beside
the app and is retried on the next launch. Reports are sent by `default.xex`, so
they need the launcher from the 7.1.7 zip or later.

## Português

Desde a 7.1.7, os relatórios de erro do Tube360 Ultra vêm **ligados**. Desligue
em **Configurações → Relatórios de erro** ou crie um arquivo vazio
`no-error-reports.txt` junto do `default.xex`.

Só são enviados depois de uma falha, travamento, início com erro ou queda de
energia, na próxima abertura. Contêm versão, modelo do console, última tela, o
erro, uma categoria, até ~300 linhas de log e um ID aleatório da instalação. Antes
de enviar, o app remove IPs, IDs de vídeo e linhas com conta, login, buscas,
tokens, cookies, Cast/Nest, Wi-Fi ou e-mail. Vão **só** para o servidor do
Tube360 Ultra (nunca para o projeto original), no máximo 5 por dia, e são
apagados após **90 dias**. Só o mantenedor do Tube360 Ultra lê. O console mostra
um código `T360-…` para colar num issue.

## Español

Desde la 7.1.7, los informes de errores de Tube360 Ultra vienen **activados**.
Apágalos en **Configuración → Informes de errores** o crea un archivo vacío
`no-error-reports.txt` junto a `default.xex`.

Solo se envían después de un fallo, cuelgue, arranque con error o corte de luz,
la siguiente vez que abres la app. Incluyen versión, modelo de consola, última
pantalla, el error, una categoría, hasta ~300 líneas del registro y un ID
aleatorio de la instalación. Antes de enviarlo, la app borra IPs, IDs de video y
las líneas que mencionan cuenta, inicio de sesión, búsquedas, tokens, cookies,
Cast/Nest, Wi-Fi o correo. Van **solo** al servidor de Tube360 Ultra (nunca al
proyecto original), como máximo 5 al día, y se borran a los **90 días**. Solo
los lee el responsable de Tube360 Ultra. La consola muestra un código `T360-…`
para pegarlo en un issue.
