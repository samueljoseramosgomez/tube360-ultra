#pragma once
#include <cstddef>
#include <cstdio>
#include <string>

namespace i18n {
enum class Lang { EN, PT, ES, AR, Count };
inline const char* code(Lang lang) { return lang == Lang::AR ? "ar" : lang == Lang::PT ? "pt" : lang == Lang::ES ? "es" : "en"; }

inline Lang language(const std::string& code) { return code == "ar" ? Lang::AR : code == "pt" ? Lang::PT : code == "es" ? Lang::ES : Lang::EN; }
inline Lang cycle(Lang lang, int direction) { return Lang((int(lang)+direction+int(Lang::Count))%int(Lang::Count)); }

inline std::string shortDate(const std::string& iso, Lang lang) {
  int year, month, day;
  if (iso.size() != 10 || std::sscanf(iso.c_str(), "%4d-%2d-%2d", &year, &month, &day) != 3 ||
      month < 1 || month > 12 || day < 1 || day > 31) return iso;
  static const char* const months[][12] = {
    {"Jan","Feb","Mar","Apr","May","Jun","Jul","Aug","Sep","Oct","Nov","Dec"},
    {"jan","fev","mar","abr","mai","jun","jul","ago","set","out","nov","dez"},
    {"ene","feb","mar","abr","may","jun","jul","ago","sep","oct","nov","dic"},
    {"يناير","فبراير","مارس","أبريل","مايو","يونيو","يوليو","أغسطس","سبتمبر","أكتوبر","نوفمبر","ديسمبر"}
  };
  char date[32];
  if (lang != Lang::EN) std::snprintf(date, sizeof(date), "%d %s %d", day, months[lang == Lang::AR ? 3 : lang == Lang::ES ? 2 : 1][month-1], year);
  else std::snprintf(date, sizeof(date), "%s %d, %d", months[0][month-1], day, year);
  return date;
}

// Texto do app. Títulos, nomes e metadados do servidor continuam sendo dados.
#define TUBE360_TEXT(X) \
  X(None, "", "", "") \
  X(LauncherOpening, "Replay 360 – opening…", "Replay 360 – abrindo…", "Replay 360 – abriendo…") \
  X(UpdateAvailable, "Update · ", "Atualização · ", "Actualización · ") \
  X(Updates, "App updates", "Atualizações do app", "Actualizaciones de la app") \
  X(UpdateInstalled, "Installed · ", "Instalada · ", "Instalada · ") \
  X(UpdateCurrent, "No newer signed version found. X checks again.", "Nenhuma versão assinada mais recente encontrada. X verifica de novo.", "No se encontró una versión firmada más reciente. X vuelve a comprobar.") \
  X(UpdateChecking, "Checking for signed updates…", "Verificando atualizações assinadas…", "Buscando actualizaciones firmadas…") \
  X(UpdateCheckFailed, "Could not verify updates. X tries again.", "Não foi possível verificar atualizações. X tenta de novo.", "No se pudieron verificar las actualizaciones. X reintenta.") \
  X(UpdateDownload, "Update", "Atualizar", "Actualizar") \
  X(UpdateDownloading, "Downloading and checking…", "Baixando e conferindo…", "Descargando y verificando…") \
  X(UpdateNextStart, "The update will be installed the next time you open Replay 360.", "A atualização será instalada na próxima abertura do Replay 360.", "La actualización se instalará la próxima vez que abras Replay 360.") \
  X(YourVideos, "Your videos", "Seus vídeos", "Tus vídeos")   X(NoUploads, "No uploads yet. Videos you upload to your own channel, private and unlisted included, appear here.", "Nenhum envio ainda. Os vídeos que você envia ao seu canal, inclusive os privados e não listados, aparecem aqui.", "Aún no hay subidas. Los vídeos que subes a tu propio canal, incluidos los privados y no listados, aparecen aquí.") \
  X(TextNormal, "Normal", "Normal", "Normal")   X(TextLarge, "Large", "Grande", "Grande")   X(TextLarger, "Larger", "Maior", "Más grande") \
  X(SettingVolume, "Video volume", "Volume do vídeo", "Volumen del vídeo")   X(VolumeHelp, "Volume of videos and music on the TV, in steps of 5. Left and right change it. 100% is the volume the video comes with.", "Volume dos vídeos e da música na TV, em passos de 5. Esquerda e direita mudam. 100% é o volume original do vídeo.", "Volumen de los vídeos y la música en la TV, en pasos de 5. Izquierda y derecha lo cambian. 100% es el volumen original del vídeo.")   X(QuitTitle, "Exit Replay 360?", "Sair do Replay 360?", "¿Salir de Replay 360?")   X(AnswerYes, "Yes, exit", "Sim, sair", "Sí, salir")   X(AnswerNo, "No", "Não", "No") \
  X(SettingFps, "Frame rate", "Quadros por segundo", "Fotogramas por segundo")   X(FpsHelp, "How many frames per second the interface draws. 60 is the smoothest; 45 is a middle ground; 30 frees the console for video and runs cooler. 75 is an unapproved beta.", "Quantos quadros por segundo a interface desenha. 60 é o mais fluido; 45 é um meio-termo; 30 libera o console para o vídeo e esquenta menos. 75 é um beta não aprovado.", "Cuántos fotogramas por segundo dibuja la interfaz. 60 es lo más fluido; 45 es un punto medio; 30 libera la consola para el video y se calienta menos. 75 es una beta no aprobada.")   X(FpsHelpXbox, "How many frames per second the interface draws. 60 is the smoothest; 45 is a middle ground; 30 frees the console for video and runs cooler.", "Quantos quadros por segundo a interface desenha. 60 é o mais fluido; 45 é um meio-termo; 30 libera o console para o vídeo e esquenta menos.", "Cuántos fotogramas por segundo dibuja la interfaz. 60 es lo más fluido; 45 es un punto medio; 30 libera la consola para el video y se calienta menos.") \
  X(UpdateLater, "Not now", "Agora não", "Ahora no")   X(UpdateNews, "What's new", "Novidades", "Novedades")   X(UpdateSeeAll, "See all", "Ver tudo", "Ver todo")   X(UpdateSeeLess, "See less", "Ver menos", "Ver menos")   X(UpdateStepDownload, "Download", "Baixar", "Descargar")   X(UpdateStepVerify, "Verify signature", "Verificar assinatura", "Verificar firma")   X(UpdateStepSave, "Save", "Salvar", "Guardar")   X(UpdateStepInstall, "Install on reopen", "Instalar ao reabrir", "Instalar al reabrir")   X(UpdateSigned, "Signed", "Assinada", "Firmada")   X(UpdateVerifying, "Verifying the signature…", "Verificando a assinatura…", "Verificando la firma…")   X(UpdateCancelAsk, "Cancel the download?", "Cancelar o download?", "¿Cancelar la descarga?")   X(UpdateKeep, "Keep downloading", "Continuar baixando", "Seguir descargando")   X(UpdateCancelYes, "Yes, cancel", "Sim, cancelar", "Sí, cancelar")   X(UpdateGotIt, "Got it", "Entendi", "Entendido")   X(UpdateRetry, "Try again", "Tentar de novo", "Intentar de nuevo")   X(UpdateCheckAgain, "Check again", "Verificar de novo", "Buscar de nuevo")   X(UpdateUpToDate, "You're up to date", "Tudo em dia", "Estás al día")   X(UpdateNewTitle, "New version available", "Nova versão disponível", "Nueva versión disponible")   X(UpdateReadyTitle, "Ready to install", "Pronta para instalar", "Lista para instalar")   X(UpdateErrorTitle, "Update failed", "Falha na atualização", "Error al actualizar")   X(UpdateOfflineTitle, "No connection", "Sem conexão", "Sin conexión")   X(UpdateCheckingTitle, "Looking for updates", "Procurando atualizações", "Buscando actualizaciones")   X(UpdateDownloadingTitle, "Downloading", "Baixando", "Descargando") \
  X(UpdateRestartNow, "Restart now", "Reiniciar agora", "Reiniciar ahora")   X(UpdateRestartHint, "Replay 360 closes and opens again with the new version.", "O Replay 360 fecha e abre de novo já na versão nova.", "Replay 360 se cierra y vuelve a abrir con la versión nueva.")   X(UpdateRestarting, "Restarting…", "Reiniciando…", "Reiniciando…")   X(UpdateSaving, "Saving the update on the console…", "Guardando a atualização no console…", "Guardando la actualización en la consola…")   X(UpdateCloseApp, "Close Replay 360", "Fechar o Replay 360", "Cerrar Replay 360")   X(UpdateReopenNote, "Close Replay 360 and open it again yourself so the new version is installed.", "Feche o Replay 360 e abra de novo você mesmo para instalar a versão nova.", "Cierra Replay 360 y vuelve a abrirlo tú mismo para que se instale la nueva versión.")   X(UpdateClosing, "Closing Replay 360… Open it again to finish the update.", "Fechando o Replay 360… Abra de novo para concluir a atualização.", "Cerrando Replay 360… Vuelve a abrirlo para terminar la actualización.")   X(ThanksTitle, "Thanks for updating!", "Obrigado por atualizar!", "¡Gracias por actualizar!")   X(ThanksVersion, "You now have version", "Agora você tem a versão", "Ya tienes la versión")   X(ThanksGo, "Let's go", "Vamos lá", "¡A disfrutar!")   X(ThanksConfetti, "More confetti", "Mais confete", "Más confeti")   X(Fps75Title, "Beta · Not recommended", "Beta · Não recomendado", "Beta · No recomendado")   X(Fps75Line, "Not approved, beta phase, not recommended. The Xbox 360 sends 60 Hz to the TV, so you will see at most 60; the console works harder and can overheat.", "Não aprovado, fase beta, não recomendado. O Xbox 360 envia 60 Hz para a TV, então você verá no máximo 60; o console trabalha mais e pode superaquecer.", "No aprobado, fase beta, no recomendable. La Xbox 360 envía 60 Hz al televisor, así que verás como máximo 60; la consola trabaja más y puede sobrecalentarse.")   X(UpdateVersionsWord, "versions", "versões", "versiones")   X(Fps75Toast, "75 fps beta: watch the console temperature", "75 fps beta: fique de olho na temperatura do console", "75 fps beta: vigila la temperatura de la consola") \
  X(UpdateReady, "Update ready · reopen Replay 360", "Atualização pronta · reabra o Replay 360", "Actualización lista · vuelve a abrir Replay 360") \
  X(UpdateFailed, "Could not verify or save the update. Try again.", "Não foi possível conferir ou salvar. Tente novamente.", "No se pudo verificar o guardar la actualización. Inténtalo de nuevo.") \
  X(UpdateSetup, "Install the complete app package once to enable automatic updates.", "Instale o pacote completo uma vez para ativar as atualizações.", "Instala el paquete completo una vez para activar las actualizaciones.") \
  X(ServerOriginal, "Server · original", "Servidor · original", "Servidor · original") \
  X(ServerConverted, "Server · converted", "Servidor · convertido", "Servidor · convertido") \
  X(ConsoleVideoError, "Could not open the YouTube stream on this console.", "O console não conseguiu abrir o fluxo do YouTube.", "No se pudo abrir el video de YouTube en esta consola.") \
  X(Console, "Console", "Console", "Consola") \
  X(ServerMode, "Server", "Servidor", "Servidor") \
  X(Automatic, "Automatic", "Automático", "Automático") \
  X(Video720Fast, "720p · 60 fps", "720p · 60 fps", "720p · 60 fps") \
  X(Video1080Detail, "1080p · 30 fps", "1080p · 30 fps", "1080p · 30 fps") \
  X(VideoAdjusted, "Adjusted to keep playback smooth", "Ajustado para manter a reprodução fluida", "Ajustado para mantener una reproducción fluida") \
  X(DisplayOutput, "TV output", "Saída da TV", "Salida de TV") \
  X(Display1080Help, "For native 1080p, select 1080p (progressive) in Xbox Display Settings and use HDMI.", "Para 1080p nativo, selecione 1080p progressivo no painel do Xbox e use HDMI.", "Para 1080p nativo, selecciona 1080p progresivo en la configuración de pantalla de Xbox y usa HDMI.") \
  X(SafeOutputHelp, "This video mode keeps the current output. Picture fit and text size remain available.", "Este modo de vídeo mantém a saída atual. Ajustar a imagem e o texto continua disponível.", "Este modo de vídeo mantiene la salida actual. El ajuste de imagen y texto sigue disponible.") \
  X(AudioTrack, "Audio", "Áudio", "Audio") \
  X(AudioPreference, "Audio preference", "Preferência de áudio", "Preferencia de audio") \
  X(AudioAlwaysOriginal, "Always original", "Sempre o original", "Siempre original") \
  X(AudioInterface, "Interface language when available", "Idioma da interface quando houver", "Idioma de la interfaz, si está disponible") \
  X(AudioOriginal, "Original", "Original", "Original") \
  X(AudioAutoDub, "automatically dubbed", "dublado automaticamente", "doblaje automático") \
  X(AudioDub, "dubbed", "dublado", "doblado") \
  X(AudioEnglish, "English", "inglês", "inglés") \
  X(AudioPortuguese, "Portuguese", "português", "portugués") \
  X(AudioSpanish, "Spanish", "espanhol", "español") \
  X(AudioFrench, "French", "francês", "francés") \
  X(AudioGerman, "German", "alemão", "alemán") \
  X(AudioJapanese, "Japanese", "japonês", "japonés") \
  X(AudioUnknown, "Audio track", "Faixa de áudio", "Pista de audio") \
  X(Home, "Home", "Início", "Inicio") \
  X(Search, "Search", "Buscar", "Buscar") \
  X(Phone, "Phone", "Celular", "Teléfono") \
  X(Settings, "Settings", "Configurações", "Configuración") \
  X(SponsorBlock, "SponsorBlock", "SponsorBlock", "SponsorBlock") \
  X(SponsorOff, "Off", "Desligado", "Desactivado") \
  X(SponsorButton, "Skip button", "Botão \"Pular\"", "Botón \"Saltar\"") \
  X(SponsorAuto, "Skip automatically (default)", "Pular sozinho (padrão)", "Saltar automáticamente (predeterminado)") \
  X(SponsorWarning, "Segments are marked by the community and may be wrong.", "Os trechos são marcados pela comunidade e podem errar.", "Los segmentos los marca la comunidad y pueden contener errores.") \
  X(SponsorCredit, "Segments: SponsorBlock, sponsor.ajay.app", "Trechos: SponsorBlock, sponsor.ajay.app", "Segmentos: SponsorBlock, sponsor.ajay.app") \
  X(SponsorCategories, "Segments to skip", "Trechos para pular", "Segmentos para saltar") \
  X(SponsorMode, "Mode", "Modo", "Modo") \
  X(SponsorToggle, "On / off", "Liga / desliga", "Activar / desactivar") \
  X(SponsorCatSponsor, "Sponsor", "Patrocínio", "Patrocinio") \
  X(SponsorCatSelfpromo, "Self-promotion", "Autopromoção", "Autopromoción") \
  X(SponsorCatInteraction, "Subscribe reminder", "Lembrete de inscrição", "Recordatorio de suscripción") \
  X(SponsorCatIntro, "Intro", "Vinheta", "Intro") \
  X(SponsorCatOutro, "Outro / credits", "Encerramento", "Cierre / créditos") \
  X(SponsorCatPreview, "Preview / recap", "Prévia / resumo", "Avance / resumen") \
  X(SponsorCatHook, "Hook / greeting", "Gancho / saudação", "Gancho / saludo") \
  X(SponsorCatFiller, "Filler / tangent", "Enrolação", "Relleno / divagación") \
  X(SponsorCatMusic, "Non-music part", "Trecho sem música", "Parte sin música") \
  X(SponsorSkip, "Skip segment", "Pular trecho", "Saltar segmento") \
  X(SponsorSkipped, "Segment skipped", "Trecho pulado", "Segmento saltado") \
  X(SponsorUndo, "Go back", "Voltar", "Volver") \
  X(Exit, "Exit", "Sair", "Salir") \
  X(All, "All", "Tudo", "Todo") \
  X(ForYou, "For you", "Para você", "Para ti") \
  X(Subscriptions, "Subscriptions", "Inscrições", "Suscripciones") \
  X(ContinueWatching, "Continue watching", "Continuar assistindo", "Seguir viendo") \
  X(WatchLater, "Watch later", "Assistir mais tarde", "Ver más tarde") \
  X(Music, "Music", "Música", "Música") \
  X(Football, "Football", "Futebol", "Fútbol") \
  X(Games, "Games", "Games", "Videojuegos") \
  X(Podcasts, "Podcasts", "Podcasts", "Podcasts") \
  X(News, "News", "Notícias", "Noticias") \
  X(MusicQuery, "popular music hits", "músicas brasileiras mais tocadas", "éxitos de música en español") \
  X(FootballQuery, "football match highlights", "melhores momentos futebol brasileiro", "resúmenes de partidos de fútbol") \
  X(GamesQuery, "gameplay gaming", "gameplay pt br", "videojuegos en español") \
  X(PodcastsQuery, "podcast highlights", "cortes podcast", "fragmentos de podcasts en español") \
  X(NewsQuery, "today world news", "notícias de hoje brasil", "noticias de hoy") \
  X(Keyboard1, "abcdefghij", "abcdefghij", "abcdefghij") \
  X(Keyboard2, "klmnopqrst", "klmnopqrst", "klmnopqrst") \
  X(Keyboard3, "uvwxyz&-'.", "uvwxyzç-'.", "uvwxyzñ-'.") \
  X(Keyboard4, "1234567890", "1234567890", "1234567890") \
  X(Refresh, "Refresh", "Atualizar", "Actualizar") \
  X(Refreshing, "Finding new videos…", "Buscando vídeos novos…", "Buscando videos nuevos…") \
  X(LoadingVideos, "Loading videos…", "Carregando vídeos…", "Cargando videos…") \
  X(ServerUnavailable, "Could not reach the server", "Não deu para falar com o servidor", "No se pudo conectar con el servidor") \
  X(NoResponse, "No response from the server", "Sem resposta do servidor", "El servidor no responde") \
  X(ClockWrong, "Set the console date and time", "Acerte a data e a hora do console", "Ajusta la fecha y la hora de la consola") \
  X(ConsoleClock, "Console clock: ", "Relógio do console: ", "Reloj de la consola: ") \
  X(TLSFailed, "Secure connection failed. Check for app updates.", "Falha na conexão segura. Confira as atualizações do app.", "Falló la conexión segura. Busca actualizaciones de la app.") \
  X(DNSFailed, "DNS failed. Check your network DNS settings.", "Falha no DNS. Confira o DNS nas configurações de rede.", "Falló el DNS. Revisa el DNS en los ajustes de red.") \
  X(NetworkFailed, "No connection. Check your cable or Wi-Fi.", "Sem conexão. Confira o cabo ou Wi-Fi.", "Sin conexión. Revisa el cable o Wi-Fi.") \
  X(YouTubeRefused, "YouTube refused the request. Try again later.", "YouTube recusou o pedido. Tente mais tarde.", "YouTube rechazó la solicitud. Inténtalo más tarde.") \
  X(StartupTitle, "Replay 360 could not start", "Replay 360 não conseguiu iniciar", "Replay 360 no pudo iniciar") \
  X(StartupSDL, "Controller or audio initialization failed.", "Falha ao iniciar o controle ou áudio.", "Falló el inicio del mando o audio.") \
  X(StartupVideo, "Video or GPU initialization failed.", "Falha ao iniciar o vídeo ou GPU.", "Falló el inicio del vídeo o GPU.") \
  X(StartupFonts, "Missing or invalid fonts:", "Fontes ausentes ou inválidas:", "Fuentes ausentes o no válidas:") \
  X(StartupCopy, "Extract the complete app folder again. Keep all eight fonts beside default.xex and tube360.xex.", "Extraia a pasta completa do app de novo. Mantenha as oito fontes junto de default.xex e tube360.xex.", "Extrae de nuevo la carpeta completa. Deja las ocho fuentes junto a default.xex y tube360.xex.") \
  X(StartupRetry, "Restart the console and try again. If it persists, copy the complete app folder again.", "Reinicie o console e tente de novo. Se persistir, copie a pasta completa do app outra vez.", "Reinicia la consola y reintenta. Si persiste, copia de nuevo la carpeta completa de la app.") \
  X(StartupFolder, "App folder is not writable.", "Não é possível gravar na pasta do app.", "No se puede escribir en la carpeta de la app.") \
  X(StartupStorage, "Free storage space and check the app folder permissions.", "Libere espaço e confira as permissões da pasta do app.", "Libera espacio y revisa los permisos de la carpeta de la app.") \
  X(StartupLaunch, "Could not open tube360.xex.", "Não foi possível abrir tube360.xex.", "No se pudo abrir tube360.xex.") \
  X(StartupTimeout, "The app did not start within 20 seconds.", "O app não iniciou em 20 segundos.", "La app no inició en 20 segundos.") \
  X(StartupExit, "Exit", "Sair", "Salir") \
  X(SeekTarget, "Seek to ", "Ir para ", "Ir a ") \
  X(BadResponse, "Could not load this list", "Não deu para carregar esta lista", "No se pudo cargar esta lista") \
  X(RetryServer, "Start the server and press X to try again.", "Ligue o servidor e aperte X para tentar de novo.", "Inicia el servidor y presiona X para volver a intentarlo.") \
  X(Empty, "Nothing found.", "Nada encontrado.", "No se encontraron resultados.") \
  X(PageError, "Could not load more videos. Press X to refresh.", "Não deu para carregar mais vídeos. Aperte X para atualizar.", "No se pudieron cargar más videos. Presiona X para actualizar.") \
  X(Live, "LIVE", "AO VIVO", "EN VIVO") \
  X(PhonePrefix, "Phone: ", "Celular: ", "Teléfono: ") \
  X(AccountPrefix, "Account: ", "Conta: ", "Cuenta: ") \
  X(SearchPrompt, "What do you want to watch?", "O que você quer assistir?", "¿Qué quieres ver?") \
  X(RecentSearches, "Recent searches", "Buscas recentes", "Búsquedas recientes") \
  X(RecentEmpty, "Your searches will appear here.", "O que você buscar aparece aqui.", "Tus búsquedas aparecerán aquí.") \
  X(Type, "Type", "Digitar", "Escribir") \
  X(Delete, "Delete", "Apagar", "Borrar") \
  X(Space, "Space", "Espaço", "Espacio") \
  X(Back, "Back", "Voltar", "Volver") \
  X(Close, "Close", "Fechar", "Cerrar") \
  X(Resume, "Resume", "Continuar", "Continuar") \
  X(Pause, "Pause", "Pausar", "Pausar") \
  X(Original, "original", "original", "original") \
  X(Converted, "converted", "convertido", "convertido") \
  X(Q720, "720p", "720p", "720p") \
  X(Q480, "480p", "480p", "480p") \
  X(Q360, "360p", "360p", "360p") \
  X(QualityPrefix, "Quality: ", "Qualidade: ", "Calidad: ") \
  X(Video480, "480p", "480p", "480p") \
  X(Video360, "360p", "360p", "360p") \
  X(Video240, "240p", "240p", "240p") \
  X(Video144, "144p", "144p", "144p") \
  X(ManualQualityHelp, "Manual quality stays fixed. Automatic profiles adapt to playback.", "A qualidade manual fica fixa. Os perfis automáticos se adaptam à reprodução.", "La calidad manual queda fija. Los perfiles automáticos se adaptan a la reproducción.") \
  X(ManualQualityPressure, "This quality is struggling. Choose a lower quality or Automatic.", "Esta qualidade está travando. Escolha uma menor ou Automático.", "Esta calidad se está trabando. Elige una menor o Automático.") \
  X(ManualQualityMissing, "This quality is unavailable. Open Quality to choose another.", "Esta qualidade não está disponível. Abra Qualidade e escolha outra.", "Esta calidad no está disponible. Abre Calidad y elige otra.") \
  X(ManualQualityFailed, "Could not keep this quality. Open Quality to choose another.", "Não foi possível manter esta qualidade. Abra Qualidade e escolha outra.", "No se pudo mantener esta calidad. Abre Calidad y elige otra.") \
  X(SoundPrefix, "Sound: ", "Som: ", "Sonido: ") \
  X(TV, "TV", "TV", "TV") \
  X(Nest, "Nest", "Nest", "Nest") \
  X(SyncPrefix, "Speaker sync: ", "Sincronia da caixa: ", "Sincronización del altavoz: ") \
  X(Milliseconds, " ms", " ms", " ms") \
  X(TenSeconds, "10 s", "10 s", "10 s") \
  X(OneMinute, "1 min", "1 min", "1 min") \
  X(SpeakerFallback, "Speaker did not respond: using TV sound (X to retry)", "A caixa não respondeu: som na TV (X tenta de novo)", "El altavoz no responde: sonido en la TV (X para reintentar)") \
  X(RequestingVideo, "Requesting video from the server…", "Pedindo o vídeo ao servidor…", "Solicitando el video al servidor…") \
  X(Loading, "Loading…", "Carregando…", "Cargando…") \
  X(VideoFailed, "Could not play this video", "Não deu para tocar este vídeo", "No se pudo reproducir este video") \
  X(VideoOpenError, "The server could not open this video", "O servidor não conseguiu abrir este vídeo", "El servidor no pudo abrir este video") \
  X(VideoClosed, "The server closed the video connection", "O servidor fechou a conexão do vídeo", "El servidor cerró la conexión del video") \
  X(Rate, "Rate", "Avaliar", "Calificar") \
  X(Comments, "Comments", "Comentários", "Comentarios") \
  X(CommentsEmpty, "Comments are unavailable for this video.", "Comentários indisponíveis para este vídeo.", "Los comentarios no están disponibles para este video.") \
  X(CommentsFailed, "Could not load comments. Press A to retry.", "Não deu para carregar comentários. Aperte A para tentar de novo.", "No se pudieron cargar los comentarios. Presiona A para reintentar.") \
  X(CommentsMore, "More comments", "Mais comentários", "Más comentarios") \
  X(CommentsTop, "Top", "Mais relevantes", "Más relevantes") \
  X(CommentsNewest, "Newest", "Mais recentes", "Más recientes") \
  X(CommentsSort, "Sort", "Ordem", "Orden") \
  X(CommentPinned, "Pinned", "Fixado", "Fijado") \
  X(CommentHearted, "by creator", "do criador", "del autor") \
  X(CommentReplies, "replies", "respostas", "respuestas") \
  X(CommentHideReplies, "Hide replies", "Ocultar respostas", "Ocultar respuestas") \
  X(CommentShowReplies, "View replies", "Ver respostas", "Ver respuestas") \
  X(Scroll, "Scroll", "Rolar", "Desplazar") \
  X(PlaybackSpeed, "Playback speed", "Velocidade", "Velocidad de reproducción") \
  X(SpeedLive, "Unavailable during live broadcasts", "Indisponível em transmissões ao vivo", "No disponible en transmisiones en vivo") \
  X(SpeedTV, "Changed speed: sound on the TV.", "Velocidade alterada: som na TV.", "Velocidad cambiada: sonido en la TV.") \
  X(QualityNow, "now ", "agora ", "ahora ") \
  X(QualityLoad, "Load on the Xbox (est.)", "Carga no Xbox (estim.)", "Carga en la Xbox (estim.)") \
  X(QualityData, "Data per hour (approx.)", "Dados por hora (aprox.)", "Datos por hora (aprox.)") \
  X(QualityChanging, "Switching to ", "Mudando para ", "Cambiando a ") \
  X(LevelHigh, "High", "Alta", "Alta") \
  X(LevelMedium, "Medium", "Média", "Media") \
  X(LevelLow, "Low", "Baixa", "Baja") \
  X(SpeedNormal, "Normal", "Normal", "Normal") \
  X(SpeedSlower, "Slower", "Mais lento", "Más lento") \
  X(SpeedFaster, "Faster", "Mais rápido", "Más rápido") \
  X(SpeedVideoLasts, "This video: ", "Este vídeo: ", "Este video: ") \
  X(SpeedSave, "you save ", "economiza ", "ahorras ") \
  X(SpeedNest, "Select 1x to use the speaker.", "Selecione 1x para usar a caixa.", "Selecciona 1x para usar el altavoz.") \
  X(RepeatVideo, "Repeat video", "Repetir vídeo", "Repetir video") \
  X(RepeatOn, "On", "Ligado", "Activado") \
  X(RepeatOff, "Off", "Desligado", "Desactivado") \
  X(DislikeEstimate, "Estimate · returnyoutubedislike.com", "Estimativa · returnyoutubedislike.com", "Estimación · returnyoutubedislike.com") \
  X(Members, "Members", "Membros", "Miembros") \
  X(Member, "Member", "Membro", "Miembro") \
  X(RateTitle, "Rate this video", "Avaliar este vídeo", "Calificar este video") \
  X(Like, "Like", "Gostei", "Me gusta") \
  X(Dislike, "Dislike", "Não gostei", "No me gusta") \
  X(Liked, "You liked this video", "Você marcou que gostou", "Marcaste que te gusta este video") \
  X(Disliked, "You disliked this video", "Você marcou que não gostou", "Marcaste que no te gusta este video") \
  X(RatingRemoved, "Rating removed", "Avaliação removida", "Calificación eliminada") \
  X(RateFailed, "Could not save your rating", "Não deu para salvar a avaliação", "No se pudo guardar tu calificación") \
  X(RateSignIn, "Sign in to YouTube in Settings to rate videos", "Conecte sua conta do YouTube nas configurações para avaliar", "Inicia sesión en YouTube desde Configuración para calificar") \
  X(UpNextIn, "Up next in ", "A seguir em ", "A continuación en ") \
  X(WatchNow, "Watch now", "Assistir agora", "Ver ahora") \
  X(DownloadAfterVideo, "starts when you pause or leave the video", "começa ao pausar ou sair do vídeo", "empieza al pausar o salir del video") \
  X(DownloadAlready, "Already downloaded: plays from the disk", "Já baixado: toca do disco", "Ya descargado: se reproduce desde el disco") \
  X(Downloads, "Downloads", "Downloads", "Descargas") \
  X(DownloadVideo, "Download video", "Baixar vídeo", "Descargar video") \
  X(DownloadCancel, "Cancel download", "Cancelar download", "Cancelar descarga") \
  X(DownloadDelete, "Delete download", "Apagar download", "Borrar descarga") \
  X(DownloadRetry, "Retry download", "Tentar baixar de novo", "Reintentar descarga") \
  X(DownloadQueued, "Added to Downloads (Home)", "Adicionado aos Downloads (Início)", "Agregado a Descargas (Inicio)") \
  X(DownloadRemoved, "Download deleted", "Download apagado", "Descarga borrada") \
  X(DownloadFull, "Download list is full (60)", "A lista de downloads está cheia (60)", "La lista de descargas está llena (60)") \
  X(DownloadWaiting, "Queued", "Na fila", "En cola") \
  X(DownloadPaused, "Paused while a video plays", "Pausado enquanto um vídeo toca", "En pausa mientras suena un video") \
  X(DownloadActive, "Downloading ", "Baixando ", "Descargando ") \
  X(DownloadDone, "Downloaded", "Baixado", "Descargado") \
  X(DownloadFailed, "Failed", "Falhou", "Falló") \
  X(DownloadNoSpace, "no space or cannot write", "sem espaço ou sem permissão", "sin espacio o sin permiso") \
  X(DownloadTooLarge, "video too large", "vídeo grande demais", "video demasiado grande") \
  X(DownloadUnavailable, "not available", "indisponível", "no disponible") \
  X(DownloadNetwork, "network", "rede", "red") \
  X(UpNext, "Up next", "A seguir", "A continuación") \
  X(NextIn, "in ", "em ", "en ") \
  X(NextPaused, "paused", "pausado", "en pausa") \
  X(NextPausedHint, "Countdown paused · take your time", "Contagem pausada · escolha com calma", "Cuenta pausada · elige con calma") \
  X(NextMore, "Also up next", "Também a seguir", "También a continuación") \
  X(ShelfChannel, "From the channel", "Do canal", "Del canal") \
  X(ShelfRelated, "Related", "Relacionados", "Relacionados") \
  X(ShelfEmpty, "Nothing here yet.", "Nada aqui ainda.", "Nada por aquí todavía.") \
  X(ShelfTabs, "Tabs", "Abas", "Pestañas") \
  X(ShelfHide, "Hide", "Ocultar", "Ocultar") \
  X(ShortsStep, "Previous / next Short", "Short anterior / seguinte", "Short anterior / siguiente") \
  X(NextChoose, "Choose", "Escolher", "Elegir") \
  X(NextReplay, "Replay", "Repetir", "Repetir") \
  X(VideoMembers, "This video is only for channel members", "Este vídeo é só para membros do canal", "Este video es exclusivo para miembros del canal") \
  X(VideoPrivate, "This video is private", "Este vídeo é privado", "Este video es privado") \
  X(VideoAge, "YouTube asks to confirm your age for this video", "O YouTube pede confirmação de idade para este vídeo", "YouTube solicita confirmar tu edad para ver este video") \
  X(VideoGone, "This video is no longer available on YouTube", "Este vídeo não está mais disponível no YouTube", "Este video ya no está disponible en YouTube") \
  X(SpeakerError, "The speaker could not start playback", "A caixa não conseguiu começar a tocar", "El altavoz no pudo iniciar la reproducción") \
  X(PhoneRequest, "Requested from your phone", "Pedido do celular", "Solicitado desde tu teléfono") \
  X(PhoneConnected, "Phone connected: ", "Celular conectado: ", "Teléfono conectado: ") \
  X(PhoneLinkedTitle, "Phone connected", "Celular conectado", "Teléfono conectado") \
  X(PhoneSearchLinked, "Phone connected: type your search on it", "Celular conectado: digite a busca nele", "Teléfono conectado: escribe tu búsqueda en él") \
  X(PhoneDisconnected, "Phone disconnected", "O celular desconectou", "El teléfono se desconectó") \
  X(PhoneUpdated, "Phone connection updated", "Conexão do celular atualizada", "Conexión del teléfono actualizada") \
  X(CastTitle, "Cast from your phone", "Transmitir do celular", "Transmitir desde tu teléfono") \
  X(CastChoose, "In the YouTube app, tap Cast and choose ", "No app do YouTube, toque em Transmitir e escolha ", "En la app de YouTube, toca Transmitir y elige ") \
  X(CastPath, "Or: your profile > Settings > Watch on TV > Enter TV code", "Ou: sua foto > Configurações > Assistir na TV > Inserir código da TV", "O bien: tu perfil > Configuración > Ver en TV > Ingresar código de TV") \
  X(CastOffline, "Cast is unavailable. Check the network connection.", "Transmitir indisponível. Verifique a conexão de rede.", "Transmitir no está disponible. Revisa la conexión de red.") \
  X(CastLoading, "Getting the TV code…", "Buscando o código…", "Obteniendo el código de TV…") \
  X(CastRemember, "The code changes every 5 minutes. Pair once and your phone remembers this TV.", "O código muda a cada 5 minutos. Pareie uma vez e o celular lembra desta TV.", "El código cambia cada 5 minutos. Vincula tu teléfono una vez para recordar esta TV.") \
  X(NoPhone, "No phone connected yet.", "Nenhum celular conectado ainda.", "Todavía no hay un teléfono conectado.") \
  X(ServerOffline, "The server is offline right now.", "Sem conexão com o servidor agora.", "El servidor está desconectado.") \
  X(SearchSpeakers, "Find speakers", "Procurar alto-falantes", "Buscar altavoces") \
  X(SpeakerSearchHelp, "Choose a speaker on your local network.", "Escolha um alto-falante na sua rede local.", "Elige un altavoz en tu red local.") \
  X(SpeakerSearching, "Searching your network...", "Procurando na sua rede...", "Buscando en tu red...") \
  X(SpeakerNone, "None (TV sound)", "Nenhum (som na TV)", "Ninguno (sonido en la TV)") \
  X(SpeakerEmpty, "No speakers found. Check that they are on the same network.", "Nenhum alto-falante encontrado. Confira se está na mesma rede.", "No se encontraron altavoces. Comprueba que estén en la misma red.") \
  X(SpeakerNetworkError, "Could not read the local network. Check the console connection.", "Não deu para ler a rede local. Confira a conexão do console.", "No se pudo leer la red local. Comprueba la conexión de la consola.") \
  X(SpeakerIncomplete, "Search incomplete. Try again to find all speakers.", "Busca incompleta. Tente novamente para encontrar todos os alto-falantes.", "Búsqueda incompleta. Intenta de nuevo para encontrar todos los altavoces.") \
  X(SpeakerCancelled, "Search cancelled", "Busca cancelada", "Búsqueda cancelada") \
  X(SpeakerSelected, "Selected", "Selecionado", "Seleccionado") \
  X(SpeakerSearchAgain, "Search again", "Procurar de novo", "Buscar de nuevo") \
  X(SpeakerChoose, "Select", "Escolher", "Elegir") \
  X(SettingsIntro, "Make yourself at home.", "Do seu jeito, no seu console.", "A tu gusto, en tu consola.") \
  X(YouTubeAccount, "YouTube account", "Conta do YouTube", "Cuenta de YouTube") \
  X(VideosPerRow, "Videos per row", "Vídeos por linha", "Videos por fila") \
  X(DefaultQuality, "Default quality", "Qualidade padrão", "Calidad predeterminada") \
  X(Sound, "Sound", "Som", "Sonido") \
  X(SpeakerSync, "Speaker sync", "Sincronia da caixa", "Sincronización del altavoz") \
  X(SleepTimer, "Sleep timer", "Timer de desligar", "Temporizador de apagado") \
  X(SleepTogether, "Also turn off", "Desligar junto", "Apagar también") \
  X(SleepOff, "Off", "Desligado", "Desactivado") \
  X(SleepEnd, "At end of video", "No fim do vídeo", "Al terminar el video") \
  X(SleepXbox, "Xbox only", "Só o Xbox", "Solo Xbox") \
  X(SleepNotebook, "Xbox and notebook", "Xbox e notebook", "Xbox y computadora") \
  X(SleepTVHelp, "Samsung TV turns off automatically with 'No Signal Power Off' enabled.", "A TV Samsung desliga sozinha se 'Desligamento sem sinal' estiver ligado.", "La TV Samsung se apaga sola si activas el apagado por falta de señal.") \
  X(SleepWarning, "Shutting down in ", "Desligando em ", "Se apagará en ") \
  X(SleepSeconds, " s", " s", " s") \
  X(SleepAdd, "+15 min", "+15 min", "+15 min") \
  X(SleepShuttingDown, "Shutting down…", "Desligando…", "Apagando…") \
  X(SleepError, "Could not update sleep timer. Try again.", "Não deu para alterar o timer. Tente de novo.", "No se pudo cambiar el temporizador. Inténtalo de nuevo.") \
  X(SleepApply, "Apply", "Aplicar", "Aplicar") \
  X(SleepSubtitle, "The Xbox turns itself off when time runs out", "O Xbox desliga sozinho quando o tempo acabar", "La Xbox se apagará sola cuando termine el tiempo") \
  X(SleepRemaining, "left", "restantes", "quedan") \
  X(SleepEndShort, "End", "Fim", "Fin") \
  X(SleepEndShort2, "of video", "do vídeo", "del video") \
  X(SleepHour, "hour", "hora", "hora") \
  X(SleepHours, "hours", "horas", "horas") \
  X(SleepMinutesUnit, "min", "min", "min") \
  X(SleepChipOff, "Off", "Desligado", "Apagado") \
  X(SleepActiveAt, "Active · turns off at ", "Ativo · desliga às ", "Activo · se apaga a las ") \
  X(SleepActive, "Active", "Ativo", "Activo") \
  X(SleepAtEnd, "Turns off when this video ends", "Desliga quando este vídeo acabar", "Se apaga al terminar este video") \
  X(SleepCancelHint, "Apply to cancel the timer", "Aplique para cancelar o timer", "Aplica para cancelar el temporizador") \
  X(SleepStaysOn, "The Xbox stays on", "O Xbox continua ligado", "La Xbox seguirá encendida") \
  X(SleepAtTime, "Turns off at ", "Desliga às ", "Se apagará a las ") \
  X(SleepIn, "Turns off in ", "Desliga em ", "Se apagará en ") \
  X(SleepApplied, "Applied", "Aplicado", "Aplicado") \
  X(SleepCancelled, "Sleep timer cancelled", "Timer cancelado", "Temporizador cancelado") \
  X(PlayerOptions, "Options", "Opções", "Opciones") \
  X(PlayerTimeline, "Timeline", "Trilha do vídeo", "Barra de reproducción") \
  X(PlayerQuality, "Quality", "Qualidade", "Calidad") \
  X(PlayerChannel, "Go to channel", "Ir para o canal", "Ir al canal") \
  X(PlayerPaused, "Paused", "Pausado", "En pausa") \
  X(PlayerSeekWait, "Seeking is available after the video starts", "Você pode pular depois que o vídeo começar", "Podrás avanzar cuando comience el video") \
  X(PlayerLiveSeek, "Live broadcast: seeking is unavailable", "Transmissão ao vivo: não dá para pular", "No se puede avanzar en esta transmisión en vivo") \
  X(Captions, "Captions", "Legendas", "Subtítulos") \
  X(CaptionsOn, "On", "Ligadas", "Activados") \
  X(CaptionsOff, "Off", "Desligadas", "Desactivados") \
  X(CaptionsAuto, "Automatic", "Automáticas", "Automáticos") \
  X(CaptionsManual, "Creator captions", "Do criador", "Del creador") \
  X(CaptionsLoading, "Finding captions…", "Buscando legendas…", "Buscando subtítulos…") \
  X(CaptionsNone, "This video has no captions", "Este vídeo não oferece legendas", "Este video no tiene subtítulos") \
  X(CaptionsLiveNone, "YouTube has no captions for this live broadcast", "O YouTube não oferece legendas nesta live", "YouTube no ofrece subtítulos para esta transmisión") \
  X(CaptionsFailed, "Could not load captions. Press A to retry.", "Não deu para carregar legendas. Aperte A para tentar de novo.", "No se pudieron cargar los subtítulos. Presiona A para reintentar.") \
  X(CaptionsLanguage, "Caption language", "Idioma das legendas", "Idioma de los subtítulos") \
  X(PlayerAlsoOff, "Also turn off", "Também desligar", "Apagar también") \
  X(PlayerTimerOn, "Active", "Ativo", "Activo") \
  X(CaptionsLiveClock, "Captions for this broadcast are unavailable in the player", "As legendas desta live estão indisponíveis no player", "Los subtítulos de esta transmisión no están disponibles en el reproductor") \
  X(Spanish, "Español", "Español", "Español") \
  X(LargeText, "Text size", "Tamanho do texto", "Tamaño del texto") \
  X(Enabled, "Enabled", "Ativado", "Activado") \
  X(LargeTextHelp, "Normal, Large or Larger. Large and Larger also show fewer columns. SD TVs use at least Large.", "Normal, Grande ou Maior. Grande e Maior também mostram menos colunas. TVs SD usam pelo menos Grande.", "Normal, Grande o Más grande. Grande y Más grande también muestran menos columnas. Las TV SD usan al menos Grande.") \
  X(VideoFit, "Picture size", "Tamanho da imagem", "Tamaño de imagen") \
  X(VideoFitLetterbox, "Fit (letterbox)", "Ajustar (faixas)", "Ajustar (con bandas)") \
  X(VideoFitFill, "Fill (crop)", "Preencher (cortar)", "Llenar (recortar)") \
  X(DisplaySDHelp, "480i/p follows Xbox Display Settings. SD keeps a safe TV margin.", "480i/p segue o painel do Xbox. SD reserva margem segura na TV.", "480i/p sigue la pantalla de Xbox. SD deja un margen seguro en la TV.") \
  X(Two, "2 (4:3)", "2 (4:3)", "2 (4:3)") \
  X(Language, "Language", "Idioma", "Idioma") \
  X(English, "English", "English", "English") \
  X(KeyboardToggle, "Arabic / Latin", "Árabe / Latim", "Árabe / Latín") \
  X(ArabicFontMissing, "Arabic fonts missing. Copy noto-sans-arabic-300/400/600/700.ttf beside default.xex and tube360.xex.", "Fontes árabes ausentes. Copie noto-sans-arabic-300/400/600/700.ttf junto de default.xex e tube360.xex.", "Faltan fuentes árabes. Copia noto-sans-arabic-300/400/600/700.ttf junto a default.xex y tube360.xex.") \
  X(Arabic, "العربية", "العربية", "العربية") \
  X(Portuguese, "Português", "Português", "Português") \
  X(SignedOut, "Signed out", "Desconectado", "Sesión cerrada") \
  X(SignInAction, "Press A to sign in", "A para conectar", "Presiona A para iniciar sesión") \
  X(SignOutAction, "Press A to sign out", "A para desconectar", "Presiona A para cerrar sesión") \
  X(SignedInAs, "Connected as ", "Conectado como ", "Conectado como ") \
  X(Pending, "Waiting for sign-in", "Aguardando login", "Esperando el inicio de sesión") \
  X(SavedAutomatically, "Changes are saved automatically. Based on Tube360 by Pedro Henrique Quadro (Revive360).", "As mudanças são salvas automaticamente. Baseado no Tube360 de Pedro Henrique Quadro (Revive360).", "Los cambios se guardan automáticamente. Basado en Tube360 de Pedro Henrique Quadro (Revive360).") \
  X(SaveFailed, "Could not save settings on this device", "Não deu para salvar as configurações neste dispositivo", "No se pudo guardar la configuración en este dispositivo") \
  X(NoSpeaker, "No speaker configured on the server", "Nenhuma caixa configurada no servidor", "No hay un altavoz configurado en el servidor") \
  X(SpeakerChecking, "Checking for a speaker…", "Procurando uma caixa…", "Buscando un altavoz…") \
  X(SyncHelp, "Adjust in steps of 40 ms. Positive values advance the picture.", "Ajuste em passos de 40 ms. Valores positivos adiantam a imagem.", "Ajusta en pasos de 40 ms. Los valores positivos adelantan la imagen.") \
  X(ChooseRow, "Select", "Escolher", "Seleccionar") \
  X(ChangeValue, "Change", "Alterar", "Cambiar") \
  X(Open, "Open", "Abrir", "Abrir") \
  X(Three, "3", "3", "3") \
  X(Four, "4", "4", "4") \
  X(SignInTitle, "Sign in to YouTube", "Conectar ao YouTube", "Iniciar sesión en YouTube") \
  X(SignInStep, "On your phone or computer, open", "No celular ou computador, abra", "En tu teléfono o computadora, abre") \
  X(DeviceURL, "google.com/device", "google.com/device", "google.com/device") \
  X(EnterCode, "Enter this code", "Digite este código", "Ingresa este código")   X(SignInScan, "Or scan it with your phone", "Ou escaneie com o celular", "O escanéalo con el móvil") \
  X(LoginWaiting, "Waiting for Google confirmation…", "Aguardando a confirmação do Google…", "Esperando la confirmación de Google…") \
  X(LoginExpired, "Code expired. Press A to get a new one.", "O código expirou. Aperte A para gerar outro.", "El código venció. Presiona A para obtener otro.") \
  X(AccountError, "Could not update your account. Press A to retry.", "Não deu para atualizar a conta. Aperte A para tentar de novo.", "No se pudo actualizar la cuenta. Presiona A para reintentar.") \
  X(AccountUnavailable, "Account unavailable. Press A to retry.", "Conta indisponível. Aperte A para tentar de novo.", "Cuenta no disponible. Presiona A para reintentar.") \
  X(AccountsTitle, "Accounts", "Contas", "Cuentas") \
  X(AccountsInUse, "In use", "Em uso", "En uso") \
  X(AccountsAdd, "Add account", "Adicionar conta", "Agregar cuenta") \
  X(AccountsUse, "Use", "Usar", "Usar") \
  X(AccountsRemove, "Remove", "Remover", "Eliminar") \
  X(AccountsRemoveTitle, "Remove this account from the console?", "Remover esta conta do console?", "¿Eliminar esta cuenta de la consola?") \
  X(AccountsRemoveBody, "It is signed out here. You can add it again anytime.", "A sessão dela é encerrada aqui. Você pode adicioná-la de novo quando quiser.", "Se cierra su sesión aquí. Puedes volver a agregarla cuando quieras.") \
  X(AccountsRemoved, "Account removed", "Conta removida", "Cuenta eliminada") \
  X(AccountsFull, "Up to 6 accounts", "Até 6 contas", "Hasta 6 cuentas") \
  X(AccountsNow, "Now using ", "Agora usando ", "Ahora usas ") \
  X(MusicDays, "%d days", "%d dias", "%d días") \
  X(MusicCombo, "Combo x%d", "Combo x%d", "Combo x%d") \
  X(MusicMixToday, "Today's mix", "Mix de hoje", "Tu mezcla de hoy") \
  X(MusicMix0, "Neon night", "Noite neon", "Noche de neón") \
  X(MusicMix1, "Slow Sunday", "Domingo lento", "Domingo lento") \
  X(MusicMix2, "Full energy", "Energia total", "Energía total") \
  X(MusicMix3, "Deep focus", "Foco total", "Para concentrarte") \
  X(MusicMix4, "Road trip", "Pé na estrada", "De viaje") \
  X(MusicMix5, "Good morning", "Bom dia", "Buenos días") \
  X(MusicMixRenew, "New in %d h", "Renova em %d h", "Se renueva en %d h") \
  X(MusicDiscover, "Discover", "Descobrir", "Modo Descubrir") \
  X(MusicQuiz, "Guess the song", "Adivinhe a música", "Adivina la canción") \
  X(MusicQuizStreak, "Streak %d", "Sequência %d", "Racha %d") \
  X(MusicRadio, "Endless radio", "Rádio sem fim", "Radio sin fin") \
  X(MusicTopTitle, "Your Top 5 this week", "Seu Top 5 da semana", "Tu Top 5 de la semana") \
  X(MusicTopEnds, "Closes in %d d", "Fecha em %d d", "Se cierra en %d d") \
  X(MusicTopEmpty, "Listen to songs this week to build your Top 5", "Ouça músicas esta semana para montar seu Top 5", "Escucha canciones esta semana para armar tu Top 5") \
  X(MusicPlays, "%d plays", "%d vezes", "%d veces") \
  X(MusicNewEntry, "NEW", "NOVO", "NUEVO") \
  X(MusicAlbum, "Artist album", "Álbum de artistas", "Álbum de artistas") \
  X(MusicAlbumSub, "5 songs = 1 sticker", "5 músicas = 1 figurinha", "5 canciones = 1 pegatina") \
  X(MusicListReady, "Your list is ready!", "Sua lista está pronta!", "¡Tu lista está lista!") \
  X(MusicPlayNow, "Play now", "Ouvir agora", "Escuchar ahora") \
  X(MusicNoSongs, "No songs yet: wait for Music to load", "Ainda sem músicas: espere a Música carregar", "Aún no hay canciones: espera a que cargue Música") \
  X(MusicLike, "Like", "Curtir", "Me gusta") \
  X(MusicSkip, "Next", "Próxima", "Siguiente") \
  X(MusicAnswer, "Answer", "Responder", "Responder") \
  X(MusicRight, "Correct!", "Certo!", "¡Correcto!") \
  X(MusicWrong, "Not this time", "Não foi desta vez", "No era esa") \
  X(MusicTimeUp, "Time's up", "Tempo esgotado", "Se acabó el tiempo") \
  X(MusicQuizAsk, "Which song is playing?", "Qual música está tocando?", "¿Qué canción suena?") \
  X(MusicListen, "Listen", "Ouvir", "Escuchar") \
  X(MusicStickerGot, "New sticker: ", "Nova figurinha: ", "Nueva pegatina: ") \
  X(MusicComboUp, "Listening combo x%d", "Combo de escuta x%d", "Combo de escucha x%d") \
  X(MusicDiscovered, "Your discoveries", "Suas descobertas", "Tus descubiertas") \
  X(MusicXpCombo, "Listening combo", "Combo de escuta", "Combo de escucha") \
  X(MusicComboMax, "Combo x%d · max: triple EXP", "Combo x%d · máximo: EXP tripla", "Combo x%d · máximo: EXP triple") \
  X(MusicComboNext, "Combo x%d · %d more songs for x%d", "Combo x%d · mais %d músicas para x%d", "Combo x%d · %d canciones más para x%d") \
  X(MusicRingMin, "of %d min", "de %d min", "de %d min") \
  X(MusicRingSongs, "of %d songs", "de %d músicas", "de %d canciones") \
  X(MusicRingArtists, "of %d artists", "de %d artistas", "de %d artistas") \
  X(MusicRingToday, "today's challenge", "desafio de hoje", "reto de hoy") \
  X(MusicOtherMix, "Another mix", "Outro mix", "Otra mezcla") \
  X(MusicMixDesc, "A radio made from what you played most this week", "Uma rádio feita com o que você mais ouviu esta semana", "Una radio hecha con lo que más escuchaste esta semana") \
  X(MusicDiscoverDesc, "15 seconds of each song. A like, X next. 5 favorites = new list.", "15 segundos de cada música. A curtir, X próxima. 5 favoritas = lista nova.", "15 segundos de cada canción. A me gusta, X siguiente. 5 favoritas = lista nueva.") \
  X(MusicQuizDesc, "A clip plays: pick the title within 10 s. Answer streak = more EXP.", "Toca um trecho: escolha o título em 10 s. Sequência de acertos = mais EXP.", "Suena un fragmento: elige el título antes de 10 s. Racha de aciertos = más EXP.") \
  X(MusicRadioDesc, "Your favorite artist and the music never stops. Every hour adds EXP.", "Seu artista favorito e a música não acaba. Cada hora soma EXP.", "Tu artista favorito y la música no se acaba. Cada hora suma EXP.") \
  X(MusicXp30, "+30 EXP", "+30 EXP", "+30 EXP") \
  X(MusicXpHit, "+5 EXP per hit", "+5 EXP por acerto", "+5 EXP por acierto") \
  X(MusicXpHour, "+20 EXP per hour", "+20 EXP por hora", "+20 EXP por hora") \
  X(MusicAlbumCount, "%d of %d", "%d de %d", "%d de %d") \
  X(MusicStickerOk, "%s: sticker collected", "%s: figurinha conquistada", "%s: pegatina conseguida") \
  X(MusicStickerTip, "%s: %d more songs for the sticker", "%s: mais %d músicas para a figurinha", "%s: escucha %d canciones más para la pegatina") \
  X(MusicStickerSecret, "Secret artist: keep listening to new music", "Artista secreto: continue ouvindo música nova", "Artista secreto: sigue escuchando música nueva") \
  X(MusicTopAlbum, "Top 5 & Album", "Top 5 e Álbum", "Top 5 y Álbum") \
  X(MusicGuestSave, "Sign in to save your XP", "Entre para salvar sua EXP", "Inicia sesión para guardar tu EXP") \
  X(MusicForYouNow, "For you now", "Para você agora", "Para ti ahora") \
  X(MusicWeekly, "Weekly challenges", "Desafios da semana", "Retos de la semana") \
  X(MusicWeeklySub, "%d of 4 done · %d days left", "%d de 4 completos · faltam %d dias", "%d de 4 completos · quedan %d días") \
  X(MusicWeeklyEnds, "Ends Sunday · %d days left", "Termina no domingo · faltam %d dias", "Terminan el domingo · quedan %d días") \
  X(MusicWeeklyHint, "Finish all 4 to open the weekly chest", "Complete os 4 para abrir o baú semanal", "Completa los 4 para abrir el cofre semanal") \
  X(MusicWeeklyChest, "Weekly chest: gold sticker + %d XP", "Baú semanal: figurinha dourada + %d EXP", "Cofre semanal: pegatina dorada + %d EXP") \
  X(MusicWeeklyGold, "You have %d gold stickers", "Você tem %d figurinhas douradas", "Tienes %d pegatinas doradas") \
  X(MusicWeeklyLeft, "%d of 4 done", "%d de 4 completos", "%d de 4 completos") \
  X(MusicWeeklyWon, "Earned %d XP", "Ganhou %d EXP", "Ganado %d EXP") \
  X(MusicWeeklyGo, "Go to challenge", "Ir ao desafio", "Ir al reto") \
  X(MusicWeeklyDone, "Challenge done: ", "Desafio concluído: ", "Reto completado: ") \
  X(MusicWeeklyOpen, "Weekly chest open! Gold sticker", "Baú semanal aberto! Figurinha dourada", "¡Cofre semanal abierto! Pegatina dorada") \
  X(MusicWeeklyAll, "All done · chest open", "Tudo feito · baú aberto", "Todo completo · cofre abierto") \
  X(MusicMoodsGenres, "Moods & genres", "Humores e gêneros", "Ánimo y géneros") \
  X(MusicW0, "Listen to %d different songs", "Ouça %d músicas diferentes", "Escucha %d canciones distintas") \
  X(MusicW0How, "Each song counts once (30 s or more)", "Cada música conta uma vez (30 s ou mais)", "Cada canción cuenta una vez (30 s o más)") \
  X(MusicW1, "Open %d moods or genres", "Abra %d humores ou gêneros", "Abre %d ánimos o géneros") \
  X(MusicW1How, "Different ones, from Moods & genres", "Diferentes, em Humores e gêneros", "Distintos, desde Ánimo y géneros") \
  X(MusicW2, "Get %d right in Guess the song", "Acerte %d em Adivinhe a música", "Acierta %d en Adivina la canción") \
  X(MusicW2How, "Every right answer counts", "Todo acerto conta", "Cada acierto cuenta") \
  X(MusicW3, "Listen to music on %d days", "Ouça música em %d dias", "Escucha música %d días") \
  X(MusicW3How, "One song a day is enough", "Uma música por dia basta", "Basta con una canción al día") \
  X(MusicNowMorning, "To start the day", "Para começar o dia", "Para empezar el día") \
  X(MusicNowAfternoon, "For this afternoon", "Para esta tarde", "Para esta tarde") \
  X(MusicNowEvening, "For tonight", "Para esta noite", "Para esta noche") \
  X(MusicNowNight, "To unwind", "Para descansar", "Para descansar") \
  X(MusicStickersN, "%d of %d stickers", "%d de %d figurinhas", "%d de %d pegatinas") \
  X(SignOutTitle, "Sign out of YouTube?", "Desconectar do YouTube?", "¿Cerrar sesión en YouTube?") \
  X(SignOutBody, "Your personal lists will be removed from this console.", "Suas listas pessoais deixarão de aparecer neste console.", "Tus listas personales dejarán de aparecer en esta consola.") \
  X(Confirm, "Confirm", "Confirmar", "Confirmar") \
  X(Cancel, "Cancel", "Cancelar", "Cancelar") \
  X(SignedOutToast, "Signed out of YouTube", "Conta do YouTube desconectada", "Se cerró la sesión de YouTube") \
  X(Library, "Library", "Biblioteca", "Biblioteca") \
  X(Channel, "Channel", "Canal", "Canal") \
  X(GoChannel, "Go to channel", "Ir para o canal", "Ir al canal") \
  X(Subscribe, "Subscribe", "Inscrever-se", "Suscribirse") \
  X(Subscribed, "Subscribed", "Inscrito", "Suscrito") \
  X(Videos, "Videos", "Vídeos", "Videos") \
  X(Playlists, "Playlists", "Playlists", "Listas de reproducción") \
  X(PlayAll, "Play all", "Tocar tudo", "Reproducir todo") \
  X(QuickPicks, "Quick picks", "Escolhas rápidas", "Selecciones rápidas") \
  X(Charts, "Charts", "Paradas", "Listas de éxitos") \
  X(Mixes, "Mixes", "Mixes", "Mixes") \
  X(Songs, "Songs", "Músicas", "Canciones") \
  X(Albums, "Albums", "Álbuns", "Álbumes") \
  X(Artists, "Artists", "Artistas", "Artistas") \
  X(Artist, "Artist", "Artista", "Artista") \
  X(Album, "Album", "Álbum", "Álbum") \
  X(Radio, "Start radio", "Iniciar rádio", "Iniciar radio") \
  X(NowPlaying, "Now playing", "Tocando agora", "Reproduciendo ahora") \
  X(Queue, "Up next", "A seguir", "A continuación") \
  X(NextTrack, "Next track", "Próxima faixa", "Siguiente pista") \
  X(Lyrics, "Lyrics", "Letra", "Letra") \
  X(NoLyrics, "Lyrics are not available for this track.", "Letra indisponível para esta faixa.", "La letra de esta canción no está disponible.") \
  X(CardMenu, "Video options", "Opções do vídeo", "Opciones del video") \
  X(AddedLater, "Saved to Watch later", "Salvo em Assistir mais tarde", "Guardado en Ver más tarde") \
  X(AccountRequired, "Sign in to YouTube in Settings to save and subscribe.", "Conecte sua conta em Configurações para salvar e se inscrever.", "Inicia sesión en Configuración para guardar y suscribirte.") \
  X(ActionFailed, "Could not save. Press A to retry.", "Não foi possível salvar. Aperte A para tentar de novo.", "No se pudo guardar. Presiona A para reintentar.") \
  X(Saving, "Saving…", "Salvando…", "Guardando…") \
  X(StartingQueue, "Preparing the queue…", "Preparando a fila…", "Preparando la cola…") \
  X(History, "History", "Histórico", "Historial") \
  X(MusicSearch, "Search songs, albums and artists", "Buscar músicas, álbuns e artistas", "Buscar canciones, álbumes y artistas") \
  X(NoLive, "No live streams on this channel.", "Este canal não tem transmissões ao vivo.", "Este canal no tiene transmisiones en vivo.") \
  X(MoreLoading, "Loading the next page…", "Carregando a próxima página…", "Cargando la siguiente página…") \
  X(Results, "Search results", "Resultados da busca", "Resultados de búsqueda") \
  X(AllResults, "All results", "Tudo", "Todos") \
  X(MoreOptions, "Save / options", "Salvar / opções", "Guardar / opciones") \
  X(ChooseTab, "Choose a tab", "Escolher aba", "Elegir pestaña") \
  X(MusicIntro, "Your next favourite sound.", "Seu próximo som favorito.", "Tu próxima canción favorita.") \
  X(YourMusic, "Music from your account", "Música da sua conta", "Música de tu cuenta") \
  X(PublicMusic, "Public Music", "Música pública", "Música pública") \
  X(MusicRecent, "Recently played", "Ouvidas recentemente", "Escuchadas recientemente") \
  X(MusicLiked, "Liked music", "Músicas curtidas", "Música que te gusta") \
  X(MusicAccountUnavailable, "Account Music is unavailable. Try again later.", "A música da conta está indisponível. Tente mais tarde.", "La música de la cuenta no está disponible. Inténtalo más tarde.") \
  X(QueueLimit, "Playlists play up to 256 tracks.", "As playlists tocam até 256 faixas.", "Las listas reproducen hasta 256 pistas.") \
  X(SubscribeConfirm, "Unsubscribe from this channel?", "Cancelar a inscrição neste canal?", "¿Cancelar la suscripción a este canal?") \
  X(GoLive, "Jump to live", "Ir para o ao vivo", "Ir al directo") \
  X(ChannelLive, "Live", "Ao vivo", "En vivo") \
  X(SortRecent, "Latest", "Mais recentes", "Más recientes") \
  X(SortPopular, "Popular", "Populares", "Populares") \
  X(SortOldest, "Oldest", "Mais antigos", "Más antiguos") \
  X(SortOrder, "Order", "Ordem", "Orden") \
  X(HomeLiveNone, "No one you follow is live right now.", "Ninguém que você segue está ao vivo agora.", "Nadie a quien sigues está en directo ahora.") \
  X(HomeLiveSignIn, "Sign in to YouTube in Settings to see who you follow is live.", "Conecte sua conta em Configurações para ver quem você segue ao vivo.", "Inicia sesión en Configuración para ver quién de tus canales está en directo.") \
  X(MusicSpeakerFallback, "Speaker did not respond: sound on the TV.", "A caixa não respondeu: som na TV.", "El altavoz no responde: sonido en la TV.") \
  X(BtnA, "A", "A", "A") X(BtnB, "B", "B", "B") X(BtnX, "X", "X", "X") X(BtnY, "Y", "Y", "Y") \
  X(BtnView, "View", "View", "View") X(BtnMenu, "Menu", "Menu", "Menu") \
  X(BtnShoulders, "LB RB", "LB RB", "LB RB") X(BtnTriggers, "LT RT", "LT RT", "LT RT") \
  X(BtnHorizontal, "< >", "< >", "< >") X(BtnVertical, "↑ ↓", "↑ ↓", "↑ ↓") \
  X(SearchSuggestions, "Suggestions", "Sugestões", "Sugerencias") \
  X(SearchRecentTag, "Recent", "Recente", "Reciente") \
  X(SearchFilters, "Filters", "Filtros", "Filtros") \
  X(SearchType, "Result type", "Tipo de resultado", "Tipo de resultado") \
  X(SearchDuration, "Duration", "Duração", "Duración") \
  X(SearchDate, "Upload date", "Data de envio", "Fecha de subida") \
  X(SearchOrder, "Sort by", "Ordenar por", "Ordenar por") \
  X(SearchShort, "Short · under 3 min", "Curta · menos de 3 min", "Corta · menos de 3 min") \
  X(SearchMedium, "Medium · 3–20 min", "Média · 3–20 min", "Media · 3–20 min") \
  X(SearchLong, "Long · over 20 min", "Longa · mais de 20 min", "Larga · más de 20 min") \
  X(SearchShortLabel, "Short", "Curta", "Corta") \
  X(SearchMediumLabel, "Medium", "Média", "Media") \
  X(SearchLongLabel, "Long", "Longa", "Larga") \
  X(SearchToday, "Today", "Hoje", "Hoy") \
  X(SearchWeek, "This week", "Esta semana", "Esta semana") \
  X(SearchMonth, "This month", "Este mês", "Este mes") \
  X(SearchYear, "This year", "Este ano", "Este año") \
  X(SearchRelevance, "Relevance", "Relevância", "Relevancia") \
  X(SearchViews, "View count", "Visualizações", "Visualizaciones") \
  X(SearchApply, "Apply", "Aplicar", "Aplicar") \
  X(SearchClear, "Clear filters", "Limpar filtros", "Borrar filtros") \
  X(SearchAny, "Any", "Qualquer", "Cualquiera") \
  X(OnConsole, "On this console", "Neste console", "En esta consola") \
  X(LocalLater, "Watch later · console", "Assistir mais tarde · console", "Ver más tarde · consola") \
  X(LocalHistory, "Continue · console", "Continuar · console", "Continuar · consola") \
  X(LocalOnly, "Saved here. Never sent to your account.", "Salvo aqui. Nunca enviado à sua conta.", "Guardado aquí. Nunca se envía a tu cuenta.") \
  X(RemoveLocalLater, "Remove from local list", "Remover da lista local", "Quitar de la lista local") \
  X(ClearLocalHistory, "Clear local history", "Apagar histórico local", "Borrar historial local") \
  X(ClearLocalLater, "Clear local watch later", "Apagar lista local", "Borrar lista local") \
  X(ConfirmLocalClear, "Delete these saved items on this console?", "Apagar estes itens salvos neste console?", "¿Borrar estos elementos guardados en esta consola?") \
  X(LocalSaving, "Saving on this console…", "Salvando neste console…", "Guardando en esta consola…") \
  X(LocalSaved, "Saved on this console", "Salvo neste console", "Guardado en esta consola") \
  X(LocalSaveFailed, "Could not save locally. Check storage space.", "Não foi possível salvar. Confira o espaço no disco.", "No se pudo guardar. Revisa el espacio en el disco.") \
  X(LocalCorrupt, "Local file unreadable. Lists start empty.", "Arquivo local ilegível. Listas iniciadas vazias.", "Archivo local ilegible. Las listas empiezan vacías.") \
  X(ResumeLocal, "Continue where you left off?", "Continuar de onde parou?", "¿Continuar donde lo dejaste?") \
  X(StartBeginning, "Start from beginning", "Começar do início", "Empezar desde el principio") \
  X(LocalLimit, "Up to 200 videos · up to 500 positions", "Até 200 vídeos · até 500 posições", "Hasta 200 videos · hasta 500 posiciones") \
  X(ChannelShorts, "Shorts", "Shorts", "Shorts") \
  X(LocalEmpty, "Empty", "Vazio", "Vacío") \
  X(LocalVideo, "video", "vídeo", "video") \
  X(LocalVideos, "videos", "vídeos", "videos") \
  X(LocalPosition, "position", "posição", "posición") \
  X(LocalPositions, "positions", "posições", "posiciones") \
  X(MembersXboxUnavailable, "This members-only video couldn't play right now. Try again later.", "Este vídeo de membros não pôde tocar agora. Tente de novo mais tarde.", "Este video para miembros no se pudo reproducir ahora. Inténtalo más tarde.") \
  X(SettingShowShorts, "Show Shorts", "Mostrar Shorts", "Mostrar Shorts") \
  X(SettingShortsRow, "In a row", "Em fileira", "En una fila") \
  X(SettingShortsHide, "Hide", "Esconder", "Ocultar") \
  X(ErrorReportsOnHint, "If the app crashes, a cleaned-up report is sent; your console is also counted anonymously (no account or name)", "Se o app travar, um relatório limpo é enviado; seu console também é contado de forma anônima (sem conta nem nome)", "Si la app falla se envía un informe limpio; además tu consola se cuenta de forma anónima (sin cuenta ni nombre)") \
  X(ErrorReportsOffHint, "Reports and usage count off: nothing is sent", "Relatórios e contagem desligados: nada é enviado", "Informes y conteo desactivados: no se envía nada") \
  X(ErrorReportsFork, "Error reports are off in this fork: nothing is sent", "Os relatórios de erro estão desligados neste fork: nada é enviado", "Los informes de errores están desactivados en este fork: no se envía nada") \
  X(SettingKeyboard, "Search keyboard", "Teclado da busca", "Teclado de búsqueda") \
  X(SettingKeyboardHelp, "ABC: letters in alphabetical order. PC: like a computer keyboard, with numbers on top and a long space bar.", "ABC: letras em ordem alfabética. PC: como o teclado do computador, com números em cima e barra de espaço longa.", "ABC: letras en orden alfabético. PC: como el teclado de la computadora, con números arriba y barra espaciadora larga.") \
  X(KeyboardPc, "PC (QWERTY)", "PC (QWERTY)", "PC (QWERTY)") \
  X(SettingProgress, "XP, streaks and ranking", "EXP, sequências e ranking", "EXP, rachas y ranking") \
  X(SettingProgressHelp, "Off: no XP, streaks, chest, challenges, ranking or their notices, just videos and music. Your progress stays saved.", "Desligado: sem EXP, sequências, baú, desafios, ranking nem avisos, só vídeos e música. Seu progresso fica guardado.", "Desactivado: sin EXP, rachas, cofre, retos, ranking ni avisos, solo videos y música. Tu progreso queda guardado.") \
  X(ProgressOnToast, "XP and streaks are back", "EXP e sequências de volta", "EXP y rachas de vuelta") \
  X(ProgressOffToast, "XP and streaks paused. Progress saved", "EXP e sequências em pausa. Progresso guardado", "EXP y rachas en pausa. Progreso guardado") \
  X(SettingVibration, "Controller vibration", "Vibração do controle", "Vibración del mando") \
  X(SettingVibrationHelp, "How strong the controller vibrates. Turning it off saves battery.", "A força da vibração do controle. Desligada, poupa bateria.", "Con qué fuerza vibra el mando. Desactivada ahorra batería.") \
  X(SettingVibrationScope, "Vibrate with", "Vibrar com", "Vibrar con") \
  X(SettingVibrationScopeHelp, "Special moments: notifications, chest, new level, phone. Thumbnails adds moving between videos; Menus and video, every button; Beat, the rhythm in YT Music.", "Momentos especiais: avisos, baú, novo nível, celular. Miniaturas soma passar entre vídeos; Menus e vídeo, cada botão; Ritmo, a batida no YT Music.", "Momentos especiales: avisos, cofre, nivel, teléfono. Miniaturas suma pasar entre videos; Menús y video, cada botón; Ritmo, el compás en YT Music.") \
  X(VibrateSpecial, "Special moments", "Momentos especiais", "Momentos especiales") \
  X(VibrateThumbs, "Thumbnails", "Miniaturas", "Miniaturas") \
  X(VibrateMenus, "Menus and video", "Menus e vídeo", "Menús y video") \
  X(VibrateMusic, "Menus + music beat", "Menus + ritmo", "Menús + ritmo") \
  X(VibrationSoft, "Soft", "Suave", "Suave") \
  X(VibrationMedium, "Medium", "Média", "Medio") \
  X(VibrationStrong, "Strong", "Intensa", "Intenso") \
  X(VibrationUltra, "Ultra", "Ultra", "Ultra") \
  X(SettingReport, "Send a report", "Enviar relatório", "Enviar informe") \
  X(SettingReportHelp, "Something is wrong but the app did not close? Send us the console and screen data and get a T360 code to share.", "Algo está errado, mas o app não fechou? Envie os dados do console e da tela e receba um código T360 para compartilhar.", "¿Algo falla, pero la app no se cerró? Envía los datos de la consola y de la pantalla y recibe un código T360 para compartir.") \
  X(SettingDetailed, "Send more specific data", "Enviar dados mais específicos", "Enviar datos más específicos") \
  X(SettingDetailedHelp, "Off by default. Adds more log lines, memory, the buttons you press and technical settings to reports. No account, names or searches.", "Desligado de fábrica. Acrescenta aos relatórios mais linhas do registro, memória, botões usados e ajustes técnicos. Sem conta, nomes nem buscas.", "Apagado de fábrica. Añade a los informes más registro, memoria, botones pulsados y ajustes técnicos. Sin cuenta, nombres ni búsquedas.") \
  X(ReportTitle, "What is failing?", "O que está falhando?", "¿Qué está fallando?") \
  X(ReportPicture, "The picture: size, color or cut edges", "A imagem: tamanho, cor ou bordas cortadas", "La imagen: tamaño, color o bordes cortados") \
  X(ReportSound, "The sound", "O som", "El sonido") \
  X(ReportVideo, "Videos: they do not open or they stop", "Vídeos: não abrem ou param", "Los videos: no abren o se detienen") \
  X(ReportFreeze, "It freezes, or the Xbox button fails", "Trava, ou o botão Xbox falha", "Se traba, o falla el botón Xbox") \
  X(ReportOther, "Something else", "Outra coisa", "Otra cosa") \
  X(ReportPrivacy, "It sends the version, console model, screen mode and the app log. No account, names or searches.", "Envia a versão, o modelo do console, o modo de tela e o registro do app. Sem conta, nomes nem buscas.", "Envía la versión, el modelo de consola, el modo de pantalla y el registro de la app. Sin cuenta, nombres ni búsquedas.") \
  X(ReportSendNow, "Send", "Enviar", "Enviar") \
  X(ReportRetry, "Try again", "Tentar de novo", "Reintentar") \
  X(ReportSending, "Sending the report…", "Enviando o relatório…", "Enviando el informe…") \
  X(ReportSent, "Report sent", "Relatório enviado", "Informe enviado") \
  X(ReportCodeHelp, "Take a photo of this code and share it with whoever is helping you.", "Tire uma foto deste código e mande para quem está ajudando você.", "Haz una foto de este código y pásalo a quien te esté ayudando.") \
  X(ReportFailed, "It could not be sent. Check the internet connection, or try later: up to 5 reports a day.", "Não foi possível enviar. Verifique a internet ou tente mais tarde: até 5 relatórios por dia.", "No se pudo enviar. Revisa la conexión a internet o prueba más tarde: hasta 5 informes al día.") \
  X(SettingErrorReports, "Reports and usage count", "Relatórios e contagem de uso", "Informes y conteo de uso") \
  X(SettingUiSounds, "Navigation sounds", "Sons de navegação", "Sonidos de navegación") \
  X(SettingNoticeSound, "Notification sound", "Som dos avisos", "Sonido de los avisos") \
  X(SettingNoticeSoundHelp, "Sound of XP, achievements, friends and league. It uses every speaker of the mode chosen in Surround sound.", "Som de EXP, conquistas, amigos e liga. Usa todos os alto-falantes do modo escolhido em Som envolvente.", "Suena con la EXP, los logros, los amigos y la liga. Usa todos los altavoces del modo elegido en Sonido envolvente.") \
  X(SoundCrystal, "Crystal", "Cristal", "Cristal") \
  X(SoundArcade, "Arcade", "Arcade", "Arcade") \
  X(SoundClassic, "Classic", "Clássico", "Clásico") \
  X(SoundBubble, "Bubble", "Bolha", "Burbuja") \
  X(SettingSelector, "Selector style", "Estilo do seletor", "Estilo del selector") \
  X(SelectorRgb, "RGB", "RGB", "RGB") \
  X(SelectorClassic, "Classic (white)", "Clássico (branco)", "Clásico (blanco)") \
  X(SettingPlayerBar, "Player bar style", "Estilo da barra do player", "Estilo de la barra del reproductor") \
  X(BarClassic, "Classic", "Clássico", "Clásico") \
  X(BarAndroid, "Android", "Android", "Android") \
  X(BarGlass, "Glass", "Vidro", "Cristal") \
  X(BarMinimal, "Minimal", "Mínimo", "Mínimo") \
  X(BarX360, "Xbox 360", "Xbox 360", "Xbox 360") \
  X(BarNeon, "Neon RGB", "Neon RGB", "Neón RGB") \
  X(PreviewLabel, "Preview", "Prévia", "Vista previa") \
  X(SettingSurround, "Surround sound", "Som surround", "Sonido envolvente") \
  X(SurroundStereo, "Stereo", "Estéreo", "Estéreo") \
  X(SurroundWide, "Wide stereo", "Estéreo amplo", "Estéreo amplio") \
  X(Surround3D, "3D headphones", "Fones 3D", "3D para audífonos") \
  X(SurroundStereoHelp, "Sound as the video comes. Wide stereo opens it up on TV speakers, 3D headphones surrounds you with headphones, 5.1 is for a home theater.", "Som como vem no vídeo. Estéreo amplo abre o som nos alto-falantes da TV, Fones 3D envolve com fones de ouvido e 5.1 é para home theater.", "Sonido tal como viene en el video. Estéreo amplio abre el sonido en los parlantes de la TV, 3D para audífonos te envuelve con audífonos y 5.1 es para equipos de cine en casa.") \
  X(SurroundWideHelp, "Wide stereo: ambience and instruments spread past the TV speakers; voices stay in the middle. Best sitting in front of the TV.", "Estéreo amplo: ambiente e instrumentos se abrem além dos alto-falantes da TV; as vozes ficam no meio. Melhor sentado de frente para a TV.", "Estéreo amplio: el ambiente y los instrumentos se abren más allá de los parlantes de la TV; las voces quedan al medio. Mejor sentado frente a la TV.") \
  X(Surround3DHelp, "3D headphones: a virtual 5.1 around your head, voices in front and ambience to the sides and behind. Only with headphones; on speakers it sounds odd.", "Fones 3D: um 5.1 virtual em volta da cabeça, vozes à frente e ambiente dos lados e atrás. Só com fones; em alto-falantes soa estranho.", "3D para audífonos: un 5.1 virtual alrededor de tu cabeza, voces al frente y ambiente a los lados y atrás. Solo con audífonos; en parlantes suena raro.") \
  X(Surround3DToast, "3D on · use headphones", "3D ligado · use fones de ouvido", "3D activado · usa audífonos") \
  X(Surround51, "5.1 (6 speakers)", "5.1 (6 alto-falantes)", "5.1 (6 parlantes)") \
  X(SurroundHelp, "5.1 spreads the video's stereo over 6 speakers: voices to the center, bass to the subwoofer and ambience to the rear. On the Xbox, set System Settings > Audio > Digital Output to Dolby Digital 5.1.", "5.1 espalha o estéreo do vídeo por 6 alto-falantes: vozes no centro, graves no subwoofer e ambiente atrás. No Xbox, deixe Configurações do sistema > Áudio > Saída digital em Dolby Digital 5.1.", "5.1 reparte el estéreo del video en 6 parlantes: voces al centro, graves al subwoofer y ambiente atrás. En la Xbox, pon Configuración del sistema > Audio > Salida digital en Dolby Digital 5.1.") \
  X(SurroundOnToast, "5.1 on · Xbox: Digital Output = Dolby Digital 5.1", "5.1 ligado · Xbox: Saída digital = Dolby Digital 5.1", "5.1 activado · Xbox: Salida digital = Dolby Digital 5.1") \
  X(SettingUltra, "Ultra style", "Estilo do Ultra", "Estilo de Ultra") \
  X(UltraRainbow, "Rainbow pill", "Pílula arco-íris", "Píldora arcoíris") \
  X(UltraRed, "YouTube red", "Vermelho YouTube", "Rojo YouTube") \
  X(UltraType, "Typewriter", "Máquina de escrever", "Máquina de escribir") \
  X(UltraGold, "Gold", "Dourado", "Dorado") \
  X(UltraXbox, "Xbox green", "Verde Xbox", "Verde Xbox") \
  X(UltraWave, "Color wave", "Onda de cores", "Ola de colores") \
  X(UltraGlitch, "Glitch RGB", "Glitch RGB", "Glitch RGB") \
  X(UltraHelp, "The ULTRA badge next to the name on Home. Each style has its own entrance, replayed when you change it.", "O selo ULTRA ao lado do nome na Home. Cada estilo tem sua própria entrada, que se repete ao trocar.", "El sello ULTRA junto al nombre en el Inicio. Cada estilo tiene su propia entrada, que se repite al cambiarlo.") \
  X(SettingIntro, "Startup intro", "Intro de abertura", "Intro al iniciar") \
  X(IntroOff, "Off", "Desligada", "Desactivada") \
  X(IntroSkip, "Skip", "Pular", "Saltar") \
  X(IntroParticles, "Particle swirl", "Redemoinho de partículas", "Remolino de partículas") \
  X(IntroRings, "360 rings", "Anéis 360", "Anillos 360") \
  X(IntroWarp, "Hyperspace", "Hiperespaço", "Hiperespacio") \
  X(IntroSweep, "Color sweep", "Varredura de cores", "Barrido de colores") \
  X(IntroOrb, "Green orb", "Orbe verde", "Orbe verde") \
  X(IntroTv, "TV switch-on", "TV ligando", "Encendido de TV") \
  X(IntroBounce, "Bouncy button", "Botão saltitante", "Botón rebotón") \
  X(IntroFireworks, "Fireworks", "Fogos de artifício", "Fuegos artificiales") \
  X(IntroRandom, "Random", "Aleatória", "Aleatoria") \
  X(IntroHelp, "A short video when the app opens, with 3D sound for headphones or stereo TV. Press A to skip.", "Um vídeo curto ao abrir o app, com som 3D para fones ou TV estéreo. Aperte A para pular.", "Un video corto al abrir la app, con sonido 3D para audífonos o TV estéreo. Pulsa A para saltarlo.") \
  X(SettingLayout, "Settings layout", "Layout das configurações", "Diseño de Configuración")   X(LayoutTabs, "Tabs", "Abas", "Pestañas")   X(LayoutCategories, "Categories", "Categorias", "Categorías")   X(LayoutTiles, "Tiles", "Mosaico", "Mosaico")   X(LayoutHelp, "How Settings is organized: tabs you switch with LB/RB, a list of categories, or big tiles.", "Como as configurações se organizam: abas trocadas com LB/RB, uma lista de categorias ou cartões grandes.", "Cómo se organiza la Configuración: pestañas que cambias con LB/RB, una lista de categorías o tarjetas grandes.")   X(GroupAccount, "Account & app", "Conta e app", "Cuenta y app")   X(GroupPlayback, "Playback", "Reprodução", "Reproducción")   X(GroupSound, "Sound", "Som", "Sonido")   X(GroupHome, "Home", "Início", "Inicio")   X(GroupLook, "Appearance", "Aparência", "Apariencia")   X(GroupDisplay, "Display", "Tela", "Pantalla")   X(GroupStorage, "Storage", "Armazenamento", "Almacenamiento")   X(SettingsGroup, "Group", "Grupo", "Grupo")   X(SettingsPick, "Choose what to adjust.", "Escolha o que ajustar.", "Elige qué quieres ajustar.")   X(IntroOffPreview, "The app opens straight to Home", "O app abre direto na Home", "La app abre directo en el Inicio") \
  X(SettingAndroidColor, "Android bar color", "Cor da barra Android", "Color de la barra Android") \
  X(SettingMonitor, "Performance monitor", "Monitor de desempenho", "Monitor de rendimiento") \
  X(MonitorMini, "Mini", "Mini", "Mini") \
  X(MonitorCompact, "Compact", "Compacto", "Compacto") \
  X(MonitorFull, "Full", "Completo", "Completo") \
  X(Output1080Warn, "1080p uses a lot of resources", "1080p consome muitos recursos", "1080p consume muchos recursos") \
  X(Output1080Line, "It can run slow: 2.25x the pixels of 720p for the GPU. 720p is recommended; the Xbox scales it to your TV at no cost.", "Pode ficar lento: 2,25x os pixels de 720p para a GPU. Recomenda-se 720p; o Xbox amplia para a TV sem custo.", "Puede ir lento: la GPU dibuja 2,25 veces los píxeles de 720p. Se recomienda 720p; la Xbox la escala a tu TV sin costo.") \
  X(Output1080Toast, "1080p uses a lot of resources and can run slow. 720p is recommended.", "1080p consome muitos recursos e pode ficar lento. Recomenda-se 720p.", "1080p consume muchos recursos y puede ir lento. Se recomienda 720p.") \
  X(OutputRecommended, "Recommended", "Recomendado", "Recomendado") \
  X(OutputPixels, "Pixels per frame", "Pixels por quadro", "Píxeles por cuadro") \
  X(OutputGpuLoad, "GPU load", "Carga da GPU", "Carga de la GPU") \
  X(MonitorHelp, "Shows FPS, CPU by task, exact GPU time and RAM over every screen; costs almost nothing. Mini is a thin strip at the top.", "Mostra FPS, CPU por tarefa, tempo exato da GPU e RAM por cima de tudo; quase não pesa. Mini é uma faixa fina no topo.", "Muestra FPS, CPU por tarea, tiempo exacto de GPU y RAM encima de todo; casi no consume. Mini es una tira fina arriba.") \
  X(MonitorTitle, "Performance", "Desempenho", "Rendimiento") \
  X(MonitorByTask, "by task", "por tarefa", "por tarea") \
  X(MonitorUi, "Interface", "Interface", "Interfaz") \
  X(MonitorApp, "this app", "deste app", "de la app") \
  X(MonitorText, "Text", "Texto", "Texto") \
  X(MonitorDropped, "Dropped frames", "Quadros perdidos", "Cuadros perdidos") \
  X(MonitorTipOk, "All good: plenty of headroom.", "Tudo folgado: sobra margem.", "Todo holgado: hay margen de sobra.") \
  X(MonitorTipVideo, "The video decoder uses most of the CPU and the GPU has room: try 720p for this video.", "O decodificador de vídeo usa quase toda a CPU e a GPU tem folga: experimente 720p neste vídeo.", "El decodificador de video usa casi toda la CPU y la GPU va sobrada: prueba 720p en este video.") \
  X(MonitorTipUi, "The interface is heavy here and frames drop: use Automatic or Reduced animations.", "A interface pesa aqui e há quadros perdidos: use animações Automáticas ou Reduzidas.", "La interfaz pesa aquí y se pierden cuadros: usa animaciones Automáticas o Reducidas.") \
  X(MonitorTipGpu, "The GPU is busy: lower Animations or the picture size.", "A GPU está ocupada: reduza Animações ou o tamanho da imagem.", "La GPU va cargada: baja Animaciones o el tamaño de imagen.") \
  X(MonitorTipRam, "Little free RAM: clear the cache or use a lower quality.", "Pouca RAM livre: esvazie o cache ou use qualidade menor.", "Poca RAM libre: vacía la caché o usa menos calidad.") \
  X(CacheThumbs, "Thumbnails", "Miniaturas", "Miniaturas") \
  X(CacheVideo, "Video", "Vídeo", "Video") \
  X(CacheFree, "Free", "Livre", "Libre") \
  X(AnimationsAuto, "Automatic", "Automáticas", "Automáticas") \
  X(AnimLineFull, "Glow, stars, bounce and particles, always (even during videos)", "Brilho, estrelas, salto e partículas, sempre (até com vídeo)", "Halo, estrellas, rebote y partículas, siempre (incluso con video)") \
  X(AnimLineAuto, "Full; reduced while a video plays or frames run slow", "Completas; reduzidas com vídeo tocando ou quadros lentos", "Completas; reducidas con un video sonando o si va lenta") \
  X(AnimLineReduced, "Only the border, no decorations", "Só a borda, sem enfeites", "Solo el borde, sin decorativos") \
  X(AnimLineOff, "No motion: jumps straight there", "Sem movimento: salta direto", "Sin movimiento: salta directo") \
  X(PreviewCut, "cropped", "cortado", "se recorta") \
  X(PreviewSampleTitle, "Highlights: Real Madrid 1 - 2 Alavés", "Resumo: Real Madrid 1 - 2 Alavés", "Resumen: Real Madrid 1 - 2 Alavés") \
  X(PreviewSampleMeta, "ESPN · 2 days ago", "ESPN · há 2 dias", "ESPN · hace 2 días") \
  X(ProgSaver, "Screensaver", "Proteção de tela", "Salvapantallas")   X(ProgSaverNote, "Choose when it starts in Settings", "Escolha quando começa em Configurações", "Elige cuándo empieza en Ajustes") \
  X(SettingSaver, "Screensaver", "Proteção de tela", "Salvapantallas")   X(SaverHelp, "After these minutes without touching the controller, the TV shows the style chosen in Progress, Items tab. Never while a video or music is playing. Any button brings you back.", "Depois destes minutos sem tocar no controle, a TV mostra o estilo escolhido em Progresso, aba Objetos. Nunca com vídeo ou música tocando. Qualquer botão volta.", "Tras estos minutos sin tocar el mando, la tele muestra el estilo elegido en Progreso, pestaña Objetos. Nunca con un vídeo o música sonando. Cualquier botón vuelve.") \
  X(SaverMinutes, "min", "min", "min")   X(SaverPaused, "PAUSED", "PAUSADO", "EN PAUSA")   X(SaverContinue, "KEEP WATCHING", "CONTINUAR ASSISTINDO", "SEGUIR VIENDO") \
  X(SaverPress, "Press", "Aperte", "Pulsa")   X(SaverBack, "or any button to come back", "ou qualquer botão para voltar", "o cualquier botón para volver")   X(SaverResume, "to keep watching", "para continuar assistindo", "para seguir viendo") \
  X(SaverPlay, "Move with the stick, LT/RT for fireworks", "Mova com o analógico, LT/RT soltam fogos", "Mueve con el stick, LT/RT lanzan fuegos")   X(SaverShort, "to come back", "para voltar", "para volver") \
  X(SettingClock, "Clock format", "Formato da hora", "Formato de hora")   X(Clock24, "24 hours", "24 horas", "24 horas")   X(Clock12, "12 hours (AM/PM)", "12 horas (AM/PM)", "12 horas (AM/PM)") \
  X(ClockHelp, "How the screensaver clock shows the time: 14:30 or 2:30 PM. The time comes from your console's clock.", "Como o relógio da proteção de tela mostra a hora: 14:30 ou 2:30 PM. A hora vem do relógio do console.", "Cómo muestra la hora el reloj del salvapantallas: 14:30 o 2:30 PM. La hora sale del reloj de tu consola.") \
  X(ProgRewards, "Rewards", "Recompensas", "Recompensas") \
  X(ProgLeague, "League", "Liga", "Liga") \
  X(ProgChest, "Daily chest", "Baú diário", "Cofre diario") \
  X(ProgChestDay, "Day %d of 7", "Dia %d de 7", "Día %d de 7") \
  X(ProgChestTap, "Hit it with A to break it open", "Bata com A para abrir", "Golpéalo con A para abrirlo") \
  X(ProgTabToday, "Today", "Hoje", "Hoy") \
  X(ProgTabCompete, "Compete", "Competir", "Competir") \
  X(ProgTabCollection, "Collection", "Coleção", "Colección") \
  X(ProgTabFriends, "Friends", "Amigos", "Amigos") \
  X(ProgSummary, "Summary", "Resumo", "Resumen") \
  X(ProgStreakShort, "Streak", "Sequência", "Racha") \
  X(ProgCatColors, "Colors", "Cores", "Colores") \
  X(ProgCatEffects, "Effects", "Efeitos", "Efectos") \
  X(ProgCatFrames, "Frames", "Molduras", "Marcos") \
  X(ProgCatTitles, "Titles", "Títulos", "Títulos") \
  X(ProgCatBars, "Bars", "Barras", "Barras") \
  X(ProgCatSavers, "Screensavers", "Telas de descanso", "Salvapantallas") \
  X(ProgDayVideo, "Video of the day", "Vídeo do dia", "Vídeo del día") \
  X(ProgSeeProfile, "See profile", "Ver perfil", "Ver perfil") \
  X(ProgLinkTab, "Other Xbox", "Outro Xbox", "Otra Xbox") \
  X(SettingLinkXbox, "Link another Xbox", "Vincular outro Xbox", "Vincular otra Xbox") \
  X(LinkXboxHelp, "Keep the same level, streak, items and achievements on several consoles. A opens Progress > Friends > Other Xbox.", "Tenha o mesmo nível, sequência, objetos e conquistas em vários consoles. A abre Progresso > Amigos > Outro Xbox.", "Ten el mismo nivel, racha, objetos y logros en varias consolas. A abre Progreso > Amigos > Otra Xbox.") \
  X(LinkXboxOn, "Linked", "Vinculado", "Vinculada") \
  X(LinkXboxOff, "Not linked", "Não vinculado", "Sin vincular") \
  X(LinkXboxSignIn, "Sign in first", "Entre primeiro", "Inicia sesión primero") \
  X(ProgLinkTitle, "Play on another Xbox", "Jogue em outro Xbox", "Juega en otra Xbox") \
  X(ProgLinkBody, "Show a code here and type it on your other Xbox. Both keep the same level, streak, items and achievements.", "Mostre um código aqui e digite no seu outro Xbox. Os dois ficam com o mesmo nível, sequência, objetos e conquistas.", "Muestra un código aquí y escríbelo en tu otra Xbox. Las dos tendrán el mismo nivel, racha, objetos y logros.") \
  X(ProgLinkShow, "Show code", "Mostrar código", "Mostrar código") \
  X(ProgLinkMaking, "Creating code…", "Criando código…", "Creando código…") \
  X(ProgLinkExpires, "Expires in %s", "Expira em %s", "Caduca en %s") \
  X(ProgLinkWhere, "On the other Xbox: Progress > Friends > Other Xbox", "No outro Xbox: Progresso > Amigos > Outro Xbox", "En la otra Xbox: Progreso > Amigos > Otra Xbox") \
  X(ProgLinked, "Linked · syncs every 10 min", "Vinculado · sincroniza a cada 10 min", "Vinculada · se sincroniza cada 10 min") \
  X(ProgLinkFail, "Could not create the code. Try again.", "Não deu para criar o código. Tente de novo.", "No se pudo crear el código. Inténtalo de nuevo.") \
  X(ProgJoinTitle, "Have a code?", "Tem um código?", "¿Tienes un código?") \
  X(ProgJoinHint, "Type the code your other Xbox shows.", "Digite o código que o seu outro Xbox mostra.", "Escribe el código que muestra tu otra Xbox.") \
  X(ProgJoinWarn, "This Xbox's progress is replaced by the other one's.", "O progresso deste Xbox é trocado pelo do outro.", "El progreso de esta Xbox se cambia por el de la otra.") \
  X(ProgJoinBad, "Wrong or expired code", "Código errado ou expirado", "Código incorrecto o caducado") \
  X(ProgJoinFull, "3 Xbox already joined this month", "3 Xbox já entraram este mês", "Ya se vincularon 3 Xbox este mes") \
  X(ProgJoinBusy, "Too many tries. Wait an hour.", "Muitas tentativas. Espere uma hora.", "Demasiados intentos. Espera una hora.") \
  X(ProgJoinDone, "Done! Your progress is here", "Pronto! Seu progresso chegou", "¡Listo! Ya tienes tu progreso") \
  X(ProgSynced, "Synced with your other Xbox", "Sincronizado com seu outro Xbox", "Sincronizado con tu otra Xbox") \
  X(ProgCatAvatars, "Profile photo", "Foto de perfil", "Foto de perfil") \
  X(ProgAvatarFx, "Animated photo", "Foto animada", "Foto animada") \
  X(ProgAvatarAt, "Unlocks at level %d", "Desbloqueia no nível %d", "Se desbloquea en el nivel %d") \
  X(ProgAvatarHint, "Every 5 levels, a new animated frame for your profile photo.", "A cada 5 níveis, um marco animado novo para sua foto de perfil.", "Cada 5 niveles, un marco animado nuevo para tu foto de perfil.") \
  X(ProgAvatarLeft, "%d levels to go", "Faltam %d níveis", "Faltan %d niveles") \
  X(ProgAvatarOn, "Your current frame", "Seu marco atual", "Tu marco actual") \
  X(ProgAchWeeksN, "Complete %d perfect weeks", "Complete %d semanas perfeitas", "Completa %d semanas perfectas") \
  X(ProgAchHearts, "Receive %d hearts in the league", "Receba %d corações na liga", "Recibe %d corazones en la liga") \
  X(ProgAchCollectAll, "Complete all %d collections", "Complete as %d coleções", "Completa las %d colecciones") \
  X(ProgAchChest, "Open the big chest on day 7", "Abra o baú grande do dia 7", "Abre el cofre grande del día 7") \
  X(ProgAchPass, "Reach step %d of the monthly pass", "Chegue ao degrau %d do passe do mês", "Llega al escalón %d del pase del mes") \
  X(ProgAchLinked, "Link another Xbox to your progress", "Vincule outro Xbox ao seu progresso", "Vincula otra Xbox a tu progreso") \
  X(ProgAchUpdated, "Update Replay 360 from the app", "Atualize o Replay 360 pelo app", "Actualiza Replay 360 desde la app") \
  X(ProgWhyFirstTry, "First try", "Primeira vez", "Primera vez") \
  X(ProgWhySettings, "Settings", "Configurações", "Configuración") \
  X(SettingSeekPreview, "Preview when seeking", "Prévia ao avançar", "Vista previa al adelantar") \
  X(SettingMostWatched, "Show \"most watched\"", "Mostrar \"mais vistos\"", "Mostrar \"lo más visto\"") \
  X(SeekPreviewHelp, "Hold LT or RT on a video to see a thumbnail of where you will jump.", "Segure LT ou RT num vídeo para ver uma miniatura de onde vai parar.", "Mantén LT o RT en un vídeo para ver una miniatura de adónde vas a saltar.") \
  X(MostWatchedHelp, "A curve over the bar shows the parts people replay most. L3 jumps to the peak; Y does it while seeking.", "Uma curva sobre a barra mostra as partes que as pessoas mais repetem. L3 pula para o pico; Y faz isso enquanto avança.", "Una curva sobre la barra muestra las partes que más repite la gente. L3 salta al pico; Y lo hace mientras adelantas.") \
  X(MostWatched, "Most watched", "Mais visto", "Lo más visto") \
  X(SettingHintStyle, "Controller hints", "Dicas do controle", "Pistas del mando") \
  X(HintStyleClassic, "Classic", "Clássicas", "Clásicas") \
  X(HintStyleMini, "Mini controller", "Mini controle", "Mini mando") \
  X(HintStylePointer, "Controller that points", "Controle que aponta", "Mando que señala") \
  X(HintStyleAnimated, "Animated button", "Botão animado", "Botón animado") \
  X(HintStyleHelp, "How the player shows which button does what: a small controller on each hint, a controller that points to each one, or the button itself pressing.", "Como o reprodutor mostra o que cada botão faz: um controle pequeno em cada dica, um controle que aponta para cada uma ou o próprio botão sendo apertado.", "Cómo muestra el reproductor qué hace cada botón: un mando pequeño en cada pista, un mando que señala cada una o el propio botón pulsándose.") \
  X(HintWhereY, "Y button", "botão Y", "botón Y") \
  X(HintWhereRS, "press the right stick", "aperte o analógico direito", "pulsa el stick derecho") \
  X(HintWhereLS, "press the left stick", "aperte o analógico esquerdo", "pulsa el stick izquierdo") \
  X(SettingRecap, "Your year on Replay 360", "Seu ano no Replay 360", "Tu año en Replay 360") \
  X(RecapHelp, "A summary of what you watched this year. Everything stays on the console. Counting started with version 5.7.6.", "Um resumo do que você assistiu neste ano. Tudo fica no console. A contagem começou na versão 5.7.6.", "Un resumen de lo que viste este año. Todo se queda en la consola. Empezó a contar en la versión 5.7.6.") \
  X(RecapView, "View", "Ver", "Ver") \
  X(RecapYour, "Your", "Seu", "Tu") \
  X(RecapSubtitle, "This was your year on the Xbox 360", "Assim foi o seu ano no Xbox 360", "Así fue tu año en la Xbox 360") \
  X(RecapWatched, "This year you watched", "Neste ano você assistiu", "Este año viste") \
  X(RecapHours, "hours", "horas", "horas") \
  X(RecapMinutes, "minutes", "minutos", "minutos") \
  X(RecapIn, "in", "em", "en") \
  X(RecapVideos, "videos", "vídeos", "vídeos") \
  X(RecapActiveDays, "days with something on screen", "dias com algo na tela", "días con algo en pantalla") \
  X(RecapChannels, "Your favorite channels", "Seus canais favoritos", "Tus canales favoritos") \
  X(RecapTopVideo, "The one you watched most", "O que você mais assistiu", "El que más viste") \
  X(RecapTimes, "times", "vezes", "veces") \
  X(RecapBestMonth, "Your busiest month", "Seu mês mais intenso", "Tu mes más intenso") \
  X(RecapHabits, "Your habits", "Seus costumes", "Tus costumbres") \
  X(RecapFavHour, "Your favorite hour", "Seu horário favorito", "Tu hora favorita") \
  X(RecapFavDay, "The day you watch most", "O dia em que mais assiste", "El día que más ves") \
  X(RecapStreak, "Your longest streak", "Sua maior sequência", "Tu racha más larga") \
  X(RecapDays, "days", "dias", "días") \
  X(RecapQuality, "Your most used quality", "Sua qualidade mais usada", "Tu calidad más usada") \
  X(RecapThanks, "Thanks for using Replay 360", "Obrigado por usar o Replay 360", "Gracias por usar Replay 360") \
  X(RecapSeeYou, "See you in", "Até", "Nos vemos en") \
  X(RecapAgain, "Watch it again anytime from Settings.", "Veja de novo quando quiser em Configurações.", "Puedes volver a verlo cuando quieras desde Configuración.") \
  X(RecapEmpty, "Not enough yet. Replay 360 started counting with version 5.7.6: watch a few videos and come back.", "Ainda não há o suficiente. O Replay 360 começou a contar na versão 5.7.6: assista alguns vídeos e volte.", "Aún no hay suficiente. Replay 360 empezó a contar en la versión 5.7.6: mira algunos vídeos y vuelve.") \
  X(RecapReady, "is ready", "está pronto", "ya está listo") \
  X(RecapReadyBody, "A quick look back at what you watched this year.", "Uma volta rápida pelo que você assistiu neste ano.", "Un repaso rápido a lo que viste este año.") \
  X(RecapLater, "Later", "Depois", "Luego") \
  X(RecapNext, "Next", "Seguinte", "Siguiente") \
  X(RecapExit, "Exit", "Sair", "Salir") \
  X(MusicChallenge, "Daily music challenge", "Desafio musical do dia", "Reto musical del día") \
  X(MusicChalMin, "Listen to %d min of music", "Ouça %d min de música", "Escucha %d min de música") \
  X(MusicChalSongs, "Listen to %d songs", "Ouça %d músicas", "Escucha %d canciones") \
  X(MusicChalArtists, "Listen to %d different artists", "Ouça %d artistas diferentes", "Escucha %d artistas distintos") \
  X(MusicChalDone, "Challenge complete", "Desafio concluído", "Reto completado") \
  X(MusicChalTomorrow, "New challenge tomorrow", "Novo desafio amanhã", "Nuevo reto mañana") \
  X(Karaoke, "Karaoke", "Karaokê", "Karaoke") \
  X(KaraokeSearching, "Looking for synced lyrics…", "Procurando a letra sincronizada…", "Buscando la letra sincronizada…") \
  X(KaraokeUnsynced, "Lyrics not synced", "Letra sem sincronizar", "Letra sin sincronizar") \
  X(KaraokeNoLyrics, "No lyrics for this song. Enjoy the show!", "Sem letra para esta música. Curta o show!", "Sin letra para esta canción. ¡Disfruta del espectáculo!") \
  X(KaraokeSung, "Songs sung: %d", "Músicas cantadas: %d", "Canciones cantadas: %d") \
  X(KaraokeSource, "Synced lyrics: LRCLIB", "Letra sincronizada: LRCLIB", "Letra sincronizada: LRCLIB") \
  X(Party, "Party", "Festa", "Fiesta") \
  X(PartyMode, "Party mode", "Modo festa", "Modo fiesta") \
  X(PartyScan, "Scan with your phone and request songs. They join the queue.", "Escaneie com o celular e peça músicas. Elas entram na fila.", "Escanea con el móvil y pide canciones. Entran en la cola.") \
  X(PartyNoRequests, "Nobody has requested anything yet. Be the first!", "Ninguém pediu nada ainda. Seja o primeiro!", "Nadie ha pedido nada todavía. ¡Sé el primero!") \
  X(PartyAsked, " requested: ", " pediu: ", " pidió: ") \
  X(PartyNotFound, "Couldn't find: ", "Não encontrei: ", "No encontré: ") \
  X(PartyRequests, "Requests: %d", "Pedidos: %d", "Pedidos: %d") \
  X(PartyNoNetwork, "Connect the console to the network to use it.", "Conecte o console à rede para usar.", "Conecta la consola a la red para usarlo.") \
  X(PartyPageTitle, "Request a song", "Peça uma música", "Pide una canción") \
  X(PartyPageName, "Your name", "Seu nome", "Tu nombre") \
  X(PartyPageSong, "Song or artist", "Música ou artista", "Canción o artista") \
  X(PartyPageSend, "Request", "Pedir", "Pedir") \
  X(PartyPageNow, "Now playing", "Tocando agora", "Sonando ahora") \
  X(PartyPageNext, "Up next", "A seguir", "A continuación") \
  X(PartyPageSent, "Request sent! Watch the TV.", "Pedido enviado! Olhe a TV.", "¡Pedido enviado! Mira la tele.") \
  X(PartyPageOpen, "Party mode: request songs", "Modo festa: peça músicas", "Modo fiesta: pide canciones") \
  X(SettingMusicLevel, "Even volume (Music)", "Volume igualado (Música)", "Volumen igualado (Música)") \
  X(MusicLevelHelp, "Songs play at a similar volume: no song too quiet or too loud.", "As músicas tocam num volume parecido: nenhuma baixa demais nem alta demais.", "Las canciones suenan a un volumen parecido: ninguna demasiado baja ni demasiado alta.") \
  X(SettingMusicFade, "Transition between songs", "Transição entre músicas", "Transición entre canciones") \
  X(MusicFadeHelp, "In Music, each song fades out at the end and the next one fades in.", "Na Música, cada faixa abaixa no final e a próxima entra suave.", "En Música, cada canción baja al final y la siguiente entra suave.") \
  X(RecapMusic, "Your music", "Sua música", "Tu música") \
  X(RecapMusicTime, "of music", "de música", "de música") \
  X(RecapTopArtists, "Your top artists", "Seus artistas favoritos", "Tus artistas favoritos") \
  X(RecapTopSong, "Your song of the year", "Sua música do ano", "Tu canción del año") \
  X(ShortsLoading, "Loading more Shorts...", "Carregando mais Shorts...", "Cargando más Shorts...") \
  X(SubsNewVideos, "new videos", "vídeos novos", "vídeos nuevos") \
  X(SubsNewVideo, "new video", "vídeo novo", "vídeo nuevo") \
  X(SubsNewFrom, "from %d channels you follow · since your last visit", "de %d canais que você segue · desde a sua última visita", "de %d canales que sigues · desde tu última visita") \
  X(SubsNewFrom1, "from a channel you follow · since your last visit", "de um canal que você segue · desde a sua última visita", "de un canal que sigues · desde tu última visita") \
  X(SubsWatchNow, "Watch now", "Ver agora", "Ver ahora") \
  X(SubsSeeAll, "See all", "Ver todos", "Ver todos") \
  X(SpinTitle, "Daily spin", "Roleta do dia", "Ruleta del día") \
  X(SpinGo, "Spin", "Girar", "Girar") \
  X(SpinWon, "You won", "Você ganhou", "Ganaste") \
  X(SpinDone, "Come back tomorrow for another spin", "Volte amanhã para girar de novo", "Vuelve mañana para girar otra vez") \
  X(SpinReady, "Your daily spin is ready", "Sua roleta do dia está pronta", "Tu ruleta del día está lista") \
  X(SpinReadySub, "Progress > Today > X", "Progresso > Hoje > X", "Progreso > Hoy > X") \
  X(SpinBoost, "Double EXP for 30 min", "EXP em dobro por 30 min", "EXP doble por 30 min") \
  X(SpinChest, "Extra chest", "Baú extra", "Cofre extra") \
  X(SpinFree, "One free spin every day", "Um giro grátis por dia", "Un giro gratis cada día") \
  X(SpinLuck, "Good luck!", "Boa sorte!", "¡Suerte!") \
  X(SpinPower, "Power", "Força", "Fuerza") \
  X(SpinHold, "Hold and release to spin", "Segure e solte para girar", "Mantén y suelta para girar") \
  X(SpinStop, "Stop", "Parar", "Parar") \
  X(SpinTurns, "%d turns", "%d voltas", "%d vueltas") \
  X(SpinToday, "Today you won", "Hoje você ganhou", "Hoy ganaste") \
  X(SpinWhyXp, "Added to your level", "Somado ao seu nível", "Se suma a tu nivel") \
  X(SpinWhyTop, "Jackpot!", "Prêmio máximo!", "¡Premio mayor!") \
  X(SpinWhyShield, "Saves your streak if you miss a day", "Salva sua racha se faltar um dia", "Salva tu racha si un día no entras") \
  X(SpinWhyChest, "Open it in Progress > Today", "Abra em Progresso > Hoje", "Ábrelo en Progreso > Hoy") \
  X(SpinWhyBoost, "Watch videos now and earn double", "Assista vídeos agora e ganhe o dobro", "Ve vídeos ahora y gana el doble") \
  X(SpinBoostOn, "Double EXP: %s left", "EXP em dobro: faltam %s", "EXP doble: quedan %s") \
  X(ComboNote, "Combo x%s!", "Combo x%s!", "¡Combo x%s!") \
  X(ComboSub, "Keep watching to raise it (max x2.0)", "Continue assistindo para subir (máx. x2,0)", "Sigue viendo para subirlo (máx. x2,0)") \
  X(ComboMax, "Maximum combo: EXP x2.0", "Combo máximo: EXP x2,0", "Combo máximo: EXP x2,0") \
  X(HappyNow, "Happy hour! Double EXP", "Hora feliz! EXP em dobro", "¡Hora feliz! EXP doble") \
  X(HappySub, "Watch videos until %s", "Assista vídeos até as %s", "Ve vídeos hasta las %s") \
  X(HappyToday, "Happy hour today: %s", "Hora feliz hoje: %s", "Hora feliz hoy: %s") \
  X(HappyPill, "Happy hour x2", "Hora feliz x2", "Hora feliz x2") \
  X(RiskNote, "Your %d-day streak is in danger!", "Sua racha de %d dias está em perigo!", "¡Tu racha de %d días está en peligro!") \
  X(RiskSub, "Watch 3 videos today to save it", "Assista 3 vídeos hoje para salvá-la", "Ve 3 vídeos hoy para salvarla") \
  X(RiskBand, "Rescue %s", "Resgate %s", "Rescate %s") \
  X(SavedNote, "Streak saved! %d days", "Racha salva! %d dias", "¡Racha salvada! %d días") \
  X(SavedSub, "Welcome back", "Que bom que voltou", "Qué bueno que volviste") \
  X(RecapYear, "Your year", "Seu ano", "Tu año") \
  X(RecapProgress, "Your progress this year", "Seu progresso este ano", "Tu progreso este año") \
  X(RecapShare, "Take a photo and share it", "Tire uma foto e compartilhe", "Sácale una foto y compártelo") \
  X(MusicAchNew, "Music", "Música", "Música") \
  X(GroupYtMusic, "YT Music", "YT Music", "YT Music") \
  X(SettingMusicVisual, "Visualizer", "Visualizador", "Visualizador") \
  X(MusicVisualHelp, "Bars and a glow that dance with the song on the Music screen.", "Barras e brilho que dançam com a música na tela da Música.", "Barras y brillo que bailan con la canción en la pantalla de Música.") \
  X(HomeFeatured, "Featured", "Destaque", "Destacado") \
  X(HomeWatchNow, "Watch now", "Assistir agora", "Ver ahora") \
  X(HomePreview, "Preview", "Prévia", "Vista previa") \
  X(HomeTimeLeft, "min left", "min restantes", "min restantes") \
  X(SettingSurroundLevel, "Surround depth", "Envolvência", "Envolvente") \
  X(SurroundLevelClassic, "Classic (as before)", "Clássico (como antes)", "Clásico (como antes)") \
  X(SurroundLevelNormal, "Normal", "Normal", "Normal") \
  X(SurroundLevelIntense, "Intense", "Intenso", "Intenso") \
  X(SurroundLevelHelp, "Normal and Intense send more ambience and side sounds to the rear speakers, each one slightly different, so the sound wraps around you. Classic is the previous sound, in case something sounds wrong.", "Normal e Intenso mandam mais ambiente e sons dos lados para os alto-falantes traseiros, cada um um pouco diferente, para o som te envolver. Clássico é o som anterior, caso algo soe estranho.", "Normal e Intenso mandan más ambiente y sonidos de los lados a los parlantes traseros, cada uno un poco distinto, para que el sonido te envuelva. Clásico es el sonido anterior, por si algo suena raro.") \
  X(SettingSpeakerTest, "Speaker test", "Teste dos alto-falantes", "Prueba de parlantes") \
  X(SpeakerTestStart, "Press A", "Aperte A", "Pulsa A") \
  X(SpeakerTestStop, "Playing · A stops", "Tocando · A para", "Sonando · A detiene") \
  X(SpeakerTestHelp, "A noise plays on each speaker in turn. Check that each one sounds from the right place and at a similar volume; fix it with the levels below.", "Um ruído toca em cada alto-falante, um de cada vez. Veja se cada um soa no lugar certo e com volume parecido; ajuste com os níveis abaixo.", "Suena un ruido en cada parlante, uno a la vez. Revisa que cada uno suene en su lugar y con volumen parecido; ajústalo con los niveles de abajo.") \
  X(SettingSpkCenter, "Center level", "Nível do centro", "Nivel del centro") \
  X(SettingSpkRear, "Rear level", "Nível traseiro", "Nivel traseros") \
  X(SettingSpkSub, "Subwoofer level", "Nível do subwoofer", "Nivel del subwoofer") \
  X(SpkLevelHelp, "Left and right change the level (±6 dB) and play that speaker so you can compare it with the front ones.", "Esquerda e direita mudam o nível (±6 dB) e tocam esse alto-falante para comparar com os da frente.", "Izquierda y derecha cambian el nivel (±6 dB) y hacen sonar ese parlante para compararlo con los de adelante.") \
  X(SpkFL, "Front left", "Frontal esquerdo", "Frontal izquierdo") \
  X(SpkFR, "Front right", "Frontal direito", "Frontal derecho") \
  X(SpkC, "Center", "Centro", "Centro") \
  X(SpkLFE, "Subwoofer", "Subwoofer", "Subwoofer") \
  X(SpkBL, "Rear left", "Traseiro esquerdo", "Trasero izquierdo") \
  X(SpkBR, "Rear right", "Traseiro direito", "Trasero derecho") \
  X(SpkRears, "Rear", "Traseiros", "Traseros") \
  X(SettingMusicSync, "Synced lyrics (karaoke)", "Letra sincronizada (karaokê)", "Letra sincronizada (karaoke)") \
  X(MusicSyncHelp, "Karaoke looks up the song title and artist on lrclib.net to get lyrics with timing.", "O karaokê procura o título e o artista em lrclib.net para ter a letra com tempo.", "El karaoke busca el título y el artista en lrclib.net para tener la letra con tiempos.") \
  X(SettingMusicMini, "Background mini player", "Miniplayer em segundo plano", "Mini reproductor en segundo plano") \
  X(MusicMiniOff, "Off", "Desligado", "Apagado") \
  X(MusicMiniCard, "Floating card", "Cartão flutuante", "Tarjeta flotante") \
  X(MusicMiniDisc, "Spinning disc", "Disco girando", "Disco giratorio") \
  X(MusicMiniIsland, "Top island", "Ilha no topo", "Isla arriba") \
  X(MusicMiniHelp, "Press B on the song screen and the music keeps playing while you browse. R3 opens the song, L3 stops it; the card and the disc move with the right stick.", "Aperte B na tela da música e ela continua tocando enquanto você navega. R3 abre a música, L3 para; o cartão e o disco se movem com o analógico direito.", "Pulsa B en la pantalla de la canción y la música sigue sonando mientras navegas. R3 abre la canción, L3 la para; la tarjeta y el disco se mueven con el stick derecho.") \
  X(SettingMusicButtons, "Song buttons", "Botões da música", "Botones de la canción") \
  X(SettingMenuIcons, "Menu icons", "Ícones do menu", "Iconos del menú") \
  X(MenuIconsClassic, "Classic", "Clássico", "Clásico") \
  X(MenuIconsMedia, "Media", "Multimídia", "Multimedia") \
  X(MenuIconsGamer, "Gamer", "Gamer", "Gamer") \
  X(MenuIconsTiles, "Color tiles", "Mosaicos de cor", "Mosaicos de color") \
  X(MenuIconsHelp, "Icons of the side menu. Each one moves when the selector reaches it.", "Ícones do menu lateral. Cada um se mexe quando o seletor chega nele.", "Iconos del menú lateral. Cada uno se mueve cuando el selector llega a él.") \
  X(MusicButtonsClassic, "Classic", "Clássico", "Clásico") \
  X(MusicButtonsA, "Two rows", "Duas fileiras", "Dos filas") \
  X(MusicButtonsB, "Compact", "Compacto", "Compacta") \
  X(MusicButtonsHelp, "How the buttons under the song are arranged. Two rows: big Play in the middle, likes next to the title.", "Como ficam os botões embaixo da música. Duas fileiras: Play grande no meio e os joinhas ao lado do título.", "Cómo se ordenan los botones bajo la canción. Dos filas: Play grande en el centro y los «me gusta» junto al título.") \
  X(SettingVisBars, "  Bars", "  Barras", "  Barras") \
  X(SettingVisAura, "  Glow", "  Brilho", "  Brillo") \
  X(SettingVisPulse, "  Pulsing cover", "  Capa que pulsa", "  Portada que late") \
  X(SettingVisEq, "  Equalizer in the queue", "  Equalizador na fila", "  Ecualizador en la cola") \
  X(VisBarsHelp, "Bars that dance with the song under the cover.", "Barras que dançam com a música embaixo da capa.", "Barras que bailan con la canción debajo de la portada.") \
  X(VisAuraHelp, "A colored glow around the cover that grows with the bass.", "Um brilho colorido em volta da capa que cresce com o grave.", "Un brillo de color alrededor de la portada que crece con los graves.") \
  X(VisPulseHelp, "The cover beats a little with each hit of the song.", "A capa pulsa um pouco a cada batida.", "La portada late un poco con cada golpe de la canción.") \
  X(VisEqHelp, "Small moving bars on the song playing in the queue.", "Barrinhas que se mexem na música que toca na fila.", "Barritas que se mueven en la canción que suena en la cola.") \
  X(Chapter, "Chapter", "Capítulo", "Capítulo") X(Chapters, "Chapters", "Capítulos", "Capítulos") \
  X(ChapterOf, "of", "de", "de") X(ChapterJump, "Jump here", "Ir para aqui", "Ir aquí") \
  X(MostWatchedJump, "Jumped to the most watched part", "Pulou para a parte mais vista", "Saltaste a lo más visto") \
  X(ProgGiveHeart, "Give a heart", "Dar coração", "Dar corazón") \
  X(ProgHeartSent, "Heart sent!", "Coração enviado!", "¡Corazón enviado!") \
  X(ProgHeartAlready, "You already gave one today", "Você já deu um hoje", "Ya le diste uno hoy") \
  X(ProgHeartSelf, "You can't give yourself hearts", "Você não pode se dar corações", "No puedes darte corazones") \
  X(ProgHeartLevel, "Reach level 3 to give hearts", "Chegue ao nível 3 para dar corações", "Llega al nivel 3 para dar corazones") \
  X(ProgHeartLimit, "You gave 10 hearts today", "Você deu 10 corações hoje", "Ya diste 10 corazones hoy") \
  X(ProgHeartFail, "Could not send. Try again.", "Não deu para enviar. Tente de novo.", "No se pudo enviar. Inténtalo de nuevo.") \
  X(ProgHeartSending, "Sending…", "Enviando…", "Enviando…") \
  X(ProgHearts, "Hearts", "Corações", "Corazones") \
  X(ProgHeartsLeft, "%d more for +100 XP", "Faltam %d para +100 EXP", "Faltan %d para +100 EXP") \
  X(ProgHeartsXp, "10 hearts received", "10 corações recebidos", "10 corazones recibidos") \
  X(ProgHeartsRule, "One a day per player · 10 hearts = +100 XP", "Um por dia a cada jogador · 10 corações = +100 EXP", "Uno al día por jugador · 10 corazones = +100 EXP") \
  X(ProfStreak, "Streak", "Sequência", "Racha") \
  X(ProfDays, "%d days", "%d dias", "%d días") \
  X(ProfBest, "Best: %d", "Melhor: %d", "Mejor: %d") \
  X(ProfVideos, "Videos watched", "Vídeos assistidos", "Vídeos vistos") \
  X(ProfMinutes, "%d minutes", "%d minutos", "%d minutos") \
  X(ProfAch, "Achievements", "Conquistas", "Logros") \
  X(ProfAchNone, "No achievements yet", "Nenhuma conquista ainda", "Aún sin logros") \
  X(ProfPoints, "Points", "Pontos", "Puntos") \
  X(ProfOther, "Other player", "Outro jogador", "Otro jugador") \
  X(FrTab, "My friends", "Meus amigos", "Mis amigos") \
  X(FrAdd, "Add friend", "Adicionar amigo", "Agregar amigo") \
  X(FrAccept, "Accept", "Aceitar", "Aceptar") \
  X(FrDecline, "Decline", "Recusar", "Rechazar") \
  X(FrSent, "Friend request sent", "Solicitação de amizade enviada", "Solicitud de amistad enviada") \
  X(FrPending, "Request sent", "Solicitação enviada", "Solicitud enviada") \
  X(FrFriends, "Friends", "Amigos", "Amigos") \
  X(FrNowFriends, "You're friends now!", "Agora vocês são amigos!", "¡Ahora son amigos!") \
  X(FrWantsYou, "Wants to be your friend", "Quer ser seu amigo", "Quiere ser tu amigo") \
  X(FrSelf, "That's you", "Esse é você", "Ese eres tú") \
  X(FrFail, "Couldn't send it. Try again.", "Não deu para enviar. Tente de novo.", "No se pudo enviar. Inténtalo de nuevo.") \
  X(FrLimit, "Your friends list is full (50)", "Sua lista de amigos está cheia (50)", "Tu lista de amigos está llena (50)") \
  X(FrBusy, "Too many requests today", "Muitas solicitações hoje", "Demasiadas solicitudes hoy") \
  X(FrRequests, "Requests (%d)", "Solicitações (%d)", "Solicitudes (%d)") \
  X(FrCount, "Friends (%d)", "Amigos (%d)", "Amigos (%d)") \
  X(FrEmpty, "No friends yet", "Ainda sem amigos", "Aún no tienes amigos") \
  X(FrEmptyBody, "Open the weekly or global top, choose a player with A and press X to send a friend request. When they accept, you can challenge them to duels.", "Abra o top semanal ou global, escolha um jogador com A e aperte X para enviar uma solicitação de amizade. Quando ele aceitar, vocês podem se desafiar em duelos.", "Abre el top semanal o global, elige un jugador con A y pulsa X para enviarle una solicitud de amistad. Cuando la acepte, podrán retarse a duelos.") \
  X(FrLoading, "Loading friends…", "Carregando amigos…", "Cargando amigos…") \
  X(FrOffline, "Couldn't load your friends. Press X to retry.", "Não deu para carregar seus amigos. Aperte X para tentar de novo.", "No se pudieron cargar tus amigos. Pulsa X para reintentar.") \
  X(FrAway, "%d days without playing", "%d dias sem jogar", "%d días sin conectarse") \
  X(FrActive, "Active recently", "Ativo recentemente", "Activo hace poco") \
  X(FrRemove, "Remove friend", "Remover amigo", "Eliminar amigo") \
  X(FrRemoveAsk, "Press A again to remove", "Aperte A de novo para remover", "Pulsa A otra vez para eliminar") \
  X(FrRemoved, "Friend removed", "Amigo removido", "Amigo eliminado") \
  X(FrDeclined, "Request declined", "Solicitação recusada", "Solicitud rechazada") \
  X(FrSending, "Sending…", "Enviando…", "Enviando…") \
  X(DuelXp, "XP duel", "Duelo de EXP", "Duelo de EXP") \
  X(DuelStreak, "Streak duel", "Duelo de sequência", "Duelo de racha") \
  X(DuelXpRule, "Who earns more XP in 7 days", "Quem ganha mais EXP em 7 dias", "Quién gana más EXP en 7 días") \
  X(DuelStreakRule, "Longest streak when 7 days end", "Maior sequência ao fim de 7 dias", "Racha más larga al terminar los 7 días") \
  X(DuelStart, "Challenge", "Desafiar", "Retar") \
  X(DuelAgain, "Challenge again", "Desafiar de novo", "Retar otra vez") \
  X(DuelYou, "You", "Você", "Tú") \
  X(DuelDays, "%d days left", "Faltam %d dias", "Quedan %d días") \
  X(DuelHours, "%d h left", "Faltam %d h", "Quedan %d h") \
  X(DuelWinning, "You're winning", "Você está ganhando", "Vas ganando") \
  X(DuelLosing, "You're losing", "Você está perdendo", "Vas perdiendo") \
  X(DuelTied, "Tied", "Empatados", "Empatados") \
  X(DuelWon, "You won!", "Você venceu!", "¡Ganaste!") \
  X(DuelLost, "You lost", "Você perdeu", "Perdiste") \
  X(DuelTie, "It's a tie", "Empate", "Empate") \
  X(DuelSent, "Challenge sent!", "Desafio enviado!", "¡Reto enviado!") \
  X(DuelAlready, "You already have a duel of this kind", "Já existe um duelo desse tipo", "Ya tienen un duelo de este tipo") \
  X(DuelLimit, "Too many duels at once (6)", "Muitos duelos ao mesmo tempo (6)", "Demasiados duelos a la vez (6)") \
  X(DuelNone, "No duel yet", "Nenhum duelo ainda", "Aún no hay duelo") \
  X(FrBoardTab, "Friends", "Amigos", "Amigos") \
  X(NoteShare, "%s recommends you a video", "%s recomenda um vídeo", "%s te recomienda un vídeo") \
  X(ShareDo, "Recommend", "Recomendar", "Recomendar") \
  X(ShareHelp, "Send this video to a friend", "Mande este vídeo para um amigo", "Envía este vídeo a un amigo") \
  X(ShareTitle, "Recommend to a friend", "Recomendar a um amigo", "Recomendar a un amigo") \
  X(ShareNoFriends, "You have no friends yet. Add them in Progress, under Friends.", "Você ainda não tem amigos. Adicione em Progresso, na aba Amigos.", "Aún no tienes amigos. Agrégalos en Progreso, en Amigos.") \
  X(ShareSent, "Recommended!", "Recomendado!", "¡Recomendado!") \
  X(ShareLimit, "That's enough recommendations for today", "Chega de recomendações por hoje", "Ya no puedes recomendar más hoy") \
  X(ShareNotFriends, "You're no longer friends", "Vocês não são mais amigos", "Ya no sois amigos") \
  X(ShareCount, "Recommended for you (%d)", "Recomendados para você (%d)", "Recomendados para ti (%d)") \
  X(ShareFrom, "from %s", "de %s", "de %s") \
  X(ShareVideo, "Video", "Vídeo", "Vídeo") \
  X(ShareWatch, "Watch", "Assistir", "Ver") \
  X(ReactDo, "React", "Reagir", "Reaccionar") \
  X(ReactTo, "React to %s", "Reagir a %s", "Reacciona a %s") \
  X(ReactSend, "Send", "Enviar", "Enviar") \
  X(ReactSent, "Reaction sent!", "Reação enviada!", "¡Reacción enviada!") \
  X(ReactWait, "Wait a few minutes to react again", "Espere uns minutos para reagir de novo", "Espera unos minutos para reaccionar otra vez") \
  X(NoteShareSub, "Open it in Friends", "Abra em Amigos", "Ábrelo en Amigos") \
  X(NoteReact, "%s reacted to you", "%s reagiu a você", "%s te ha reaccionado") \
  X(ReactFire, "On fire!", "Pegando fogo!", "¡Fuego!") \
  X(ReactHeart, "Sends you a heart", "Te manda um coração", "Te manda un corazón") \
  X(ReactStar, "You're a star!", "Você é uma estrela!", "¡Eres una estrella!") \
  X(ReactGG, "GG!", "GG!", "¡GG!") \
  X(NoteFrPassed, "%s passed you this week", "%s passou você nesta semana", "%s te ha superado esta semana") \
  X(NoteFrPassedSub, "Challenge them to a duel in Friends", "Desafie para um duelo em Amigos", "Rétalo a un duelo en Amigos") \
  X(FrPerks, "As friends you can:", "Como amigos vocês podem:", "Como amigos podréis:") \
  X(FrPerkBoard, "Compare XP every week", "Comparar a EXP toda semana", "Compararos en EXP cada semana") \
  X(BdEnds, "Ends in %s", "Termina em %s", "Termina en %s") \
  X(BdBehind, "You are %d XP behind %s", "Você está a %d EXP de %s", "Estás a %d EXP de %s") \
  X(BdFollows, "%s is %d XP behind you", "%s vem atrás, a %d", "%s te sigue a %d") \
  X(BdTop, "You are in first place", "Você está em primeiro lugar", "Vas en primer lugar") \
  X(BdTied, "You are tied with %s", "Você está empatado com %s", "Vas a la par de %s") \
  X(BdTheyLead, "%s leads you by %d XP", "%s tem %d EXP a mais que você", "%s te lleva %d EXP") \
  X(BdYouLead, "You are %d XP ahead of %s", "Você tem %d EXP a mais que %s", "Llevas %d EXP más que %s") \
  X(BdPassed, "You passed %s", "Você passou %s", "Pasaste a %s") \
  X(BdJoin, "Earn XP to join the race", "Ganhe EXP para entrar na corrida", "Gana EXP para entrar en la carrera") \
  X(BdInvite, "Invite a friend", "Convidar um amigo", "Invitar a un amigo") \
  X(BdGhost, "Your next rival could be here", "Aqui pode estar seu próximo rival", "Aquí puede ir tu próximo rival") \
  X(TdWay, "My path", "Meu caminho", "Mi camino") \
  X(TdInfo, "Details", "Detalhes", "Detalles") \
  X(TdGot, "Already yours", "Já é seu", "Ya es tuyo") \
  X(TdLack, "%d XP to go", "Faltam %d EXP", "Faltan %d EXP") \
  X(TdGoalDone, "Goal reached today!", "Meta de hoje cumprida!", "¡Meta de hoy cumplida!") \
  X(TdMisDone, "Completed!", "Concluída!", "¡Completada!") \
  X(TdAgain, "Hit it again!", "Bata de novo!", "¡Otra vez!") \
  X(TdAlmost, "Almost open!", "Está quase!", "¡Ya casi!") \
  X(TdRank, "Rank", "Patente", "Rango") \
  X(TdNext, "Next reward", "Próximo prêmio", "Siguiente premio") \
  X(TdView, "Other view", "Outra vista", "Otra vista") \
  X(CoItems, "See items", "Ver itens", "Ver objetos") \
  X(CoUse, "Use", "Usar", "Usar") \
  X(CoNextCat, "Next category", "Próxima categoria", "Otra categoría") \
  X(CoTotal, "Collection: %d of %d", "Coleção: %d de %d", "Colección: %d de %d") \
  X(CoDescColor, "Changes the color of the whole app.", "Muda a cor de todo o app.", "Cambia el color de toda la app.") \
  X(CoDescEffect, "Moves in the background of the home screen.", "Se mexe no fundo da tela inicial.", "Se mueve en el fondo del inicio.") \
  X(CoDescFrame, "Goes around your picture. Other players see it.", "Fica em volta da sua foto. Os outros jogadores veem.", "Va alrededor de tu foto. La ven los demás jugadores.") \
  X(CoDescTitle, "Appears under your name in the rankings.", "Aparece embaixo do seu nome no top.", "Sale debajo de tu nombre en el top.") \
  X(CoHowChest, "It comes out of the daily chest. Open it every day.", "Sai do baú diário. Abra todos os dias.", "Sale en el cofre diario. Ábrelo cada día.") \
  X(CoHowPass, "It is the last prize of its month's pass.", "É o último prêmio do passe do mês.", "Es el último premio del pase de su mes.") \
  X(CoHowSeason, "It unlocks by playing on its special date.", "É liberado ao usar o app na data especial.", "Se desbloquea al usar la app en su fecha especial.") \
  X(CoHowLevel, "Opens at level %d. You need %d more XP.", "Abre no nível %d. Faltam %d EXP.", "Se abre en el nivel %d. Te faltan %d EXP.") \
  X(FrReqsShort, "Requests", "Solicitações", "Solicitudes") \
  X(FrAwayShort, "Away %d d", "Há %d dias fora", "Hace %d días") \
  X(FrPick, "Choose", "Escolher", "Elegir") \
  X(FrSeeProfile, "See profile", "Ver perfil", "Ver perfil") \
  X(FrRemoveX, "Press X again to remove", "Aperte X de novo para remover", "Pulsa X otra vez para eliminar") \
  X(FrInviteBody, "Share your code or search for a friend to start a duel.", "Compartilhe seu código ou procure um amigo para começar um duelo.", "Comparte tu código o busca a un amigo para empezar un duelo.") \
  X(CoDescBar, "Changes the video progress bar in the Classic, Glass and Minimal styles.", "Muda a barra do vídeo nos estilos Clássico, Vidro e Mínimo.", "Cambia la barra del video en los estilos Clásico, Cristal y Mínimo.") \
  X(BdGoMe, "Go to my place", "Ir ao meu lugar", "Ir a mi puesto") \
  X(ProfYours, "Yours: %d days", "A sua: %d dias", "La tuya: %d días") \
  X(ProfBehind, "%d XP ahead of you", "%d EXP à sua frente", "Te lleva %d EXP") \
  X(ProfAhead, "You lead by %d XP", "Você tem %d EXP a mais", "Le llevas %d EXP") \
  X(ProfEach, "about %d min per video", "uns %d min por vídeo", "unos %d min por vídeo") \
  X(ProfAchLeft, "%d left to earn", "Faltam %d", "Faltan %d") \
  X(ProfMedals, "Medals", "Medalhas", "Medallas") \
  X(ProfMedLocked, "Locked", "Bloqueada", "Bloqueada") \
  X(ProfHeartDone, "Heart given today", "Coração dado hoje", "Corazón dado hoy") \
  X(ProfDuelTo, "Challenge %s", "Desafie %s", "Reta a %s") \
  X(ProgVideosShort, "Videos", "Vídeos", "Vídeos") \
  X(ReactFireN, "Fire", "Fogo", "Fuego") \
  X(ReactHeartN, "Heart", "Coração", "Corazón") \
  X(ReactStarN, "Star", "Estrela", "Estrella") \
  X(ProfFriendsN, "%d friends", "%d amigos", "%d amigos") \
  X(ProfDuelsWon, "%d duels won", "%d duelos ganhos", "%d duelos ganados") \
  X(FrBoardNote, "You and your friends · XP this week", "Você e seus amigos · EXP desta semana", "Tú y tus amigos · EXP de esta semana") \
  X(NoteFrReq, "%s wants to be your friend", "%s quer ser seu amigo", "%s quiere ser tu amigo") \
  X(NoteFrReqSub, "Accept it in Progress > Friends", "Aceite em Progresso > Amigos", "Acéptala en Progreso > Amigos") \
  X(NoteFrOk, "%s accepted your request", "%s aceitou sua solicitação", "%s aceptó tu solicitud") \
  X(NoteFrOkSub, "Challenge them to a duel in Progress > Friends", "Desafie para um duelo em Progresso > Amigos", "Rétalo a un duelo en Progreso > Amigos") \
  X(NoteDuel, "%s challenged you to a duel", "%s desafiou você para um duelo", "%s te retó a un duelo") \
  X(NoteDuelWon, "You won the duel against %s!", "Você venceu o duelo contra %s!", "¡Ganaste el duelo contra %s!") \
  X(NoteDuelLost, "%s won the duel", "%s venceu o duelo", "%s ganó el duelo") \
  X(NoteDuelTie, "Tie against %s", "Empate contra %s", "Empate contra %s") \
  X(NoteDuelInvite, "Invite another friend with your code: +%d XP", "Convide outro amigo com seu código: +%d EXP", "Invita a otro amigo con tu código: +%d EXP") \
  X(NoteDuelAgain, "Challenge them again in Progress > Friends", "Desafie de novo em Progresso > Amigos", "Rétalo otra vez en Progreso > Amigos") \
  X(FrBlock, "Block", "Bloquear", "Bloquear") \
  X(FrUnblock, "Unblock", "Desbloquear", "Desbloquear") \
  X(FrBlockAsk, "Press Y again to block", "Aperte Y de novo para bloquear", "Pulsa Y otra vez para bloquear") \
  X(FrBlockedBadge, "Blocked", "Bloqueado", "Bloqueado") \
  X(FrBlockedMsg, "Player blocked", "Jogador bloqueado", "Jugador bloqueado") \
  X(FrUnblocked, "Player unblocked", "Jogador desbloqueado", "Jugador desbloqueado") \
  X(FrClosed, "This player doesn't accept requests", "Esse jogador não aceita solicitações", "Este jugador no acepta solicitudes") \
  X(FrReqOff, "You won't receive friend requests", "Você não vai receber solicitações", "Ya no recibirás solicitudes") \
  X(FrReqOn, "You can receive friend requests again", "Você pode receber solicitações de novo", "Puedes volver a recibir solicitudes") \
  X(FrGetReqs, "Receive friend requests", "Receber solicitações de amizade", "Recibir solicitudes de amistad") \
  X(FrGetReqsHelp, "When this is off, nobody can send you new requests. Your friends and duels stay as they are. In a player's profile you can also block them with Y: they won't be able to send you requests or challenge you, and they won't be told.", "Desligado, ninguém pode enviar novas solicitações. Seus amigos e duelos continuam iguais. No perfil de um jogador você também pode bloqueá-lo com Y: ele não poderá enviar solicitações nem desafiar você, e não será avisado.", "Si lo desactivas, nadie podrá enviarte solicitudes nuevas. Tus amigos y duelos siguen igual. En el perfil de un jugador también puedes bloquearlo con Y: no podrá enviarte solicitudes ni retarte, y no se le avisa.") \
  X(FrToggle, "Change", "Mudar", "Cambiar") \
  X(ProgSaveIn, "Saving in %s", "Salva em %s", "Se guarda en %s") \
  X(ProgSaved, "Progress saved", "Progresso salvo", "Progreso guardado") \
  X(ProgSaving, "Saving…", "Salvando…", "Guardando…") \
  X(ProgGuestChip, "Guest · not saved", "Convidado · sem salvar", "Invitado · sin guardar") \
  X(ProgGuestWaiting, "%d XP waiting for your account", "%d EXP esperando sua conta", "%d EXP esperando a tu cuenta") \
  X(ProgBandTitle, "Your welcome gift is waiting", "Seu presente de boas-vindas te espera", "Tu regalo de bienvenida te espera") \
  X(ProgBandBody, "Sign in: +300 XP, a streak shield and your %d XP", "Entre: +300 EXP, um protetor de sequência e seus %d EXP", "Inicia sesión: +300 EXP, un protector de racha y tus %d EXP") \
  X(ProgBandBody0, "Sign in: +300 XP and a streak shield", "Entre: +300 EXP e um protetor de sequência", "Inicia sesión: +300 EXP y un protector de racha") \
  X(ProgSignInBtn, "Sign in", "Entrar", "Iniciar sesión") \
  X(ProgGuestToast, "+%d XP not saved", "+%d EXP sem salvar", "+%d EXP sin guardar") \
  X(ProgGuestToastBody, "You have %d XP. Sign in so you don't lose them.", "Você tem %d EXP. Entre para não perder.", "Llevas %d EXP. Inicia sesión para no perderlos.") \
  X(ProgUnlockTitle, "What you unlock", "O que você desbloqueia", "Lo que desbloqueas") \
  X(ProgPerkGift, "+300 XP gift", "Presente +300 EXP", "Regalo +300 EXP") \
  X(ProgPerkStreak, "Daily streak", "Sequência diária", "Racha diaria") \
  X(ProgPerkLeague, "Weekly league", "Liga semanal", "Liga semanal") \
  X(ProgPerkChest, "Daily chest", "Baú diário", "Cofre diario") \
  X(ProgGuestSaves, "Your %d XP will be saved", "Seus %d EXP serão salvos", "Tus %d EXP se guardan al entrar") \
  X(ProgGuestSaved, "XP from before signing in", "EXP de antes de entrar", "EXP de antes de iniciar sesión") \
  X(ProgShieldGift, "+1 streak shield", "+1 protetor de sequência", "+1 protector de racha") \
  X(ProgWelcomeGift, "welcome gift", "presente de boas-vindas", "regalo de bienvenida") \
  X(ProgOnlyToday, "today only", "só hoje", "solo hoy") \
  X(ProgChestHome, "Your daily chest is ready", "Seu baú diário está pronto", "Tu cofre diario está listo") \
  X(ProgChestDone, "Chest opened", "Baú aberto", "Cofre abierto") \
  X(ProgChestIn, "Opens in %s", "Abre em %s", "Se abre en %s") \
  X(ProgMissionsIn, "New missions in %s", "Novas missões em %s", "Nuevas misiones en %s") \
  X(MusicChalIn, "New challenge in %s", "Novo desafio em %s", "Nuevo reto en %s") \
  X(ProgChestBack, "Come back tomorrow", "Volte amanhã", "Vuelve mañana") \
  X(ProgOpen, "Open", "Abrir", "Abrir") \
  X(ProgToPass, "%d XP to pass", "%d EXP para passar", "%d EXP para pasar a") \
  X(ProgInPromo, "In the promotion zone", "Na zona de subida", "En zona de ascenso") \
  X(ProgJoinLeague, "Climb the weekly league", "Suba na liga semanal", "Sube en la liga semanal") \
  X(ProgGoalLeft, "%d XP left today", "Faltam %d EXP hoje", "Faltan %d EXP hoy") \
  X(ProgChestOpen, "Open chest", "Abrir baú", "Abrir cofre") \
  X(ProgChestLater, "Later", "Depois", "Más tarde") \
  X(ProgChestContinue, "Continue", "Continuar", "Continuar") \
  X(ProgChestBig, "Big chest!", "Baú grande!", "¡Cofre grande!") \
  X(ProgChestNew, "New item", "Item novo", "Objeto nuevo") \
  X(ProgChestTomorrow, "Come back tomorrow for another chest", "Volte amanhã para outro baú", "Vuelve mañana por otro cofre") \
  X(ProgChestExtra, "Extra chests: %d", "Baús extras: %d", "Cofres extra: %d") \
  X(ProgChestHint, "Day 7 is a big chest. Skip a day and the calendar starts over.", "O dia 7 é um baú grande. Se pular um dia, o calendário recomeça.", "El día 7 es un cofre grande. Si te saltas un día, el calendario vuelve a empezar.") \
  X(ProgShield, "Streak shield", "Protetor de racha", "Protector de racha") \
  X(ProgShields, "Streak shields", "Protetores de racha", "Protectores de racha") \
  X(ProgShieldHelp, "If you miss a day, a shield keeps your streak alive. You can carry 2: they come from chests, the monthly pass and finishing the 3 weekly missions.", "Se faltar um dia, um protetor mantém sua racha. Você pode guardar 2: eles saem nos baús, no passe do mês e ao completar as 3 missões da semana.", "Si faltas un día, un protector mantiene tu racha. Puedes guardar 2: salen en los cofres, en el pase del mes y al completar las 3 misiones de la semana.") \
  X(ProgPass, "Monthly pass", "Passe do mês", "Pase del mes") \
  X(ProgPassTier, "Tier %d of 30", "Degrau %d de 30", "Escalón %d de 30") \
  X(ProgPassDays, "%d days left", "Faltam %d dias", "Quedan %d días") \
  X(ProgPassFinal, "Final prize", "Prêmio final", "Premio final") \
  X(ProgPassOnly, "Only this month", "Só neste mês", "Solo este mes") \
  X(ProgPassHelp, "Every 80 XP you earn this month climbs a tier.", "Cada 80 EXP que você ganha no mês sobe um degrau.", "Cada 80 EXP que ganas este mes sube un escalón.") \
  X(ProgPassDone, "Pass complete!", "Passe completo!", "¡Pase completo!") \
  X(ProgWhyChest, "Chest", "Baú", "Cofre") \
  X(ProgPassReward, "Pass tier %d", "Degrau %d do passe", "Escalón %d del pase") \
  X(ProgNoteShieldGot, "You got a streak shield", "Você ganhou um protetor de racha", "Has ganado un protector de racha") \
  X(ProgNoteShieldUsed, "Shield used: your streak is safe", "Protetor usado: sua racha está salva", "Protector usado: tu racha está a salvo") \
  X(ProgNoteLost, "You lost your %d-day streak", "Você perdeu sua racha de %d dias", "Perdiste tu racha de %d días") \
  X(ProgNoteLostSub, "A streak shield saves it next time", "Um protetor de racha a salva da próxima vez", "Un protector de racha la salva la próxima vez") \
  X(ProgNotePassed, "%s passed you in your league", "%s passou você na liga", "%s te ha pasado en la liga") \
  X(ProgNotePassedSub, "Watch a few videos to win your place back", "Assista alguns vídeos para recuperar sua posição", "Mira unos vídeos para recuperar tu puesto") \
  X(ProgNoteNear, "Only %d XP to the next level", "Faltam só %d EXP para o próximo nível", "Solo te faltan %d EXP para el siguiente nivel") \
  X(ProgNoteUp, "You moved up to the %s league!", "Você subiu para a liga %s!", "¡Subiste a la liga %s!") \
  X(ProgNoteDown, "You dropped to the %s league", "Você caiu para a liga %s", "Bajaste a la liga %s") \
  X(ProgNoteLeagueSub, "A new week has started", "Uma nova semana começou", "Ha empezado una nueva semana") \
  X(ProgNoteChest, "Your daily chest is waiting in Progress", "Seu baú diário espera em Progresso", "Tu cofre diario te espera en Progreso") \
  X(ProgLeagueUp, "Top %d move up", "Os %d primeiros sobem", "Los %d primeros suben") \
  X(ProgLeagueDown, "bottom %d move down", "os %d últimos descem", "los %d últimos bajan") \
  X(ProgLeagueEnds, "ends in %d days", "termina em %d dias", "termina en %d días") \
  X(ProgLeagueWait, "Watch something this week to join your league group", "Assista algo nesta semana para entrar no seu grupo da liga", "Mira algo esta semana para entrar en tu grupo de la liga") \
  X(ProgAchCollect, "Collect every item: %s", "Colete todos os itens: %s", "Consigue todos los objetos: %s") \
  X(SettingCache, "Cache (press A to clear)", "Cache (A para esvaziar)", "Caché (A para vaciar)") \
  X(CacheCleared, "Cache cleared", "Cache esvaziado", "Caché vaciada")   X(UsbPill, "Running from USB", "Executando do USB", "Ejecutando desde USB")   X(UsbTitle, "Replay 360 is on a USB drive", "O Replay 360 está num pendrive", "Replay 360 está en una memoria USB")   X(UsbBody, "Copy the Replay360 folder to the console's hard drive and open it from there. From USB, the cache, downloads and updates are slower or can fail.", "Copie a pasta Replay360 para o disco rígido do console e abra de lá. Pelo USB, o cache, os downloads e as atualizações ficam mais lentos ou podem falhar.", "Copia la carpeta Replay360 al disco duro de la consola y ábrela desde ahí. Desde un USB, la caché, las descargas y las actualizaciones van más lentas o pueden fallar.")   X(UsbStep1, "Copy the Replay360 folder", "Copie a pasta Replay360", "Copia la carpeta Replay360")   X(UsbStep2, "Paste it on the hard drive", "Cole no disco rígido", "Pégala en el disco duro")   X(UsbStep3, "Open default.xex from there", "Abra o default.xex de lá", "Abre default.xex desde ahí")   X(UsbHardDrive, "Hard drive", "Disco rígido", "Disco duro")   X(UsbOk, "Got it", "Entendi", "Entendido")   X(CacheFullTitle, "Cache almost full", "Cache quase cheio", "La caché está casi llena")   X(CacheFullBody, "Clear it to free space and keep Replay 360 fast. Thumbnails and videos will download again when needed.", "Esvazie para liberar espaço e manter o Replay 360 rápido. Miniaturas e vídeos serão baixados de novo quando precisar.", "Vacíala para liberar espacio y que Replay 360 siga rápido. Las miniaturas y los vídeos se volverán a descargar cuando hagan falta.")   X(CacheClearNow, "Clear cache", "Esvaziar cache", "Vaciar caché")   X(Progress, "Progress", "Progresso", "Progreso")   X(ProgProfile, "Profile", "Perfil", "Perfil")   X(ProgWeekly, "This week", "Semana", "Semana")   X(ProgGlobal, "Global top", "Top global", "Top global")   X(ProgItems, "Items", "Itens", "Objetos")   X(ProgLevel, "Level", "Nível", "Nivel")   X(ProgXp, "XP", "EXP", "EXP")   X(ProgToNext, "to level", "para o nível", "para el nivel")   X(ProgStreakDays, "day streak", "dias seguidos", "días de racha")   X(ProgBest, "Best", "Melhor", "Mejor")   X(ProgDailyGoal, "Daily goal", "Meta diária", "Meta diaria")   X(ProgToday, "today", "hoje", "hoy")   X(ProgWeekdays, "M T W T F S S", "S T Q Q S S D", "L M X J V S D")   X(ProgGuide, "Guide", "Guia", "Guía")   X(ProgStep0, "Open Settings from the side menu", "Abra as Configurações no menu lateral", "Abre Configuración en el menú lateral")   X(ProgStep1, "Change any option in Settings", "Mude qualquer opção nas Configurações", "Cambia cualquier opción en Configuración")   X(ProgStep2, "Open Progress in the side menu", "Abra o Progresso no menu lateral", "Abre Progreso en el menú lateral")   X(ProgStep3, "Search for a video", "Pesquise um vídeo", "Busca un vídeo")   X(ProgStep4, "Watch a video for 1 minute", "Assista a um vídeo por 1 minuto", "Mira un vídeo durante 1 minuto")   X(ProgGuideDone, "Guide complete!", "Guia concluído!", "¡Guía completada!")   X(ProgYou, "you", "você", "tú")   X(ProgYourPlace, "Your position", "Sua posição", "Tu posición")   X(ProgPlayers, "players", "jogadores", "jugadores")   X(ProgLoading, "Loading ranking…", "Carregando ranking…", "Cargando ranking…")   X(ProgOffline, "Couldn't reach the ranking. Press X to retry.", "Não foi possível acessar o ranking. Aperte X para tentar de novo.", "No se pudo conectar con el ranking. Pulsa X para reintentar.")   X(ProgNoServer, "The ranking isn't available yet", "O ranking ainda não está disponível", "El ranking aún no está disponible")   X(ProgEmpty, "No one here yet. Be the first!", "Ninguém aqui ainda. Seja o primeiro!", "Aún no hay nadie. ¡Sé el primero!")   X(ProgWeekReset, "XP earned this week · resets every Monday", "EXP ganha nesta semana · reinicia toda segunda", "EXP ganada esta semana · se reinicia cada lunes")   X(ProgGlobalNote, "Total XP of every Replay 360 console", "EXP total de todos os consoles com Replay 360", "EXP total de todas las consolas con Replay 360")   X(ProgRefresh, "Refresh", "Atualizar", "Actualizar")   X(ProgAccent, "App color", "Cor do app", "Color de la app")   X(ProgEffect, "Home effect", "Efeito do início", "Efecto del inicio")   X(ProgSeasonal, "Seasonal themes (holidays)", "Temas de datas comemorativas", "Temas de temporada (fechas especiales)")   X(ProgInUse, "In use", "Em uso", "En uso")   X(ProgRename, "New nickname", "Novo apelido", "Nuevo apodo")   X(ProgNextUnlock, "Next unlock", "Próximo desbloqueio", "Próximo desbloqueo")   X(ProgWelcomeTitle, "Welcome to Replay 360 Progress!", "Bem-vindo ao Progresso do Replay 360!", "¡Bienvenido al Progreso de Replay 360!")   X(ProgWelcome1, "Earn XP watching videos and using the app", "Ganhe EXP assistindo vídeos e usando o app", "Gana EXP viendo vídeos y usando la app")   X(ProgWelcome2, "Open Replay 360 every day to keep your streak", "Abra o Replay 360 todo dia para manter a sequência", "Abre Replay 360 cada día para mantener tu racha")   X(ProgWelcome3, "Level up, earn ranks and unlock colors and effects", "Suba de nível, ganhe postos e desbloqueie cores e efeitos", "Sube de nivel, gana rangos y desbloquea colores y efectos")   X(ProgWelcome4, "Compete in the weekly table and the global top", "Dispute a tabela semanal e o top global", "Compite en la tabla semanal y el top global")   X(ProgStart, "Start the guide", "Começar o guia", "Empezar la guía")   X(ProgLevelUp, "Level up!", "Subiu de nível!", "¡Subiste de nivel!")   X(ProgNewRank, "New rank", "Novo posto", "Nuevo rango")   X(ProgUnlocked, "Unlocked", "Desbloqueado", "Desbloqueado")   X(ProgDoubleXp, "Double XP", "EXP em dobro", "EXP doble")   X(ProgWhyDaily, "Daily visit", "Visita diária", "Visita diaria")   X(ProgWhyStreak, "Streak bonus", "Bônus de sequência", "Bono de racha")   X(ProgWhyWatch, "Watching videos", "Assistindo vídeos", "Viendo vídeos")   X(ProgWhyVideo, "Video watched", "Vídeo assistido", "Vídeo visto")   X(ProgWhyGoal, "Daily goal reached", "Meta diária cumprida", "Meta diaria cumplida")   X(ProgWhyWelcome, "Welcome", "Boas-vindas", "Bienvenida")   X(ProgWhyGuide, "Guide step", "Passo do guia", "Paso de la guía")   X(ProgWhyGift, "Holiday gift", "Presente da data", "Regalo de temporada")   X(ProgMinutes, "minutes watched", "minutos assistidos", "minutos vistos")   X(ProgVideos, "videos watched", "vídeos assistidos", "vídeos vistos")   X(ProgStreakDay, "day streak", "dia seguido", "día de racha")   X(ProgNextRank, "Next rank", "Próximo posto", "Próximo rango")   X(ProgFrame, "Emblem frame", "Moldura do emblema", "Marco del emblema")   X(ProgTitle, "Title", "Título", "Título")   X(ProgBarSkin, "Video bar", "Barra do vídeo", "Barra del vídeo")   X(ProgBarNote, "Classic, Glass and Minimal styles", "Estilos Clássico, Vidro e Mínimo", "Estilos Clásico, Cristal y Mínimo")   X(ProgSeasonEvent, "Holiday event", "Data comemorativa", "Evento de temporada")   X(ProgChipSignIn, "Sign in to earn XP and join the ranking", "Entre para ganhar EXP e entrar no ranking", "Inicia sesión para ganar EXP y entrar al ranking")   X(ProgGateTitle, "Sign in to use Progress", "Entre para usar o Progresso", "Inicia sesión para usar Progreso")   X(ProgGateBody, "XP, streak, items and ranking go with your YouTube account. In the ranking you appear with your account name.", "A EXP, a sequência, os itens e o ranking ficam na sua conta do YouTube. No ranking você aparece com o nome da conta.", "La EXP, la racha, los objetos y el ranking van con tu cuenta de YouTube. En el ranking apareces con el nombre de tu cuenta.")   X(ProgGateAction, "Sign in", "Entrar", "Iniciar sesión")   X(ProgUseNick, "Use a nickname", "Usar apelido", "Usar apodo")   X(ProgUseAccount, "Use my account name", "Usar o nome da conta", "Usar mi nombre de cuenta")   X(ProgWeekShort, "week", "semana", "semana")   X(ProgEquip, "Equip", "Equipar", "Equipar")   X(ProgInvite, "Invite", "Convidar", "Invitar")   X(ProgYourCode, "Your invite code", "Seu código de convite", "Tu código de invitación")   X(ProgInviteBody, "Share it with your friends. When one of them enters it in Progress, you both get XP.", "Compartilhe com seus amigos. Quando um deles digitar o código em Progresso, os dois ganham XP.", "Compártelo con tus amigos. Cuando uno lo escriba en Progreso, los dos ganan EXP.")   X(ProgForYou, "for you", "para você", "para ti")   X(ProgForFriend, "for your friend", "para seu amigo", "para tu amigo")   X(ProgFriendsInvited, "Friends invited", "Amigos convidados", "Amigos invitados")   X(ProgEnterCode, "Did a friend invite you?", "Um amigo te convidou?", "¿Te invitó un amigo?")   X(ProgEnterHint, "Enter their code to get your gift.", "Digite o código dele para ganhar seu presente.", "Escribe su código para recibir tu regalo.")   X(ProgCodeType, "Type", "Digitar", "Escribir")   X(ProgCodeBack, "Delete", "Apagar", "Borrar")   X(ProgCodePhone, "Or type it on your phone: scan this code.", "Ou digite no celular: escaneie este código.", "O escríbelo en tu móvil: escanea este código.")   X(ProgCodeClear, "Clear", "Limpar", "Limpiar")   X(ProgChecking, "Checking the code...", "Verificando o código...", "Comprobando el código...")   X(ProgInvitedBy, "Invited by", "Convidado por", "Te invitó")   X(ProgGiftReceived, "gift received", "de presente recebidos", "de regalo recibidos")   X(ProgInviteWindow, "You can enter a code during your first 14 days in the ranking.", "Você pode digitar um código nos seus primeiros 14 dias no ranking.", "Puedes escribir un código en tus primeros 14 días en el ranking.")   X(ProgErrBadCode, "That code isn't valid. Check the 8 characters.", "Esse código não é válido. Confira os 8 caracteres.", "Ese código no es válido. Revisa los 8 caracteres.")   X(ProgErrNotFound, "No player has that code.", "Nenhum jogador tem esse código.", "Ningún jugador tiene ese código.")   X(ProgErrSelf, "That's your own code.", "Esse é o seu próprio código.", "Ese es tu propio código.")   X(ProgErrAlready, "You already used a friend's code.", "Você já usou o código de um amigo.", "Ya usaste el código de un amigo.")   X(ProgErrTooOld, "Codes can only be used in your first 14 days.", "Os códigos só valem nos seus primeiros 14 dias.", "Los códigos solo se pueden usar en tus primeros 14 días.")   X(ProgErrLoop, "That friend already used your code.", "Esse amigo já usou o seu código.", "Ese amigo ya usó tu código.")   X(ProgErrLimit, "That friend already invited 20 people.", "Esse amigo já convidou 20 pessoas.", "Ese amigo ya invitó a 20 personas.")   X(ProgErrRetry, "Couldn't check it. Try again in a moment.", "Não deu para verificar. Tente de novo daqui a pouco.", "No se pudo comprobar. Inténtalo de nuevo en un momento.")   X(ProgWhyInvite, "Invitation", "Convite", "Invitación")   X(ProgNew, "NEW", "NOVO", "NUEVO")   X(ProgAchievements, "Achievements", "Conquistas", "Logros")   X(ProgMissions, "Weekly missions", "Missões da semana", "Misiones semanales")   X(ProgMissionsReset, "New missions every Monday", "Novas missões toda segunda", "Nuevas misiones cada lunes")   X(ProgMissionBonus, "Complete all 3 for a bonus", "Complete as 3 e ganhe um bônus", "Completa las 3 y gana un bono")   X(ProgMisMinutes, "Watch %d minutes of video", "Assista %d minutos de vídeo", "Mira %d minutos de vídeo")   X(ProgMisVideos, "Watch %d videos", "Assista %d vídeos", "Mira %d vídeos")   X(ProgMisDays, "Open Replay 360 on %d days", "Abra o Replay 360 em %d dias", "Abre Replay 360 %d días")   X(ProgMisGoals, "Reach the daily goal %d times", "Cumpra a meta diária %d vezes", "Cumple la meta diaria %d veces")   X(ProgMisXp, "Earn %d XP", "Ganhe %d EXP", "Gana %d EXP")   X(ProgAchVideo1, "Watch your first video", "Assista seu primeiro vídeo", "Mira tu primer vídeo")   X(ProgAchStreak, "Reach a %d-day streak", "Faça %d dias seguidos", "Logra una racha de %d días")   X(ProgAchLevel, "Reach level %d", "Chegue ao nível %d", "Llega al nivel %d")   X(ProgAchFriend1, "Invite a friend", "Convide um amigo", "Invita a un amigo")   X(ProgAchFriends, "Invite %d friends", "Convide %d amigos", "Invita a %d amigos")   X(ProgAchWeeks, "Complete every mission in a week", "Complete todas as missões de uma semana", "Completa todas las misiones de una semana")   X(ProgAchMissions, "Complete %d missions", "Complete %d missões", "Completa %d misiones")   X(ProgAchEquip, "Equip an item", "Equipe um item", "Equipa un objeto")   X(ProgAchGift, "Open a holiday gift", "Abra um presente de data comemorativa", "Abre un regalo de temporada")   X(ProgAchReferred, "Enter a friend's code", "Digite o código de um amigo", "Escribe el código de un amigo")   X(ProgWhyMission, "Mission complete", "Missão cumprida", "Misión cumplida")   X(ProgWhyMissionAll, "All missions complete!", "Todas as missões cumpridas!", "¡Todas las misiones cumplidas!")   X(ProgWhyAchieve, "Achievement unlocked", "Conquista desbloqueada", "Logro desbloqueado")   X(ProgDone, "Done", "Feito", "Hecho")   X(ProgUnlockedOf, "unlocked", "desbloqueadas", "desbloqueados")   X(ProgBonus, "Bonus", "Bônus", "Bono")   X(ProgWhyUpdate, "Update reward", "Recompensa por atualizar", "Recompensa por actualizar")   X(UpdateEarnTitle, "Update and earn XP!", "Atualize e ganhe EXP!", "¡Actualiza y gana EXP!")   X(UpdateEarnChip, "+%d XP for updating", "+%d EXP por atualizar", "+%d EXP al actualizar")   X(ThanksReward, "+%d XP update reward", "+%d EXP de recompensa por atualizar", "+%d EXP de recompensa por actualizar")   X(PipHint, "Mini player", "Miniatura", "Miniatura")   X(PipExpand, "Expand", "Ampliar", "Ampliar")   X(PipClose, "Close", "Fechar", "Cerrar")   X(PipWait, "Wait for the video to load to make it a mini player.", "Espere o vídeo carregar para passar à miniatura.", "Espera a que cargue el vídeo para pasarlo a miniatura.")   X(PipNoLow, "This video has no 360p or 480p, so it can't play in the mini player.", "Este vídeo não tem 360p nem 480p, então não pode tocar em miniatura.", "Este vídeo no tiene 360p ni 480p, así que no se puede ver en miniatura.") \
  X(CacheHelp, "Thumbnails, the first seconds of videos and recently watched videos are kept on the disk so they load without downloading again.", "Miniaturas, o começo dos vídeos e os vídeos vistos por último ficam no disco para abrir sem baixar de novo.", "Miniaturas, el comienzo de los videos y los últimos vistos quedan en el disco para abrir sin volver a descargar.") \
  X(SettingAnimations, "Animations", "Animações", "Animaciones") \
  X(AnimationsFull, "Full", "Completas", "Completas") \
  X(AnimationsReduced, "Reduced", "Reduzidas", "Reducidas") \
  X(AnimationsOff, "Off", "Desligadas", "Apagadas") \
  X(AnimationsHelp, "Automatic is full, but reduced while a video plays or when frames run slow. Full keeps everything, always.", "Automáticas são completas, mas reduzem com vídeo tocando ou quadros lentos. Completas mantêm tudo, sempre.", "Automáticas son completas, pero se reducen con un video sonando o si va lenta. Completas mantiene todo, siempre.") \
  X(ColorPink, "Pink", "Rosado", "Rosado") \
  X(ColorRed, "Red", "Vermelho", "Rojo") \
  X(ColorBlue, "Blue", "Azul", "Azul") \
  X(ColorPurple, "Purple", "Roxo", "Morado") \
  X(ColorRgb, "RGB", "RGB", "RGB") \
  X(PhonePanelTitle, "Use your phone with Replay 360", "Use seu celular com o Replay 360", "Usa tu teléfono con Replay 360") \
  X(PhonePanelSub, "Pick how to connect your phone. Both work on the same Wi-Fi.", "Escolha como conectar o celular. As duas funcionam na mesma Wi-Fi.", "Elige cómo conectar tu móvil. Ambas opciones funcionan en la misma Wi-Fi.") \
  X(PhoneRecommended, "Recommended", "Recomendado", "Recomendado") \
  X(PhoneRemoteTitle1, "Control the Xbox", "Controle o Xbox", "Controla la Xbox") \
  X(PhoneRemoteTitle2, "from your phone", "pelo celular", "desde tu celular") \
  X(PhoneRemoteBody, "Your phone becomes a remote and a keyboard. Nothing to install, just scan the code.", "Seu celular vira controle e teclado. Sem instalar nada, só escaneie o código.", "Tu móvil se convierte en mando y teclado. Sin instalar nada, solo escanea el código.") \
  X(PhoneFeatRemote, "Remote control", "Controle remoto", "Mando a distancia") \
  X(PhoneFeatVoice, "Search by voice", "Busca por voz", "Busca con tu voz") \
  X(PhoneFeatType, "Type fast", "Digite rápido", "Escribe rápido") \
  X(PhoneFeatSongs, "Request songs", "Peça músicas", "Pide canciones") \
  X(PhoneScanCam, "Scan with the camera", "Escaneie com a câmera", "Escanea con la cámara") \
  X(PhoneStep1, "Open the camera", "Abra a câmera", "Abre la cámara") \
  X(PhoneStep2, "Scan", "Escaneie", "Escanea") \
  X(PhoneStep3, "Done!", "Pronto!", "¡Listo!") \
  X(PhoneCastTitle, "Cast from YouTube", "Transmitir do YouTube", "Transmitir desde YouTube") \
  X(PhoneSearchMoved, "Use your phone as a keyboard: Phone menu", "Use o celular como teclado: menu Celular", "Usa tu móvil como teclado: menú Teléfono") \
  X(PhoneSearchTitle, "Search and control from your phone", "Busque e controle pelo celular", "Busca y controla desde el móvil") \
  X(PhoneSearchHelp, "Scan with your phone on the same Wi-Fi: type or dictate searches and use it as a remote.", "Escaneie com o celular na mesma Wi-Fi: digite ou dite buscas e use como controle.", "Escanea con el móvil en la misma Wi-Fi: escribe o dicta búsquedas y úsalo como mando.") \
  X(PhoneSearchReceived, "From your phone: ", "Do celular: ", "Desde el móvil: ") \
  X(PhonePageTitle, "Search on the TV", "Buscar na TV", "Buscar en la TV") \
  X(PhonePageHint, "Tap the 🎤 on your keyboard and speak, or type. The search opens on the Xbox.", "Toque no 🎤 do teclado e fale, ou digite. A busca abre no Xbox.", "Toca el 🎤 del teclado y habla, o escribe. La búsqueda se abre en la Xbox.") \
  X(PhonePageSend, "Search", "Buscar", "Buscar") \
  X(PhonePageBack, "Back", "Voltar", "Atrás") \
  X(SearchComplete, "Complete", "Completar", "Completar") \
  X(SearchRemoveRecent, "Remove", "Remover", "Quitar") \
  X(BtnRight, ">", ">", ">") \
  X(PhonePageSent, "Sent to the TV ✓", "Enviado para a TV ✓", "Enviado a la TV ✓") \
  X(PhonePageExpired, "This code expired. Scan the QR on the TV again.", "Este código expirou. Escaneie o QR da TV de novo.", "Este código caducó. Escanea otra vez el QR de la TV.") \
  X(PhonePageError, "Couldn't reach the Xbox. Is it on the same Wi-Fi?", "Não foi possível falar com o Xbox. Está na mesma Wi-Fi?", "No se pudo contactar con la Xbox. ¿Está en la misma Wi-Fi?") \
  X(SettingOn, "On", "Ligado", "Activado") \
  X(SettingOff, "Off", "Desligado", "Desactivado") \
  X(MusicMembersOnly, "Members only", "Só para membros", "Solo para miembros") \
  X(MusicSeekBar, "Seek", "Avançar ou voltar", "Adelantar o retroceder") \
  X(MusicExplore, "Explore", "Explorar", "Explorar") \
  X(MusicTopResult, "Top result", "Melhor resultado", "Mejor resultado") \
  X(MusicFeatured, "Featured playlists", "Playlists em destaque", "Listas destacadas") \
  X(MusicRelated, "Related", "Relacionados", "Relacionados") \
  X(MusicRelatedEmpty, "Nothing related to this track.", "Nada relacionado a esta faixa.", "Nada relacionado con esta pista.") \
  X(MusicAutoplay, "Autoplay", "Reprodução automática", "Reproducción automática") \
  X(MusicAutoplayOn, "Autoplay on", "Reprodução automática ligada", "Reproducción automática activada") \
  X(MusicAutoplayOff, "Autoplay off", "Reprodução automática desligada", "Reproducción automática desactivada") \
  X(MusicLyricsFailed, "Could not load the lyrics.", "Não foi possível carregar a letra.", "No se pudo cargar la letra.") \
  X(MusicAddedQueue, "Added to the queue", "Adicionado à fila", "Añadido a la cola") \
  X(MusicMixOf, "Mix of", "Mix de", "Mix de") \
  X(MusicLibrarySignIn, "Sign in with your account to see your Library.", "Entre com a sua conta para ver a sua Biblioteca.", "Inicia sesión con tu cuenta para ver tu Biblioteca.") \
  X(MusicSongTab, "Song", "Música", "Canción") \
  X(MusicVideoTab, "Video", "Vídeo", "Video") \
  X(MusicMoveTrack, "Move track", "Mover faixa", "Mover pista") \
  X(MusicMovingTrack, "Moving: up and down place it, A drops it", "Movendo: cima e baixo posicionam, A solta", "Moviendo: arriba y abajo la colocan, A la suelta") \
  X(MusicShuffleOn, "Shuffle on", "Aleatório ligado", "Aleatorio activado") \
  X(MusicShuffleOff, "Shuffle off", "Aleatório desligado", "Aleatorio desactivado") \
  X(MusicRepeatOff, "Repeat off", "Repetir desligado", "Repetir desactivado") \
  X(MusicRepeatAll, "Repeat the queue", "Repetir a fila", "Repetir la cola") \
  X(MusicRepeatOne, "Repeat this track", "Repetir esta faixa", "Repetir esta pista") \
  X(MusicQueueEmpty, "The queue is empty.", "A fila está vazia.", "La cola está vacía.") \
  X(MusicQueueServer, "The queue is controlled by the server; jump and reorder are not available.", "A fila é controlada pelo servidor; pular e reordenar não estão disponíveis.", "El servidor controla la cola; saltar y reordenar no están disponibles.") \
  X(MusicVideoLoading, "Loading the video…", "Carregando o vídeo…", "Cargando el vídeo…") \
  X(CtlAddQueue, "Add to queue", "Adicionar à fila", "Añadir a la cola") \
  X(CtlSongVideo, "Song / Video", "Música / Vídeo", "Canción / Vídeo") \
  X(CtlPrevNext, "Previous / next", "Anterior / próximo", "Anterior / siguiente")

enum class Key {
#define TEXT_KEY(k, en, pt, es) k,
  TUBE360_TEXT(TEXT_KEY)
#undef TEXT_KEY
  Count
};
static_assert(size_t(Key::None)==0);
inline constexpr const char* texts[][3] = {
#define TEXT_VALUE(k, en, pt, es) {en, pt, es},
  TUBE360_TEXT(TEXT_VALUE)
#undef TEXT_VALUE
};
#undef TUBE360_TEXT
static_assert(sizeof(texts) / sizeof(texts[0]) == (size_t)Key::Count);
#include "i18n_ar.hpp"
inline bool rtl(Lang lang) { return lang == Lang::AR; }
inline const char* get(Lang lang, Key key) {
  if (lang == Lang::AR) { const char* ar = arabic(key); if (ar) return ar; }
  return texts[(size_t)key][lang == Lang::PT ? 1 : lang == Lang::ES ? 2 : 0]; }
inline std::string localCount(Lang lang, size_t count, bool history) {
  if (!count) return get(lang,Key::LocalEmpty);
  Key unit=history ? (count==1 ? Key::LocalPosition : Key::LocalPositions) : (count==1 ? Key::LocalVideo : Key::LocalVideos);
  if (lang==Lang::AR) return std::string(get(lang,history ? Key::LocalPositions : Key::LocalVideos))+": "+std::to_string(count);
  return std::to_string(count)+" "+get(lang,unit);
}
inline Key quality(int q) { return q == 360 ? Key::Q360 : q == 480 ? Key::Q480 : Key::Q720; }

// player.hpp mantém os diagnósticos internos; só a apresentação é traduzida.
inline Key playerError(const std::string& error) {
  if (error == "members_unsupported") return Key::MembersXboxUnavailable;
  if (error == "manual_quality_unavailable") return Key::ManualQualityMissing;
  if (error == "manual_quality_failed") return Key::ManualQualityFailed;
  if (error == "console") return Key::ConsoleVideoError;
  if (error == "Sem conexão com o servidor do notebook") return Key::NoResponse;
  if (error == "O servidor não conseguiu abrir este vídeo") return Key::VideoOpenError;
  if (error == "O vídeo não chegou (o servidor fechou a conexão)") return Key::VideoClosed;
  if (error == "Vídeo só para membros do canal") return Key::VideoMembers;
  if (error == "Vídeo privado") return Key::VideoPrivate;
  if (error == "Vídeo com restrição de idade") return Key::VideoAge;
  if (error == "Vídeo indisponível no YouTube") return Key::VideoGone;
  if (error.find("Nest") != std::string::npos) return Key::SpeakerError;
  return Key::VideoOpenError;
}
}  // namespace i18n
