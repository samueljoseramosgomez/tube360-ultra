#pragma once
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
#include "haptics.hpp"
#include "notice_sound.hpp"
#include "i18n.hpp"
#include "playback_mode.hpp"
#include "sponsorblock.hpp"

// Opções de fotogramas por segundo. No Xbox a saída de vídeo é sempre 60 Hz (50 em PAL) e cada quadro só troca num
// retraço, então 75 não mostraria nada a mais: lá só existem 30, 45 e 60.
#ifdef __XSDK__
inline constexpr int FPS_RATE_COUNT = 3;
#else
inline constexpr int FPS_RATE_COUNT = 4;
#endif
inline constexpr int FPS_RATES[4] = {30, 45, 60, 75};

struct Settings {
  i18n::Lang lang = i18n::Lang::EN;
  int cols = 4, quality = 720, syncMs = 0;
  int videoMode = playback::AUTO, outputHeight = 720;
  int sponsorBlock = sponsorblock::AUTO;  // padrão: pular sozinho
  unsigned sponsorCategories = yt::sponsorblock::defaultCategories;
  bool originalAudio = true, videoFill = false;
  int textSize = 0;  // tamanho do texto: 0 Normal, 1 Grande, 2 Mais grande; a TV SD usa no mínimo Grande
  bool h264FullFilter = false;
  bool server = false, nest = false, sleepNotebook = false, captions = false;
  bool hideShorts = false, errorReports = true, detailedReports = false;  // 8.0.3: dados mais específicos só se o usuário ligar
  bool pcKeyboard = false;  // teclado da busca: false = ABC, true = como o de PC (QWERTY)
  bool progressOn = true; int pauseFrom = 0, pauseTo = 0;  // 8.0.1: EXP, racha, cofre, ranking e avisos; dias em que ficou desligado (a racha não conta esses dias)
  bool noticeSet = false;
  int noticeSound = nsound::BUBBLE;  // sonido de los avisos (nsound::Theme); quien tenía los sonidos en "off" sigue en silencio
  int vibration = haptics::STRONG;  // vibração do controle: haptics::Level (0 desligada, 1 suave, 2 média, 3 intensa, 4 ultra)
  int vibrationScope = haptics::MENUS;  // o que vibra (haptics::Scope)
  int monitor = 0;  // monitor de rendimento: 0 desligado, 1 compacto, 2 completo, 3 mini
  int saver = 5;  // salvapantallas: minutos sem tocar no controle (0 desligado, 2, 5, 10 ou 15)
  bool clock12 = false;  // relógio do salvapantallas: 12 h (AM/PM) em vez de 24 h
  int animations = 0;  // 0 completas (sempre), 1 automáticas, 2 reduzidas, 3 desligadas (ui::fxSetting)
  int uiSounds = 2;  // 0 desligado, 1 clássico, 2 bolha (uisound::Theme)
  bool rgbSelector = true;  // seletor de cartões/categorias: RGB animado ou branco clássico
  int musicMini = 1;  // 6.5: mini reproductor de música en segundo plano: 0 apagado, 1 tarjeta, 2 disco, 3 isla arriba
  int menuIcons = 2;  // 6.3: ícones do menu lateral: 0 clássico, 1 multimídia, 2 gamer, 3 mosaicos de cor
  bool musicLevel = true, musicVisual = true, musicSync = true, visBars = false, visAura = true, visPulse = true, visEq = true; int musicFade = 6, musicButtons = 1;  // 6.2: barras apagadas y transición de 6 s por defecto  // 5.7.7: volumen igualado y transición entre canciones (0, 3, 6, 10 s)
  bool seekPreview = true, mostWatched = true;  // 5.7.2: miniatura ao adiantar e curva "lo más visto" na barra
  int hintStyle = 2;  // pistas do reprodutor: 0 clássicas, 1 mini controle, 2 controle que aponta, 3 botão animado
  int playerBar = 1;  // estilo da barra do player: 0 clássico, 1 android, 2 vidro, 3 mínimo, 4 x360, 5 neon
  int androidColor = 1;  // cor do estilo Android: 0 rosado, 1 vermelho, 2 azul, 3 roxo, 4 rgb
  int ultraStyle = 3;  // selo ULTRA ao lado do nome: 0 arco-íris, 1 vermelho, 2 máquina, 3 dourado, 4 Xbox, 5 ola, 6 glitch
  int intro = 4;  // intro de abertura: 0 desligada, 1..8 vídeo (intro::), 9 aleatória
  int settingsLayout = 2;  // tela de Configurações: 0 abas LB/RB, 1 categorias + detalhe, 2 mosaico de cartões
  int volume = 100;  // volume do app na TV, 0 a 100 em passos de 5
  int fps = 60;  // limite de quadros da interface: 30, 45, 60 ou 75 (beta, só no PC; no Xbox vira 60)
  unsigned seenBuild = 0;  // última versão aberta; menor que a atual = acabou de atualizar
  bool existed = false;  // settings.txt já existia (instalação nova não mostra o "obrigado")
  int surround = 1;  // modo de som: 0 estéreo, 1 estéreo amplo, 2 fones 3D, 3 5.1 (audio::Mode)
  int surroundLevel = 1;  // 6.6: envolvente 0 clássico (como antes), 1 normal, 2 intenso
  int spkCenter = 0, spkRear = 0, spkSub = 0;  // 6.6: níveis do 5.1 em dB (-6..+6)
  std::string captionLang;

