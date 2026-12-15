#pragma once
#include <cstdint>

struct PlayerUI {
  enum Panel { NONE, CAPTIONS, QUALITY, SOUND, TRACKS, COMMENTS_PANEL, SPEED_PANEL, CHAPTERS_PANEL } panel = NONE;
  enum Option { TRANSPORT, CC, VIDEO, AUDIO, TRACK, TIMER, RATE, DISLIKE, COMMENTS, SPEED, LOOP, SHARE, CHANNEL, EDGE, COUNT };
  bool tracks = false, share = false;  // opções que só existem às vezes: faixas de áudio e "Recomendar a um amigo"
  bool hidden(int option) const { return (option == TRACK && !tracks) || (option == SHARE && !share); }
  uint64_t until = 0;
  bool options = false;
  // Botão Descargar ao lado do tempo: fica entre o play (TRANSPORT) e a primeira opção (CC) na navegação.
  bool download = false, downloadSlot = false;
  // Estantería bajo los iconos (abajo desde la fila de opciones): A continuación, Del canal, Relacionados.
  bool shelf = false; int shelfTab = 0, shelfSel = 0; uint64_t shelfAt = 0;
  int selected = TIMER, panelSel = 0, sleepRow = 0;
  static constexpr uint64_t timeout = 5000;

  bool visible(uint64_t now) const { return shelf || options || panel != NONE || now < until; }
  void touch(uint64_t now) { until = now + timeout; }
  void reset(uint64_t now) { options = false; download = false; shelf = false; panel = NONE; sleepRow = 0; if (hidden(selected)) selected = selected == TRACK ? VIDEO : CHANNEL; touch(now); }
  // Retorna o salto somente quando a trilha já tinha o foco antes do toque.
  int direction(uint64_t now, int horizontal, int vertical, int optionCount = EDGE) {
    if (!visible(now)) { options = false; touch(now); return 0; }
    touch(now);
    if (options) {
      if (download) {
        download = false;
        if (horizontal > 0) selected = CC;
        else if (horizontal < 0) selected = TRANSPORT;
        else download = vertical >= 0;
        if (vertical < 0) options = false;
        return 0;
      }
      if (downloadSlot && ((horizontal > 0 && selected == TRANSPORT) || (horizontal < 0 && selected == CC))) {
        download = true; selected = TRANSPORT; return 0;
      }
      if (vertical > 0 && !horizontal) { shelf = true; shelfSel = 0; shelfAt = now; return 0; }
      selected = (selected + horizontal + optionCount) % optionCount;
      if (hidden(selected)) selected = (selected + (horizontal < 0 ? -1 : 1) + optionCount) % optionCount;
      if (vertical < 0) options = false;
      return 0;
    }
    if (vertical > 0) options = true;
    return horizontal;
  }
  // false: a barra já estava escondida, então B pode sair do vídeo.
  bool back(uint64_t now) {
    if (panel != NONE) { panel = NONE; touch(now); return true; }
    if (shelf) { shelf = false; touch(now); return true; }
    if (options) { options = false; download = false; touch(now); return true; }
    if (visible(now)) { until = 0; return true; }
    return false;
  }
};
