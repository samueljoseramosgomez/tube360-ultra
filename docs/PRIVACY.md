# Privacy / Privacidade / Privacidad

Replay 360 Ultra (formerly Tube360 Ultra) talks mainly to two kinds of servers:
**YouTube/Google**, to sign in and play videos, and the **Replay 360 Ultra server**
(`https://tube360-rank.tube360ultra.workers.dev`, a Cloudflare Worker run by the
Replay 360 Ultra maintainer). A few public services are listed below. Nothing is ever sent to the original Tube360 project.
This page lists everything the Replay 360 Ultra server receives.

## English

### What never leaves your console

Your YouTube sign-in tokens, cookies, watch history, searches, library, downloads,
Cast/Nest devices and Wi-Fi details stay on the console. They are only exchanged
with YouTube/Google as needed to use YouTube, never with the Replay 360 Ultra server.

### Other services the app contacts

These are not run by Replay 360 Ultra. Like any website, they see your IP address.

- **GitHub:** update check and download.
- **YT Music** (YouTube/Google), since 9.0: title and artist of the songs on your drives, when their info is searched.
- **SponsorBlock** (`sponsor.ajay.app`): the first characters of a hash of the video ID, not the full ID.
- **Return YouTube Dislike** (`returnyoutubedislikeapi.com`): the video ID.
- **LRCLIB** (`lrclib.net`): title, artist and length of the song, to find its lyrics.
- **Spotify** (`open.spotify.com`) and **Apple Music** (`music.apple.com`), since 9.5.1, only when you bring a playlist: the link you
  paste, to read the name and songs on its public page. No account, no audio. YT Music then gets the title and artist of each song.
- **MusicBrainz**, **Cover Art Archive** and **Wikidata** (`musicbrainz.org`, `coverartarchive.org`, served by
  `archive.org`, and `wikidata.org`), since 9.0: title, artist, album, length and album code of the songs on your
  drives, to complete album, year and cover. Turn the automatic search off in **Settings → YT Music**; the
  **deep info search** only runs when you start it. The app also sends its name, version and project page, as these
  services ask. What is found stays on the console, and your song files are never changed.

### Progress, ranking and profile

When Progress is active, the console sends:

- **your display name**: the name of your signed-in YouTube account, or the name
  you chose in Progress. **It is public**: other players see it in the weekly,
  global, league and friends tops and on your profile;
- a random player ID and a secret key created by the app (the server keeps only a
  hash of the key);
- XP, level, streak, best streak, weekly XP, league, frame and title, videos
  watched and minutes (counts only, never which videos), achievements, which of
  the last 7 days you were active, and hearts received;
- your invite code and who invited you, if anyone;
- if you link another Xbox: your full progress, so the other console can load it.

Other players can see your name, level, streak, frame, title, rank and profile
numbers. Failed link-code attempts are counted per hashed IP address for at most
2 hours, to stop guessing.

