#pragma once
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include "quality_label.hpp"
#ifdef __XSDK__
#include "xsdk/kernel.h"
#endif

namespace video {
inline size_t titleFreeBytes() {
#ifdef __XSDK__
  MM_QUERY_STATISTICS_RESULT memory{}; memory.size = sizeof(memory);
  if (!NT_SUCCESS(MmQueryStatistics(&memory))) return 0;
  return size_t(memory.title.available_pages) * 4096;
#else
  return SIZE_MAX;
#endif
}
// Monitor de rendimento: RAM total e usada. Xbox: memória física do console (livre para o título);
// PC: só a memória residente deste processo (app=true).
inline void memoryUse(long long& used, long long& total, bool& app) {
#ifdef __XSDK__
  MM_QUERY_STATISTICS_RESULT memory{}; memory.size = sizeof(memory); app = false;
  if (!NT_SUCCESS(MmQueryStatistics(&memory))) { used = total = 0; return; }
  total = (long long)memory.total_physical_pages * 4096;
  used = total - (long long)memory.title.available_pages * 4096;
#else
  app = true; used = total = 0;
  if (std::FILE* f = std::fopen("/proc/self/status", "r")) {
    char line[256];
    while (std::fgets(line, sizeof line, f)) { long long kb = 0; if (std::sscanf(line, "VmRSS: %lld kB", &kb) == 1) used = kb * 1024; }
    std::fclose(f);
  }
  if (std::FILE* f = std::fopen("/proc/meminfo", "r")) {
    char line[256];
    while (std::fgets(line, sizeof line, f)) { long long kb = 0; if (std::sscanf(line, "MemTotal: %lld kB", &kb) == 1) total = kb * 1024; }
    std::fclose(f);
  }
#endif
}
// Memoria física total de la consola (512 MiB); 0 en el PC, donde no hay un límite de la consola que respetar.
inline size_t physicalBytes() {
#ifdef __XSDK__
  MM_QUERY_STATISTICS_RESULT memory{}; memory.size = sizeof(memory);
  return NT_SUCCESS(MmQueryStatistics(&memory)) ? size_t(memory.total_physical_pages) * 4096 : 0;
#else
  return 0;
#endif
}
struct QueueBudget { int capacity = 10, startup = 6; };
inline QueueBudget decodeQueue(int height, double fps, size_t freeBytes, int width = 0, size_t totalBytes = 0) {
  // Oito superfícies extras de até 4 MiB; retém pelo menos 64 MiB livres.
  // 1080p a 30, 25, 24 o menos, también el cine recortado (1920x800). Con 128 MiB libres guarda 24 (0,8 s a 30 fps):
  // aguanta mejor los picos al abrir la barra o los comentarios.
  const bool full = height >= 1080 || playback::labelHeight(width, height) == 1080;
  // 8.1.3: 1080p a 30 fps o menos puede usar RAM hasta que la consola tenga 400 MiB ocupados. Cada imagen de más
  // cuesta una superficie (~3,1 MiB). Tope 36: con el DPB y los hilos cabe en el pool de 160 MiB de vídeo.
  if (full && fps > 0 && fps <= 30.1 && totalBytes > (400u << 20)) {
    const size_t reserve = totalBytes - (size_t(400) << 20);
    const size_t w = size_t(width > 0 ? width : 1920), h = size_t(std::max(height, 1));
    const size_t surface = ((w + 63) & ~size_t(63)) * ((h + 31) & ~size_t(31)) * 3 / 2;
    const size_t room = freeBytes > reserve ? (freeBytes - reserve) / surface : 0;
    const int capacity = int(std::min<size_t>(36, room));
    if (capacity >= 24) return {capacity, 12};
  }
  if (full && fps > 0 && fps <= 30.1 && freeBytes >= (128u << 20)) return {24,12};
  if (full && fps > 0 && fps <= 30.1 && freeBytes >= (96u << 20)) return {18,12};
  // 720p a más de 30 fps: diez imágenes son solo 0,17 s. Guarda 24 (unos 20 MiB más) y 30 si sobra memoria. Empieza con
  // seis, como siempre, y llena el resto mientras se ve. Casi sin memoria (menos de 48 MiB) se queda en diez.
  if (height < 1080 && playback::labelHeight(width, height) == 720 && fps > 30.1 && fps <= 60.1) {
    if (freeBytes >= (128u << 20)) return {30,6};
    if (freeBytes >= (48u << 20)) return {24,6};
  }
  return {};
}
}