  void load(const std::string& dir) {
    *this = Settings{};
    if (FILE* f = std::fopen((dir + "settings.txt").c_str(), "r")) {
      existed = true;
      char line[256];
      while (std::fgets(line, sizeof(line), f)) {
        std::string s = line;
        while (!s.empty() && (s.back() == '\r' || s.back() == '\n' || s.back() == ' ')) s.pop_back();
        size_t eq = s.find('='); if (eq == std::string::npos) continue;
        std::string key = s.substr(0, eq), val = s.substr(eq + 1);
        if (key == "lang") lang = i18n::language(val);
        else if (key == "sponsorblock") sponsorBlock = val == "off" ? sponsorblock::OFF : val == "button" ? sponsorblock::BUTTON : val == "auto" ? sponsorblock::AUTO : sponsorBlock;
        else if (key == "sponsorblock_categories") {
          // Nomes da API separados por vírgula; "none" desliga todas. Nomes desconhecidos são ignorados.
          unsigned mask = 0; size_t at = 0;
          while (at <= val.size()) {
            size_t comma = std::min(val.find(',', at), val.size());
            int c = yt::sponsorblock::categoryFromName(val.substr(at, comma - at));
            if (c >= 0) mask |= yt::sponsorblock::categoryBit(unsigned(c));
            at = comma + 1;
          }
          if (mask || val == "none") sponsorCategories = mask;
        }
        else if (key == "large_text") { if (val == "on" && textSize == 0) textSize = 1; }  // versões antigas: liga/desliga
        else if (key == "text_size" && (val == "0" || val == "1" || val == "2")) textSize = val[0] - '0';
        else if (key == "video_fit") videoFill = val == "fill";
        else if (key == "h264_loop_filter") h264FullFilter = val == "full";
        else if (key == "server") server = false;
        else if (key == "shorts") hideShorts = val == "hide";
        else if (key == "error_reports") errorReports = val != "off";
        else if (key == "detailed_reports") detailedReports = val == "on";
        else if (key == "keyboard") pcKeyboard = val == "pc";
        else if (key == "progress") progressOn = val != "off";
        else if (key == "progress_pause") { if (std::sscanf(val.c_str(), "%d-%d", &pauseFrom, &pauseTo) != 2) pauseFrom = pauseTo = 0; }
        else if (key == "selector") rgbSelector = val != "classic";
        else if (key == "music_mini") musicMini = val == "off" ? 0 : val == "disc" ? 2 : val == "island" ? 3 : 1;
        else if (key == "menu_icons") menuIcons = val == "classic" ? 0 : val == "media" ? 1 : val == "tiles" ? 3 : 2;
        else if (key == "seek_preview") seekPreview = val != "off";
        else if (key == "most_watched") mostWatched = val != "off";
        else if (key == "music_level") musicLevel = val != "off";
        else if (key == "music_visual") musicVisual = val != "off";
        else if (key == "vis_bars") visBars = val != "off";
        else if (key == "vis_aura") visAura = val != "off";
        else if (key == "vis_pulse") visPulse = val != "off";
        else if (key == "vis_eq") visEq = val != "off";
        else if (key == "music_buttons") musicButtons = std::clamp(std::atoi(val.c_str()), 0, 2);
        else if (key == "music_sync") musicSync = val != "off";
        else if (key == "music_fade") { int v = std::atoi(val.c_str()); musicFade = v >= 10 ? 10 : v >= 6 ? 6 : v >= 3 ? 3 : 0; }
        else if (key == "hint_style") hintStyle = val == "classic" ? 0 : val == "mini" ? 1 : val == "animated" ? 3 : 2;
        else if (key == "settings_layout") settingsLayout = val == "tabs" ? 0 : val == "categories" ? 1 : 2;
        else if (key == "surround_level") surroundLevel = val == "classic" ? 0 : val == "intense" ? 2 : 1;
        else if (key == "spk_center") spkCenter = std::clamp(std::atoi(val.c_str()), -6, 6);
        else if (key == "spk_rear") spkRear = std::clamp(std::atoi(val.c_str()), -6, 6);
        else if (key == "spk_sub") spkSub = std::clamp(std::atoi(val.c_str()), -6, 6);
        else if (key == "audio_channels") surround = val == "5.1" ? 3 : val == "3d" ? 2 : val == "wide" ? 1 : 0;
        else if (key == "intro") {
          const char* names[] = {"off","particles","rings","warp","sweep","orb","tv","bounce","fireworks","random"};
          for (int i = 0; i < 10; ++i) if (val == names[i]) intro = i;
        }
        else if (key == "ultra_style") {
          const char* names[] = {"rainbow","red","type","gold","xbox","wave","glitch"};
          for (int i = 0; i < 7; ++i) if (val == names[i]) ultraStyle = i;
        }
        else if (key == "android_color") {
          const char* names[] = {"pink","red","blue","purple","rgb"};
          for (int i = 0; i < 5; ++i) if (val == names[i]) androidColor = i;
        }
        else if (key == "player_bar") {
          const char* names[] = {"classic","android","glass","minimal","x360","neon"};
          for (int i = 0; i < 6; ++i) if (val == names[i]) playerBar = i;
        }
        else if (key == "notice_sound") { noticeSound = nsound::themeFrom(val.c_str()); noticeSet = true; }
        else if (key == "vibration") vibration = haptics::levelFrom(val.c_str());
        else if (key == "vibration_scope") vibrationScope = haptics::scopeFrom(val.c_str());
        else if (key == "monitor") monitor = val == "mini" ? 3 : val == "full" ? 2 : val == "compact" ? 1 : 0;
        else if (key == "clock") clock12 = val == "12h";
        else if (key == "screensaver") { const int m = std::atoi(val.c_str()); if (val == "off") saver = 0; else if (m == 2 || m == 5 || m == 10 || m == 15) saver = m; }
        else if (key == "animations") animations = val == "always" ? 0 : val == "reduced" ? 2 : val == "off" ? 3 : 1;  // "full" antigo = automáticas
        else if (key == "ui_sounds") { uiSounds = val == "off" ? 0 : val == "bubble" ? 2 : 1; if (!uiSounds && !noticeSet) noticeSound = nsound::OFF; }
        else if (key == "video_mode") videoMode = playback::modeFromName(val.c_str());
        else if (key == "audio_preference") originalAudio = val != "interface";
        else if (key == "captions") captions = val == "on";
        else if (key == "caption_lang" && val.size() <= 32 && val.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_") == std::string::npos) captionLang = val;
        else if (key == "sleep_what") sleepNotebook = false;
        else if (key == "sound") { if (val == "nest" || val == "tv") nest = val == "nest"; }
        else {
          char* end = nullptr; long n = std::strtol(val.c_str(), &end, 10);
          if (val.empty() || *end) continue;
          if (key == "cols" && (n == 3 || n == 4)) cols = (int)n;
          if (key == "quality" && (n == 720 || n == 480 || n == 360)) quality = (int)n;
          if (key == "sync_ms") syncMs = (int)std::clamp(n, -2000L, 2000L);
          if (key == "volume" && n >= 0 && n <= 100) volume = (int)(n / 5 * 5);
          if (key == "fps" && (n == 30 || n == 45 || n == 60 || n == 75)) fps = n == 75 && FPS_RATE_COUNT < 4 ? 60 : (int)n;
          if (key == "seen_build" && n > 0) seenBuild = (unsigned)n;
          if (key == "output_height" && (n == 480 || n == 720 || n == 1080)) outputHeight = (int)n;
        }
      }
      std::fclose(f); return;
    }
    // Arquivos legados identificam os consoles que já usavam português.
    if (FILE* f = std::fopen((dir + "quality.txt").c_str(), "r")) {
      lang = i18n::Lang::PT; int q = 0;
      if (std::fscanf(f, "%d", &q) == 1 && (q == 720 || q == 480 || q == 360)) quality = q;
      std::fclose(f);
    }
    if (FILE* f = std::fopen((dir + "audio.txt").c_str(), "r")) {
      lang = i18n::Lang::PT; char mode[16] = {}; int ms = 0;
      if (std::fscanf(f, "%15s %d", mode, &ms) >= 1) { nest = std::string(mode) == "nest"; syncMs = std::clamp(ms, -2000, 2000); }
      std::fclose(f);
    }
  }
  static constexpr const char* barNames[6] = {"classic","android","glass","minimal","x360","neon"};
  static constexpr const char* colorNames[5] = {"pink","red","blue","purple","rgb"};
  bool save(const std::string& dir) const {
    std::string tmp = dir + "settings.tmp", dest = dir + "settings.txt";
    FILE* f = std::fopen(tmp.c_str(), "w"); if (!f) return false;
    bool ok = std::fprintf(f, "lang=%s\ncols=%d\nquality=%d\nsound=%s\nsync_ms=%d\nsleep_what=xbox\ncaptions=%s\ncaption_lang=%s\nserver=off\n", i18n::code(lang), cols, quality, nest ? "nest" : "tv", syncMs, captions ? "on" : "off", captionLang.c_str()) > 0;
    ok = ok && std::fprintf(f,"video_mode=%s\noutput_height=%d\naudio_preference=%s\n",playback::modeName(videoMode),outputHeight,originalAudio ? "original" : "interface") > 0;
    ok = ok && std::fprintf(f,"text_size=%d\nlarge_text=%s\nvideo_fit=%s\n",textSize,textSize > 0 ? "on" : "off",videoFill ? "fill" : "fit") > 0;
    ok = ok && std::fprintf(f,"sponsorblock=%s\n",sponsorBlock == sponsorblock::OFF ? "off" : sponsorBlock == sponsorblock::AUTO ? "auto" : "button") > 0;
    std::string categories;
    for (unsigned c = 0; c < yt::sponsorblock::CATEGORY_COUNT; ++c)
      if (sponsorCategories & yt::sponsorblock::categoryBit(c)) categories += std::string(categories.empty() ? "" : ",") + yt::sponsorblock::categoryName(c);
    ok = ok && std::fprintf(f,"sponsorblock_categories=%s\n",categories.empty() ? "none" : categories.c_str()) > 0;
    ok = ok && std::fprintf(f,"h264_loop_filter=%s\n",h264FullFilter ? "full" : "auto") > 0;
    {
      const char* names[] = {"rainbow","red","type","gold","xbox","wave","glitch"};
      ok = ok && std::fprintf(f,"ultra_style=%s\n",names[std::clamp(ultraStyle,0,6)]) > 0;
    }
    {
      const char* names[] = {"off","particles","rings","warp","sweep","orb","tv","bounce","fireworks","random"};
      ok = ok && std::fprintf(f,"intro=%s\n",names[std::clamp(intro,0,9)]) > 0;
    }
    ok = ok && std::fprintf(f,"settings_layout=%s\n",settingsLayout == 0 ? "tabs" : settingsLayout == 1 ? "categories" : "tiles") > 0;
    { static const char* const lv[3] = {"classic", "normal", "intense"}; ok = ok && std::fprintf(f, "surround_level=%s\nspk_center=%d\nspk_rear=%d\nspk_sub=%d\n", lv[std::clamp(surroundLevel, 0, 2)], spkCenter, spkRear, spkSub) > 0; }
    ok = ok && std::fprintf(f,"audio_channels=%s\n",surround == 3 ? "5.1" : surround == 2 ? "3d" : surround == 1 ? "wide" : "stereo") > 0;
    ok = ok && std::fprintf(f,"volume=%d\nfps=%d\nseen_build=%u\n",volume,fps,seenBuild) > 0;
    ok = ok && std::fprintf(f,"notice_sound=%s\n",nsound::themeName(noticeSound)) > 0;
    ok = ok && std::fprintf(f,"vibration=%s\n",haptics::levelName(vibration)) > 0;
    ok = ok && std::fprintf(f,"vibration_scope=%s\n",haptics::scopeName(vibrationScope)) > 0;
    ok = ok && std::fprintf(f,"monitor=%s\n",monitor == 3 ? "mini" : monitor == 2 ? "full" : monitor == 1 ? "compact" : "off") > 0;
    ok = ok && (saver ? std::fprintf(f,"screensaver=%d\n",saver) : std::fprintf(f,"screensaver=off\n")) > 0;
    ok = ok && std::fprintf(f,"clock=%s\n",clock12 ? "12h" : "24h") > 0;
    ok = ok && std::fprintf(f,"animations=%s\n",animations == 0 ? "always" : animations == 2 ? "reduced" : animations == 3 ? "off" : "auto") > 0;
    ok = ok && std::fprintf(f,"seek_preview=%s\nmost_watched=%s\nhint_style=%s\n",seekPreview ? "on" : "off",mostWatched ? "on" : "off",
                            hintStyle == 0 ? "classic" : hintStyle == 1 ? "mini" : hintStyle == 3 ? "animated" : "pointer") > 0;
    ok = ok && std::fprintf(f,"detailed_reports=%s\n",detailedReports ? "on" : "off") > 0;
    ok = ok && std::fprintf(f,"keyboard=%s\n",pcKeyboard ? "pc" : "abc") > 0;
    ok = ok && std::fprintf(f,"progress=%s\nprogress_pause=%d-%d\n",progressOn ? "on" : "off",pauseFrom,pauseTo) > 0;
    ok = ok && std::fprintf(f,"shorts=%s\nerror_reports=%s\nui_sounds=%s\nselector=%s\nplayer_bar=%s\nandroid_color=%s\n",hideShorts ? "hide" : "row",errorReports ? "on" : "off",uiSounds == 0 ? "off" : uiSounds == 2 ? "bubble" : "classic",rgbSelector ? "rgb" : "classic",barNames[std::clamp(playerBar,0,5)],colorNames[std::clamp(androidColor,0,4)]) > 0;
    ok = ok && std::fprintf(f,"music_level=%s\nmusic_fade=%d\nmusic_visual=%s\nmusic_sync=%s\nmusic_buttons=%d\nvis_bars=%s\nvis_aura=%s\nvis_pulse=%s\nvis_eq=%s\n",musicLevel ? "on" : "off",musicFade,musicVisual ? "on" : "off",musicSync ? "on" : "off",musicButtons,visBars ? "on" : "off",visAura ? "on" : "off",visPulse ? "on" : "off",visEq ? "on" : "off") > 0;
    { static const char* const miniNames[4] = {"off", "card", "disc", "island"}; ok = ok && std::fprintf(f, "music_mini=%s\n", miniNames[std::clamp(musicMini, 0, 3)]) > 0; }
    { static const char* const iconNames[4] = {"classic", "media", "gamer", "tiles"}; ok = ok && std::fprintf(f, "menu_icons=%s\n", iconNames[std::clamp(menuIcons, 0, 3)]) > 0; }
    if (std::fclose(f) != 0) ok = false;
    if (ok) ok = std::rename(tmp.c_str(), dest.c_str()) == 0;
    if (!ok) std::remove(tmp.c_str());
    return ok;
  }
};
