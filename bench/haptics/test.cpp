// Vibração: ordem dos pulsos, níveis, quadro atrasado e motores desligados. SDL falso, sem controle.
// Uso: c++ -std=c++20 -Iclient/src $(pkg-config --cflags sdl3) bench/haptics/test.cpp -o /tmp/haptics && /tmp/haptics
#include <SDL3/SDL.h>
#include <cstdio>
#include <vector>
struct Call { Uint16 low, high; Uint32 ms; };
static std::vector<Call> calls; static Uint64 clockMs = 0;
static bool fakeRumble(SDL_Gamepad*, Uint16 l, Uint16 h, Uint32 ms) { calls.push_back({l, h, ms}); return true; }
static Uint64 fakeTicks() { return clockMs; }
#define SDL_RumbleGamepad fakeRumble
#define SDL_GetTicks fakeTicks
#include "haptics.hpp"
static int bad = 0, total = 0;
static void check(bool ok, const char* what) { ++total; if (!ok) { ++bad; std::printf("FALLO %s\n", what); } }
static void run(int ms, int step) { for (int i = 0; i < ms; i += step) { clockMs += step; haptics::pump(clockMs); } }
int main() {
    haptics::pad = reinterpret_cast<SDL_Gamepad*>(1);
    haptics::level = haptics::OFF; haptics::play(haptics::CHEST); run(1500, 16); check(calls.empty(), "desligada nao vibra");
    haptics::level = haptics::STRONG; haptics::play(haptics::CHEST); run(1500, 16);
    check(calls.size() == 3 && calls[2].low == 65535, "cofre: tres pulsos"); check(haptics::amount == 0, "a previa para");
    for (auto& c : calls) check(c.ms > 0 && c.ms <= 500, "cada pulso tem fim");
    auto full = calls[0].low; calls.clear();
    haptics::level = haptics::SOFT; haptics::play(haptics::CHEST); run(1500, 16); check(calls.size() == 3 && calls[0].low < full, "suave e mais fraca");
    calls.clear(); haptics::play(haptics::CHEST); clockMs += 3000; haptics::pump(clockMs); check(calls.empty(), "quadro atrasado nao junta pulsos");
    haptics::play(haptics::LEVEL_UP); run(60, 16); calls.clear(); haptics::stop(); run(1500, 16);
    check(calls.size() == 1 && !calls[0].low && !calls[0].high, "parar desliga e cancela o resto");
    calls.clear(); haptics::pad = nullptr; haptics::play(haptics::LINK); run(800, 16); haptics::stop(); check(calls.empty(), "sem controle nao chama o SDL");
    haptics::pad = reinterpret_cast<SDL_Gamepad*>(1); haptics::level = haptics::STRONG;
    auto press = [](haptics::Kind k) { run(1000, 16); calls.clear(); haptics::touched(clockMs); haptics::ui(k); run(300, 16); return calls.size(); };
    haptics::scope = haptics::SPECIAL; check(press(haptics::MOVE) == 0, "solo especiales: menus quietos");
    haptics::play(haptics::HIT); run(200, 16); check(calls.size() == 1, "solo especiales: cofre si");
    haptics::beat(1); run(200, 16); check(calls.size() == 1, "ritmo apagado");
    haptics::scope = haptics::MENUS; check(press(haptics::MOVE) == 1, "menus: un toque por movimiento");
    check(press(haptics::JUMP) == 2, "salto: dos toques");
    run(1000, 16); calls.clear(); haptics::ui(haptics::CLICK); run(300, 16); check(calls.empty(), "sin boton no vibra");
    calls.clear(); for (int i = 0; i < 63; ++i) { haptics::touched(clockMs); haptics::ui(haptics::MOVE); run(16, 16); } check(calls.size() >= 7 && calls.size() <= 10, "mantener: toques separados");
    run(1000, 16); calls.clear(); haptics::touched(clockMs); haptics::play(haptics::CHEST); haptics::ui(haptics::CLICK); run(1200, 16); check(calls.size() == 3, "el menu no corta al cofre");
    calls.clear(); haptics::touched(clockMs); haptics::ui(haptics::MOVE); run(66, 66); check(calls.size() == 1, "a 15 fps el toque no se pierde");
    haptics::scope = haptics::MUSIC; run(1000, 16); calls.clear(); haptics::beat(1); run(300, 16); check(calls.size() == 1 && calls[0].low > calls[0].high, "ritmo: manda el motor grave");
    { double prev = 0; bool grows = true; for (int l = haptics::SOFT; l < haptics::LEVELS; ++l) { haptics::level = l; run(1000, 16); calls.clear(); haptics::beat(.7f); run(250, 16);
        const double f = calls.size() == 1 ? (calls[0].low + calls[0].high) * double(calls[0].ms) : 0; grows = grows && f > prev && calls[0].ms < 200; prev = f;
        std::printf("musica %s: %d%% %d%% %u ms\n", haptics::levelName(l), calls[0].low * 100 / 65535, calls[0].high * 100 / 65535, unsigned(calls[0].ms)); }
      check(grows, "musica: cada nivel mas fuerte y con pausa entre golpes"); }
    haptics::scope = haptics::MENUS; unsigned last = 0; bool rising = true;
    for (int l = haptics::SOFT; l < haptics::LEVELS; ++l) { haptics::level = l; press(haptics::CLICK); const unsigned f = calls.empty() ? 0 : unsigned(calls[0].low) * calls[0].ms; rising = rising && f > last; last = f; }
    check(rising, "cada nivel es mas fuerte que el anterior");
    for (int k = 0; k <= haptics::BEAT; ++k) { const auto p = haptics::pattern(haptics::Kind(k)); run(1500, 16); calls.clear(); haptics::play(haptics::Kind(k)); run(1500, 4);
        bool apart = calls.size() == size_t(p.count); for (int i = 0; apart && i + 1 < p.count; ++i) apart = int(calls[size_t(i)].ms) >= 40 && p.beats[i].at + int(calls[size_t(i)].ms) < p.beats[i + 1].at; check(apart, "ultra: pulsos separados"); }
    for (int l = 0; l < haptics::LEVELS; ++l) check(haptics::levelFrom(haptics::levelName(l)) == l, "guardar y leer el nivel");
    check(haptics::levelFrom("full") == haptics::STRONG, "ajuste anterior Completa pasa a Intenso");
    haptics::level = haptics::SOFT; run(1500, 16); calls.clear();
    for (int i = 0; i < 60; ++i) { haptics::touched(clockMs); haptics::ui(haptics::ERASE); haptics::ui(haptics::CLICK); run(16, 16); }
    run(300, 16); bool only = !calls.empty(); for (auto& c : calls) only = only && !c.high; check(only && calls.size() <= 14, "mantener borrar: solo su toque");
    haptics::scope = haptics::THUMBS; check(press(haptics::CARD) == 1, "miniaturas: pasar vibra"); check(press(haptics::CLICK) == 0, "miniaturas: el resto del menu no");
    haptics::scope = haptics::MENUS; unsigned before = 0; bool up = true;
    for (int l = haptics::SOFT; l < haptics::LEVELS; ++l) { haptics::level = l; press(haptics::CARD); const unsigned f = (unsigned(calls[0].low) + calls[0].high) * calls[0].ms / 1000; std::printf("miniatura %s: %d%% %d%% %u ms\n", haptics::levelName(l), calls[0].low * 100 / 65535, calls[0].high * 100 / 65535, unsigned(calls[0].ms)); up = up && f > before; before = f; }
    check(up, "miniaturas: cada nivel mas fuerte");
    for (int i = 0; i < haptics::SCOPES; ++i) check(haptics::scopeFrom(haptics::scopeName(i)) == i, "guardar y leer que vibra");
    std::printf("%s haptics %d/%d\n", bad ? "FALLO" : "PASS", total - bad, total); return bad != 0;
}
