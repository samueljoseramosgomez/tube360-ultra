#pragma once
#include <cstdint>

// Vigia o Guide (e os diálogos do XAM) pela notificação XN_SYS_UI, que o XAM manda ao título quando abre e fecha (xsdk_system_ui_open).
// Não depende do display: o contador de quadros que o XAM desenha por baixo do Guide (xsdk_present_stats().system_frames) não anda no
// display do kernel (SD/entrelaçado), onde o Guide nem aparece. Nesse modo ninguém verificou no console que a notificação chega, então o app
// registra "guide: desconhecido" uma vez, e a ausência de linha "guide:" num relatório não prova que o Guide não foi usado.
// A linha mostra, numa sessão não fechada, se ela terminou com o Guide aberto (Xbox Home, desligar pelo Guide). Só observa; não decide
// se a sessão é limpa.
struct GuideWatch {
  static constexpr uint64_t intervalMs = 0;  // a cada quadro: se o Guide travar o console, a linha já foi gravada
  uint64_t checked = 0;
  bool primed = false, open = false;
  template <class Read, class Report> void sample(uint64_t nowMs, Read read, Report report) {
    if (primed && nowMs - checked < intervalMs) return;
    checked = nowMs;
    bool value = read();
    if (!primed) { primed = true; open = value; if (value) report(true); return; }
    if (value != open) { open = value; report(value); }
  }
};
