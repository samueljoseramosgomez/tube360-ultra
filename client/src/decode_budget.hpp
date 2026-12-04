#pragma once
#include <cstddef>
#include <cstdint>
#include <cstdio>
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
struct QueueBudget { int capacity = 10, startup = 6; };
inline QueueBudget decodeQueue(int height, double fps, size_t freeBytes) {
  // Oito superfícies extras de até 4 MiB; retém pelo menos 64 MiB livres.
  if (height >= 1080 && fps > 0 && fps <= 30.1 && freeBytes >= (96u << 20)) return {18,12};
  return {};
}
}
