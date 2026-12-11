#pragma once
// Estatísticas do ano para "Tu año en Tube360". Tudo fica no console (year-stats-AAAA.txt na pasta da app); nada é enviado.
// O registro só conta a partir da versão que o trouxe (5.7.6): antes disso a app não guardava fechas nem tempo visto.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <map>
#include <string>
#include <vector>
#include "progress.hpp"

namespace yearstats {
struct Video { std::string id, title, channel; int plays = 0; double sec = 0; bool music = false; };
struct Year {
  int year = 0, plays = 0;
  double total = 0, month[12] = {}, hour[24] = {}, weekday[7] = {};
  std::map<std::string, double> channels;   // canal → segundos
  std::map<int, double> quality;            // altura (720, 1080…) → segundos
  double musicTotal = 0; int musicPlays = 0;  // 5.7.7: o que foi ouvido na Música
  std::map<std::string, double> artists;     // artista (Música) → segundos
  std::vector<Video> videos;                // os mais vistos (limite abaixo)
  std::vector<unsigned char> days = std::vector<unsigned char>(367, 0);  // dias do ano com algo visto (1..366)
  static constexpr size_t VIDEO_LIMIT = 400, CHANNEL_LIMIT = 300;

  static std::string clean(std::string s, size_t limit) {
    for (auto& c : s) if ((unsigned char)c < 32) c = ' ';
    if (s.size() > limit) { size_t n = limit; while (n && ((unsigned char)s[n] & 0xc0) == 0x80) --n; s.resize(n); }
    return s;
  }
  Video* find(const std::string& id) { for (auto& v : videos) if (v.id == id) return &v; return nullptr; }
  void trim() {
    if (videos.size() > VIDEO_LIMIT) {
      std::sort(videos.begin(), videos.end(), [](const Video& a, const Video& b) { return a.plays != b.plays ? a.plays > b.plays : a.sec > b.sec; });
      videos.resize(VIDEO_LIMIT);
    }
    while (artists.size() > CHANNEL_LIMIT) {
      auto low = artists.begin(); for (auto it = artists.begin(); it != artists.end(); ++it) if (it->second < low->second) low = it;
      artists.erase(low);
    }
    while (channels.size() > CHANNEL_LIMIT) {
      auto low = channels.begin(); for (auto it = channels.begin(); it != channels.end(); ++it) if (it->second < low->second) low = it;
      channels.erase(low);
    }
  }
  bool load(const std::string& path, int y) {
    *this = Year{}; year = y;
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    char buf[2048]; bool head = false;
    while (std::fgets(buf, sizeof buf, f)) {
      std::string line(buf); while (!line.empty() && (line.back() == '\n' || line.back() == '\r')) line.pop_back();
      std::vector<std::string> p; size_t a = 0;
      for (size_t b; (b = line.find('\t', a)) != std::string::npos; a = b + 1) p.push_back(line.substr(a, b - a));
      p.push_back(line.substr(a));
      if (p.empty()) continue;
      if (p[0] == "v1" && p.size() >= 4) { head = std::atoi(p[1].c_str()) == y; total = std::atof(p[2].c_str()); plays = std::atoi(p[3].c_str()); }
      else if (!head) break;
      else if (p[0] == "m" && p.size() == 3) { int i = std::atoi(p[1].c_str()); if (i >= 0 && i < 12) month[i] = std::atof(p[2].c_str()); }
      else if (p[0] == "h" && p.size() == 3) { int i = std::atoi(p[1].c_str()); if (i >= 0 && i < 24) hour[i] = std::atof(p[2].c_str()); }
      else if (p[0] == "w" && p.size() == 3) { int i = std::atoi(p[1].c_str()); if (i >= 0 && i < 7) weekday[i] = std::atof(p[2].c_str()); }
      else if (p[0] == "d" && p.size() == 2) { for (size_t i = 0; i < p[1].size() && i + 1 < days.size(); ++i) days[i + 1] = p[1][i] == '1'; }
      else if (p[0] == "c" && p.size() == 3) channels[p[2]] = std::atof(p[1].c_str());
      else if (p[0] == "q" && p.size() == 3) quality[std::atoi(p[1].c_str())] = std::atof(p[2].c_str());
      else if (p[0] == "v" && (p.size() == 6 || p.size() == 7)) videos.push_back({p[1], p[4], p[5], std::atoi(p[2].c_str()), std::atof(p[3].c_str()), p.size() == 7 && p[6] == "m"});
      else if (p[0] == "M" && p.size() == 3) { musicTotal = std::atof(p[1].c_str()); musicPlays = std::atoi(p[2].c_str()); }
      else if (p[0] == "a" && p.size() == 3) artists[p[2]] = std::atof(p[1].c_str());
    }
    std::fclose(f);
    if (!head) { *this = Year{}; year = y; return false; }
    return true;
  }
  bool save(const std::string& path) const {
    const std::string tmp = path + ".tmp";
    FILE* f = std::fopen(tmp.c_str(), "wb");
    if (!f) return false;
    bool ok = std::fprintf(f, "v1\t%d\t%.0f\t%d\n", year, total, plays) > 0;
    for (int i = 0; i < 12; ++i) if (month[i] > 0) ok = ok && std::fprintf(f, "m\t%d\t%.0f\n", i, month[i]) > 0;
    for (int i = 0; i < 24; ++i) if (hour[i] > 0) ok = ok && std::fprintf(f, "h\t%d\t%.0f\n", i, hour[i]) > 0;
    for (int i = 0; i < 7; ++i) if (weekday[i] > 0) ok = ok && std::fprintf(f, "w\t%d\t%.0f\n", i, weekday[i]) > 0;
    std::string d; for (size_t i = 1; i < days.size(); ++i) d += days[i] ? '1' : '0';
    ok = ok && std::fprintf(f, "d\t%s\n", d.c_str()) > 0;
    for (const auto& c : channels) ok = ok && std::fprintf(f, "c\t%.0f\t%s\n", c.second, c.first.c_str()) > 0;
    for (const auto& q : quality) ok = ok && std::fprintf(f, "q\t%d\t%.0f\n", q.first, q.second) > 0;
    if (musicTotal > 0) ok = ok && std::fprintf(f, "M\t%.0f\t%d\n", musicTotal, musicPlays) > 0;
    for (const auto& a : artists) ok = ok && std::fprintf(f, "a\t%.0f\t%s\n", a.second, a.first.c_str()) > 0;
    for (const auto& v : videos) ok = ok && std::fprintf(f, v.music ? "v\t%s\t%d\t%.0f\t%s\t%s\tm\n" : "v\t%s\t%d\t%.0f\t%s\t%s\n", v.id.c_str(), v.plays, v.sec, v.title.c_str(), v.channel.c_str()) > 0;
    ok = std::fclose(f) == 0 && ok;
    if (ok) { std::remove(path.c_str()); ok = std::rename(tmp.c_str(), path.c_str()) == 0; }
    else std::remove(tmp.c_str());
    return ok;
  }
  // Resumo pronto para as telas.
  struct Summary {
    double hours = 0; int plays = 0, bestMonth = -1, bestHour = -1, bestWeekday = -1, streak = 0, quality = 0, activeDays = 0;
    std::vector<std::pair<std::string, double>> topChannels; Video topVideo; double monthHours[12] = {};
    double musicHours = 0; int musicPlays = 0; std::vector<std::pair<std::string, double>> topArtists; Video topSong;
  };
  Summary summary() const {
    Summary s; s.hours = total / 3600; s.plays = plays;
    for (int i = 0; i < 12; ++i) { s.monthHours[i] = month[i] / 3600; if (month[i] > 0 && (s.bestMonth < 0 || month[i] > month[s.bestMonth])) s.bestMonth = i; }
    for (int i = 0; i < 24; ++i) if (hour[i] > 0 && (s.bestHour < 0 || hour[i] > hour[s.bestHour])) s.bestHour = i;
    for (int i = 0; i < 7; ++i) if (weekday[i] > 0 && (s.bestWeekday < 0 || weekday[i] > weekday[s.bestWeekday])) s.bestWeekday = i;
    int run = 0; for (size_t i = 1; i < days.size(); ++i) { if (days[i]) { ++s.activeDays; s.streak = std::max(s.streak, ++run); } else run = 0; }
    double best = 0; for (const auto& q : quality) if (q.second > best) { best = q.second; s.quality = q.first; }
    for (const auto& c : channels) s.topChannels.push_back(c);
    std::sort(s.topChannels.begin(), s.topChannels.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
    if (s.topChannels.size() > 5) s.topChannels.resize(5);
    for (const auto& v : videos) if (v.plays > s.topVideo.plays || (v.plays == s.topVideo.plays && v.sec > s.topVideo.sec)) s.topVideo = v;
    s.musicHours = musicTotal / 3600; s.musicPlays = musicPlays;
    for (const auto& a : artists) s.topArtists.push_back(a);
    std::sort(s.topArtists.begin(), s.topArtists.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
    if (s.topArtists.size() > 3) s.topArtists.resize(3);
    for (const auto& v : videos) if (v.music && (v.plays > s.topSong.plays || (v.plays == s.topSong.plays && v.sec > s.topSong.sec))) s.topSong = v;
    return s;
  }
};

// Conta o tempo assistido: a app chama tick() a cada quadro e o registro grava a cada minuto visto.
struct Recorder {
  std::string dir; Year data; int loadedYear = 0;
  std::string sessionId; double sessionSec = 0; bool counted = false;
  double pending = 0; std::string pendingId, pendingTitle, pendingChannel; int pendingHeight = 0; bool pendingMusic = false;
  uint64_t lastTick = 0;
  std::string path(int y) const { return dir + "year-stats-" + std::to_string(y) + ".txt"; }
  Year& year(int y) {
    if (loadedYear != y) { data.load(path(y), y); loadedYear = y; }
    return data;
  }
  // Novo vídeo (ou o mesmo de novo depois de acabar): nova "vez vista" quando passar de 30 s.
  void restart() { sessionId.clear(); }
  void tick(uint64_t now, bool watching, const std::string& id, const std::string& title, const std::string& channel, int height, bool music = false) {
    const double dt = lastTick ? std::min(0.5, (now - lastTick) / 1000.0) : 0; lastTick = now;
    if (!watching || id.size() != 11) { if (pending >= 5) flush(); return; }
    if ((id != pendingId || music != pendingMusic) && pending > 0) flush();
    if (id != sessionId) { sessionId = id; sessionSec = 0; counted = false; }
    pendingId = id; pendingTitle = title; pendingChannel = channel; pendingMusic = music; if (height > 0) pendingHeight = height;
    pending += dt; sessionSec += dt;
    if (pending >= 60 || (!counted && sessionSec >= 30)) flush();
  }
  void flush() {
    if (pending <= 0 || pendingId.empty()) { pending = 0; return; }
    const prog::Date d = prog::today();
    if (!d.valid) { pending = 0; return; }  // relógio não acertado: não dá para saber o dia
    Year& y = year(d.y);
    std::time_t t = std::time(nullptr); std::tm* lt = std::localtime(&t); const int hr = lt ? lt->tm_hour : 12;
    y.total += pending; y.month[d.m - 1] += pending; y.hour[hr] += pending; y.weekday[prog::weekdayMon0(d.day)] += pending;
    const int doy = d.day - prog::daysFromCivil(d.y, 1, 1) + 1; if (doy >= 1 && doy < (int)y.days.size()) y.days[(size_t)doy] = 1;
    if (!pendingChannel.empty()) y.channels[Year::clean(pendingChannel, 120)] += pending;
    if (pendingHeight > 0 && !pendingMusic) y.quality[pendingHeight] += pending;
    if (pendingMusic) { y.musicTotal += pending; if (!pendingChannel.empty()) y.artists[Year::clean(pendingChannel, 120)] += pending; }
    Video* v = y.find(pendingId);
    if (!v) { y.videos.push_back({pendingId, Year::clean(pendingTitle, 200), Year::clean(pendingChannel, 120), 0, 0}); v = &y.videos.back(); }
    v->sec += pending; if (!pendingTitle.empty()) v->title = Year::clean(pendingTitle, 200);
    if (pendingMusic) v->music = true;
    if (!counted && sessionSec >= 30 && pendingId == sessionId) { counted = true; ++v->plays; ++y.plays; if (pendingMusic) ++y.musicPlays; }
    pending = 0; y.trim(); y.save(path(d.y));
  }
};
}  // namespace yearstats