This data has **no automatic expiry** while you use the ranking. To have it
deleted, open an
[issue](https://github.com/samueljoseramosgomez/tube360-ultra/issues) with your
ranking name.

### Friends and duels (8.0.0)

- **Requests and friends:** who sent a request to whom, and who are friends.
  Friends see each other's name, level, streak, frame, title and how many days
  since each was last active.
- **Blocks:** who you blocked. The blocked player is not told; their requests and
  challenges just stop reaching you.
- **"Receive friend requests"**: if you turn it off, the server remembers that.
- **Duels:** the two players, kind (XP or streak), start and end, the starting
  scores and the result. Finished duels are deleted **7 days** after they end.
  Your total number of duels won is kept.
- **Recommended videos:** only when you press Recommend in the player and pick a
  friend, the server receives that video's ID and title and who it is for. Only
  that friend sees it. Deleted after **14 days**. Apart from this and the
  playlists below, the server never learns about a video.
- **Playlists you send (9.0):** only when you send one to a friend, the server
  receives its name, the ID, title, artist and length of each song, and who it is
  for. Deleted after **14 days**.
- **Shared playlists (9.5.1):** only when you create or join one, the server stores
  its name, the same song details, who added each song and who is in it (you and
  up to 4 friends). Everyone in the list sees that. It stays until the owner
  deletes the list. Your own music files are never uploaded.
- **Reactions:** who reacted to whom and with which icon. Deleted after **14 days**.
- **Weekly XP:** your friends' app receives your XP of the week, to tell them when
  one passes the other.
- **Friend notifications** (request, accepted, challenge, result) are deleted
  after **14 days**.

Removing a friend deletes the friendship and any duel in progress between you.

### Anonymous usage count (8.0.0)

If **Settings → Reports and usage count** is on, about 20 seconds after the app
starts it sends **once**:

- a random installation number, stored in `stats-id.txt` beside the app. It is not
  taken from the hardware and is not linked to your account, name or player ID;
- the app version;
- whether Progress is active on this console (yes/no).

The server keeps that number with the first and last day it was seen, the version,
the yes/no and how many days it was used. It does **not** store your IP address.
A number not seen for **180 days** is deleted. This is only used to count how many
consoles use the app and which versions they run. With the setting off, nothing is
sent. Deleting `stats-id.txt` gives the console a new number.

### Error reports

Since 7.1.7, error reports are **on by default**. Turn them off in
**Settings → Reports and usage count** (this also stops the usage count), or create
an empty `no-error-reports.txt` file next to `default.xex` before launching.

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

**Since 8.0.3**, reports also say the video mode, connector, output size, whether the
app was opened from the hard disk or USB (never the folder), and whether the Xbox
Guide was open. **Settings → Send a report** sends the same cleaned data when you
ask for it, even if automatic reports are off, plus the problem you picked from the
list. **Settings → Send more specific data** is **off by default**; when on, reports
add up to about 900 log lines, memory use, controller buttons pressed (not in Search
or sign-in) and technical settings such as output and quality. Never your account,
names or searches.

**Where it goes:** `https://tube360-rank.tube360ultra.workers.dev/v1/report`.
Uploads are limited to 64 KiB. The server keeps the fields above (not your IP
address), accepts at most 5 reports a day per installation, and **deletes reports
after 90 days**. Only the Replay 360 Ultra maintainer can read them.

**Receipt code:** after a report is accepted, the console shows a `T360-…` code
for a few seconds. Paste it in an
[issue](https://github.com/samueljoseramosgomez/tube360-ultra/issues) so the
report can be found.

If the network is down, the sanitized report waits in `error-report.json` beside
the app and is retried on the next launch. Reports are sent by `default.xex`, so
they need the launcher from the 7.1.7 zip or later.

**Since 9.0**, if **Music outside the app** cannot start, the app itself sends a
short report with the same switch, address, limits and retention: version, console
model, screen mode, the error code, how much memory was free, whether the app runs
from the hard drive or USB, and which plugins from a short fixed list were loaded.
If you opened the steps window, it also carries what that window checked: system and
DashLaunch version, where `launch.ini` is and the plugin names in it.
No songs, folders or account. If there is no internet it waits in
`fondo-informe.txt` and is deleted if you turn reports off.

### Test versions only

Versions named `-prueba` (test zips, never the published ones) also send technical
data about once a minute to a **separate** server,
`https://replay360-pruebas.tube360ultra.workers.dev/v1/data`: how long videos take to
open, freezes, playback and music errors, quality, frame rate, CPU, GPU and memory
use, the current screen and player panel, how long comments take to load and how many
there are, which kind of task keeps each processor thread busy, the time of each step
when a video opens, network speed, response times and errors by type of request (never
the address), what happened just before a stutter, a few settings (such as language and whether an account is signed in) and
the controller buttons pressed (not while typing or signing in), with the same random
installation ID and cleaning as error reports. Never your account, searches or
titles. The server does not store your IP address and deletes the data after 30 days.
A notice appears each time a test version opens; turn it off in **Settings → Account
and app → Send test data**. It starts off if reports were already off. Published
versions do not contain this code.

### Hosting

The server runs on Cloudflare, which handles the network connection like it does
for any website. Only the Replay 360 Ultra maintainer has access to the database.

## Português

**Nunca sai do console:** tokens e cookies do YouTube, histórico, buscas,
biblioteca, downloads, Cast/Nest e Wi-Fi.

**Outros serviços a que o app se conecta** (não são do Replay 360 Ultra e, como
qualquer site, veem seu IP): **GitHub**, para verificar e baixar atualizações;
**SponsorBlock**, com os primeiros caracteres de uma impressão digital do ID do
vídeo, não o ID completo; **Return YouTube Dislike**, com o ID do vídeo; **LRCLIB**,
com título, artista e duração da música, para a letra; **Spotify** e **Apple Music**,
desde a 9.5.1 e só quando você traz uma playlist, com o link que você cola, para ler o nome e as
músicas da página pública dela, sem conta e sem áudio (depois, **YT Music** recebe título e
artista de cada música); **MusicBrainz**, **Cover Art
Archive** (`archive.org`) e **Wikidata**, desde a 9.0, com título, artista, álbum, duração
e código do disco das músicas dos seus discos, para completar álbum, ano e capa. A busca
automática é desligada em **Configurações → YT Music**; a **busca profunda** só roda quando
você a inicia. O app também envia seu nome, versão e página do projeto, como esses serviços
pedem. O **YT Music** (YouTube/Google) também recebe título e artista nessa busca, desde a 9.0.
O que for encontrado fica no console e seus arquivos não mudam.

**Progresso e ranking:** quando o Progresso está ativo, o console envia o **nome
exibido** (o nome da sua conta do YouTube ou o que você escolheu), que é
**público** nos tops e no seu perfil; um ID de jogador aleatório e uma chave
secreta (o servidor guarda só o hash); EXP, nível, sequência, liga, moldura,
título, quantidade de vídeos e minutos (nunca quais vídeos), conquistas, dias
ativos da última semana, corações, código de convite e, se vincular outro Xbox,
o progresso completo. Não expira sozinho; para apagar, abra um issue com o seu nome
do ranking.

**Amigos e duelos (8.0.0):** pedidos, amizades, bloqueios (o bloqueado não é
avisado), a opção "Receber pedidos de amizade" e os duelos (jogadores, tipo,
datas, placar inicial e resultado; apagados **7 dias** após terminar). Os avisos
de amigos são apagados após **14 dias**. Amigos veem nome, nível, sequência,
moldura, título, EXP da semana e há quantos dias o outro não entra.

**Recomendações e reações (8.0.0):** só quando você aperta Recomendar no player e
escolhe um amigo, o servidor recebe o ID e o título daquele vídeo e para quem é.
Só esse amigo vê. Fora isto e das playlists abaixo, o servidor nunca fica sabendo de um
vídeo. As reações guardam quem reagiu, a quem e com qual ícone. Tudo é apagado após **14 dias**.

**Playlists (9.0 e 9.5.1):** só quando você envia uma a um amigo, o servidor recebe o
nome, o ID, título, artista e duração de cada música e para quem é; apagada após
**14 dias**. Nas playlists compartilhadas, guarda também quem adicionou cada música e quem
participa (você e até 4 amigos); todos eles veem isso e fica até o dono apagar a
lista. Seus próprios arquivos de música nunca são enviados.

**Contagem anônima de uso (8.0.0):** com **Configurações → Relatórios e contagem
de uso** ligado, uma vez por abertura o app envia um número aleatório da
instalação (`stats-id.txt`, sem ligação com a conta ou o hardware), a versão e se
o Progresso está ativo (sim/não). Não guarda o IP; apagado após **180 dias** sem
uso. Desligado, nada é enviado.

**Relatórios de erro:** desde a 7.1.7 vêm **ligados**. Desligue na mesma opção ou
crie um arquivo vazio `no-error-reports.txt` junto do `default.xex`. Só são
enviados depois de uma falha, travamento, início com erro ou queda de energia, na
próxima abertura. Contêm versão, modelo do console, última tela, o erro, uma
categoria, até ~300 linhas de log e um ID aleatório da instalação. Antes de
enviar, o app remove IPs, IDs de vídeo e linhas com conta, login, buscas, tokens,
cookies, Cast/Nest, Wi-Fi ou e-mail. Desde a 8.0.3 dizem também o modo de vídeo, o
conector, o tamanho da saída, se o app abriu do HD ou do USB e se o Guia do Xbox
estava aberto. **Enviar relatório** manda os mesmos dados quando você pede, mesmo com
os automáticos desligados. **Enviar dados mais específicos** vem **desligado**; ligado,
acrescenta até ~900 linhas de log, memória, botões usados (menos na busca e no login) e
ajustes técnicos. No máximo 5 por dia, apagados após
**90 dias**, só o mantenedor lê. O console mostra um código `T360-…` para colar
num issue.

**Desde a 9.0**, se a **Música fora do app** não conseguir iniciar, o próprio app envia
um relatório curto, com a mesma opção, endereço, limites e prazo: versão, modelo do
console, modo de tela, código do erro, memória livre, se o app abriu do HD ou do USB e
quais plugins de uma lista curta e fixa estavam carregados. Se você abriu a janela dos
passos, leva também o que ela verificou: versão do sistema e do DashLaunch, onde está o
`launch.ini` e os nomes dos plugins nele. Sem músicas, pastas nem conta.

## Español

**Nunca sale de la consola:** tokens y cookies de YouTube, historial, búsquedas,
biblioteca, descargas, Cast/Nest y Wi-Fi.

**Otros servicios a los que se conecta la app** (no son de Replay 360 Ultra y, como
cualquier página, ven tu IP): **GitHub**, para buscar y descargar actualizaciones;
**SponsorBlock**, con los primeros caracteres de una huella del ID del video, no el ID
completo; **Return YouTube Dislike**, con el ID del video; **LRCLIB**, con título,
artista y duración de la canción, para la letra; **Spotify** y **Apple Music**, desde la
9.5.1 y solo cuando traes una lista, con el enlace que pegas, para leer el nombre y las
canciones de su página pública, sin cuenta y sin audio (después, **YT Music** recibe el
título y el artista de cada canción); **MusicBrainz**, **Cover Art
Archive** (`archive.org`) y **Wikidata**, desde la 9.0, con título, artista, álbum,
duración y código del disco de las canciones de tus discos, para completar álbum, año y
carátula. La búsqueda automática se apaga en **Configuración → YT Music**; la **búsqueda
profunda** solo funciona cuando tú la empiezas. La app también envía su nombre, versión y
página del proyecto, como piden esos servicios. **YT Music** (YouTube/Google) también recibe título y artista en esa
búsqueda, desde la 9.0. Lo encontrado se queda en la consola y tus
archivos no cambian.

**Progreso y ranking:** con el Progreso activo, la consola envía tu **nombre
visible** (el de tu cuenta de YouTube o el que elegiste), que es **público** en los
tops y en tu perfil; un ID de jugador aleatorio y una clave secreta (el servidor
solo guarda su hash); EXP, nivel, racha, liga, marco, título, cuántos videos y
minutos (nunca cuáles), logros, días activos de la última semana, corazones,
código de invitación y, si vinculas otra Xbox, el progreso completo. No caduca
solo; para borrarlo, abre un issue con tu nombre del ranking.

**Amigos y duelos (8.0.0):** solicitudes, amistades, bloqueos (al bloqueado no se
le avisa), la opción "Recibir solicitudes de amistad" y los duelos (jugadores,
tipo, fechas, marcador inicial y resultado; se borran **7 días** después de
terminar). Los avisos de amigos se borran a los **14 días**. Tus amigos ven tu
nombre, nivel, racha, marco, título, EXP de la semana y cuántos días llevas sin
entrar.

**Recomendaciones y reacciones (8.0.0):** solo cuando pulsas Recomendar en el
reproductor y eliges un amigo, el servidor recibe el ID y el título de ese vídeo y
para quién es. Solo ese amigo lo ve. Aparte de esto y de las playlists de abajo, el
servidor nunca sabe de un vídeo. Las reacciones guardan quién reaccionó, a quién y con
qué icono. Todo se borra a los **14 días**.

**Playlists (9.0 y 9.5.1):** solo cuando le envías una a un amigo, el servidor recibe su
nombre, el ID, título, artista y duración de cada canción y para quién es; se borra a los
**14 días**. En las playlists compartidas guarda también quién agregó cada canción y quién
participa (tú y hasta 4 amigos); todos ellos lo ven y queda hasta que el dueño elimine la
lista. Tus propios archivos de música nunca se suben.

**Conteo anónimo de uso (8.0.0):** con **Configuración → Informes y conteo de uso**
activado, una vez por arranque la app envía un número aleatorio de la instalación
(`stats-id.txt`, sin relación con tu cuenta ni con el hardware), la versión y si el
Progreso está activo (sí/no). No guarda tu IP; se borra tras **180 días** sin uso.
Desactivado, no se envía nada.

**Informes de errores:** desde la 7.1.7 vienen **activados**. Apágalos en la misma
opción o crea un archivo vacío `no-error-reports.txt` junto a `default.xex`. Solo se
envían después de un fallo, cuelgue, arranque con error o corte de luz, la siguiente
vez que abres la app. Incluyen versión, modelo de consola, última pantalla, el
error, una categoría, hasta ~300 líneas del registro y un ID aleatorio de la
instalación. Antes de enviarlo, la app borra IPs, IDs de video y las líneas que
mencionan cuenta, inicio de sesión, búsquedas, tokens, cookies, Cast/Nest, Wi-Fi o
correo. Desde la 8.0.3 dicen también el modo de video, el conector, el tamaño de
salida, si la app se abrió desde el disco duro o USB y si la Guía del Xbox estaba
abierta. **Enviar informe** manda esos mismos datos cuando tú lo pides, aunque los
automáticos estén apagados. **Enviar datos más específicos** viene **apagado**; si lo
enciendes, añade hasta ~900 líneas del registro, memoria, botones pulsados (menos en la
búsqueda y al iniciar sesión) y ajustes técnicos. Como máximo 5 al día, se borran a los **90 días** y solo los lee el
responsable de Replay 360 Ultra. La consola muestra un código `T360-…` para
pegarlo en un issue.

**Desde la 9.0**, si la **Música fuera de la app** no puede activarse, la propia app
envía un informe corto, con la misma opción, dirección, límites y plazo: versión, modelo
de consola, modo de pantalla, código del error, memoria libre, si la app se abrió desde
el disco duro o USB y qué plugins de una lista corta y fija estaban cargados. Si abriste
la ventana de los pasos, lleva también lo que revisó: versión del sistema y de
DashLaunch, dónde está `launch.ini` y los nombres de sus plugins. Sin canciones,
carpetas ni cuenta.
