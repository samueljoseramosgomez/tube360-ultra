#pragma once
// Vibração do controle. Quatro alcances: só momentos especiais, também as miniaturas, também menus e vídeo, e também o ritmo da música.
// Cada toque é uma lista curta de pulsos; o SDL desliga os motores sozinho no fim de cada um. Só a thread da interface usa.
#include <SDL3/SDL.h>
#include <algorithm>
#include <cstdint>
#include <string>
#ifndef __XSDK__
#include <cstdio>
#include <cstdlib>
#endif

namespace haptics {
enum Level { OFF, SOFT, MEDIUM, STRONG, ULTRA, LEVELS };
enum Scope { SPECIAL, THUMBS, MENUS, MUSIC, SCOPES };
// Até SLEEP são momentos especiais; de MOVE em diante, respostas curtas a um botão (só com MENUS ou MUSIC; CARD, passar entre miniaturas, também com THUMBS).
enum Kind { LINK, HIT, CHEST, LEVEL_UP, MISSION, FAIL, SLEEP,
            // Avisos: un toque distinto para cada uno, al compás de su sonido (notice_sound.hpp).
            N_XP, N_MISSION, N_ACHIEVE, N_PASS, N_CHEST, N_LEVEL, N_NEAR, N_SHIELD, N_LOST, N_FRIEND, N_FRIEND_OK, N_REACT, N_DUEL, N_WIN, N_PASSED, N_SEASON, N_LINK,
            MOVE, CARD, CLICK, BACK, WALL, JUMP, GOOD, TICK, SPACE, ERASE, SEND, BEAT };
struct Beat { int at, ms; float low, high; };  // ms desde o começo, duração, motor grave e agudo (0 a 1)
struct Pattern { const Beat* beats; int count; };
inline int level = STRONG, scope = MENUS;
inline SDL_Gamepad* pad = nullptr;
inline Pattern playing{nullptr, 0};
inline int next = 0;
inline bool special = false;
inline float boost = 1, amount = 0;  // amount: força do pulso de agora (a prévia das Configurações balança com ela)
inline uint64_t began = 0, amountUntil = 0, touchedAt = 0, uiAt = 0, askedAt = 0;

inline const char* levelName(int l) { static const char* n[] = {"off", "soft", "medium", "strong", "ultra"}; return n[std::clamp(l, 0, LEVELS - 1)]; }
inline int levelFrom(const char* s) {
    const std::string v = s;
    for (int l = OFF; l < LEVELS; ++l) if (v == levelName(l)) return l;
    return STRONG;  // o padrão; também "full", nome da primeira prova da 8.1
}
// Cada nível soma força e duração: de STRONG em diante o pulso mais forte já usa o motor inteiro e quem cresce são os fracos.
inline float power(int l) { static const float p[] = {0, .65f, .85f, 1.1f, 1.9f}; return p[std::clamp(l, 0, LEVELS - 1)]; }
inline int length(int l, int ms) { static const int p[] = {100, 100, 115, 130, 150}; return ms * p[std::clamp(l, 0, LEVELS - 1)] / 100; }
inline const char* scopeName(int s) { static const char* n[] = {"special", "thumbs", "menus", "music"}; return n[std::clamp(s, 0, SCOPES - 1)]; }
inline int scopeFrom(const char* s) { const std::string v = s; for (int i = 0; i < SCOPES; ++i) if (v == scopeName(i)) return i; return MENUS; }
inline Pattern pattern(Kind k) {
    static const Beat link[] = {{0, 90, .3f, .7f}, {170, 130, .3f, .9f}};
    static const Beat hit[] = {{0, 90, .7f, .4f}};
    static const Beat chest[] = {{0, 140, .9f, .6f}, {260, 120, .5f, .5f}, {620, 380, 1.f, .8f}};
    static const Beat up[] = {{0, 110, .4f, .6f}, {180, 110, .6f, .7f}, {360, 360, 1.f, 1.f}};
    static const Beat mission[] = {{0, 100, .4f, .6f}, {170, 180, .7f, .7f}};
    static const Beat fail[] = {{0, 220, .9f, 0}, {320, 220, .9f, 0}};
    static const Beat sleep[] = {{0, 160, .5f, .5f}};
    static const Beat move[] = {{0, 55, .2f, .9f}};
    static const Beat card[] = {{0, 80, .55f, 1.f}};  // a miniatura "pesa" mais que uma linha de menu
    static const Beat click[] = {{0, 65, .5f, .9f}};
    static const Beat back[] = {{0, 60, .6f, 0}};
    static const Beat wall[] = {{0, 90, .85f, 0}};
    static const Beat jump[] = {{0, 50, 0, .9f}, {95, 60, .5f, .9f}};
    static const Beat good[] = {{0, 70, .4f, .8f}, {130, 110, .6f, 1.f}};
    static const Beat tick[] = {{0, 75, .5f, .95f}};
    // Teclado: espaço é um toque largo e macio; apagar, dois graves curtos; enviar, três que sobem.
    static const Beat space[] = {{0, 120, .6f, .5f}};
    static const Beat erase[] = {{0, 60, .95f, 0}, {110, 60, .95f, 0}};
    static const Beat send[] = {{0, 60, .1f, .8f}, {105, 70, .55f, 1.f}, {220, 150, 1.f, 1.f}};
    static const Beat beat[] = {{0, 95, 1.f, .35f}};  // o grave leva o compasso; o agudo só dá o ataque
    // Avisos. Pulsos de 80 ms o más y con un motor a media fuerza por lo menos: por debajo, el motor del mando no llega a moverse.
    static const Beat nXp[] = {{0, 90, .45f, .95f}};
    static const Beat nMission[] = {{0, 120, 1.f, .5f}, {220, 200, .6f, 1.f}};                                   // golpe y remate
    static const Beat nAchieve[] = {{0, 80, .2f, .7f}, {130, 80, .4f, .85f}, {270, 220, .8f, 1.f}};              // sube
    static const Beat nPass[] = {{0, 80, 0, .7f}, {120, 80, .2f, .8f}, {240, 80, .45f, .9f}, {360, 140, .8f, 1.f}};  // cuatro peldaños
    static const Beat nChest[] = {{0, 80, .9f, .2f}, {130, 80, .9f, .3f}, {260, 80, 1.f, .4f}, {500, 320, .6f, 1.f}};  // tres golpes y se abre
    static const Beat nLevel[] = {{180, 80, .1f, .55f}, {330, 80, .3f, .7f}, {480, 90, .5f, .85f}, {780, 480, 1.f, 1.f}};  // carga y estallido
    static const Beat nNear[] = {{0, 80, .1f, .7f}, {140, 80, .3f, .8f}, {280, 90, .5f, .9f}};                   // queda a medias
    static const Beat nShield[] = {{0, 300, .9f, .35f}, {400, 160, .5f, .2f}};                                   // campana
    static const Beat nLost[] = {{0, 190, .95f, 0}, {280, 320, .6f, 0}};                                         // solo graves, cae
    static const Beat nFriend[] = {{0, 85, .25f, .9f}, {130, 150, .65f, 1.f}};                                   // ta-tán
    static const Beat nFriendOk[] = {{0, 85, .25f, .9f}, {130, 100, .65f, 1.f}, {270, 90, .2f, .9f}, {390, 200, .7f, 1.f}};
    static const Beat nReact[] = {{0, 85, .25f, .9f}, {130, 100, .65f, 1.f}, {280, 80, 0, .85f}, {400, 80, 0, .9f}, {520, 90, 0, 1.f}};  // chispea
    static const Beat nDuel[] = {{200, 170, 1.f, 1.f}, {420, 80, .8f, .2f}, {560, 260, 1.f, .7f}};               // choque y tambor
    static const Beat nWin[] = {{0, 80, .5f, .8f}, {130, 80, .5f, .85f}, {260, 90, .6f, .9f}, {410, 420, 1.f, 1.f}};  // fanfarria
    static const Beat nPassed[] = {{0, 90, .1f, .85f}, {130, 200, .8f, 0}};                                      // de agudo a grave
    static const Beat nSeason[] = {{0, 80, 0, .8f}, {120, 80, .3f, .6f}, {240, 80, 0, .8f}, {360, 80, .3f, .6f}, {480, 220, .5f, 1.f}};  // cascabeles
    static const Beat nLink[] = {{0, 90, .7f, .3f}, {130, 180, .4f, 1.f}};                                       // encaja
    switch (k) {
        case N_XP: return {nXp, 1};
        case N_MISSION: return {nMission, 2};
        case N_ACHIEVE: return {nAchieve, 3};
        case N_PASS: return {nPass, 4};
        case N_CHEST: return {nChest, 4};
        case N_LEVEL: return {nLevel, 4};
        case N_NEAR: return {nNear, 3};
        case N_SHIELD: return {nShield, 2};
        case N_LOST: return {nLost, 2};
        case N_FRIEND: return {nFriend, 2};
        case N_FRIEND_OK: return {nFriendOk, 4};
        case N_REACT: return {nReact, 5};
        case N_DUEL: return {nDuel, 3};
        case N_WIN: return {nWin, 4};
        case N_PASSED: return {nPassed, 2};
        case N_SEASON: return {nSeason, 5};
        case N_LINK: return {nLink, 2};
        case LINK: return {link, 2};
        case HIT: return {hit, 1};
        case CHEST: return {chest, 3};
        case LEVEL_UP: return {up, 3};
        case MISSION: return {mission, 2};
        case FAIL: return {fail, 2};
        case SLEEP: return {sleep, 1};
        case MOVE: return {move, 1};
        case CARD: return {card, 1};
        case CLICK: return {click, 1};
        case BACK: return {back, 1};
        case WALL: return {wall, 1};
        case JUMP: return {jump, 2};
        case GOOD: return {good, 2};
        case TICK: return {tick, 1};
        case SPACE: return {space, 1};
        case ERASE: return {erase, 2};
        case SEND: return {send, 3};
        default: return {beat, 1};
    }
}
inline void stop() {
    playing = {nullptr, 0}; next = 0; amount = 0; amountUntil = 0; special = false;
    if (pad) SDL_RumbleGamepad(pad, 0, 0, 0);
}
inline void start(Kind k, float strength, int delay = 0) { playing = pattern(k); next = 0; boost = strength; began = SDL_GetTicks() + uint64_t(delay); special = k < MOVE;
#ifndef __XSDK__
    static const bool trace = std::getenv("XT_TRACE_HAPTICS") != nullptr;  // no PC não se sente: mostra cada toque
    if (trace) { static const char* names[] = {"LINK","HIT","CHEST","LEVEL_UP","MISSION","FAIL","SLEEP","N_XP","N_MISSION","N_ACHIEVE","N_PASS","N_CHEST","N_LEVEL","N_NEAR","N_SHIELD","N_LOST","N_FRIEND","N_FRIEND_OK","N_REACT","N_DUEL","N_WIN","N_PASSED","N_SEASON","N_LINK","MOVE","CARD","CLICK","BACK","WALL","JUMP","GOOD","TICK","SPACE","ERASE","SEND","BEAT"}; std::fprintf(stderr, "toque: %s %.2f\n", names[k], strength); }
#endif
}
// Momento especial: vibra em qualquer alcance e passa por cima das respostas curtas.
// delay: ms hasta el primer pulso (el aviso suena y vibra cuando la medalla llega a su sitio).
inline void play(Kind k, float strength = 1, int delay = 0) { if (level != OFF) start(k, strength, delay); }
inline bool busy(uint64_t now) { return special && (playing.beats || now < amountUntil); }
// O botão foi apertado agora: só o que vem logo depois conta como resposta. Um aviso que aparece sozinho não vibra.
inline void touched(uint64_t now) { touchedAt = now; }
inline void ui(Kind k) {
    const uint64_t now = SDL_GetTicks();
    if (level == OFF || scope == SPECIAL || (scope == THUMBS && k != CARD) || busy(now) || !touchedAt || now - touchedAt > 250) return;
    const bool sameFrame = askedAt && now - askedAt < 12; askedAt = now;
    if (sameFrame) return;
    // A primeira resposta do quadro vale; segurando uma direção, os toques ficam separados em vez de virar um zumbido.
    if (uiAt && now - uiAt < (k == MOVE || k == TICK ? 100u : k == ERASE ? 200u : k == CARD ? 150u : 30u)) return;
    uiAt = now; start(k, 1);
}
inline void beat(float strength) {  // ritmo da Música: não passa por cima de nada que já esteja vibrando
    if (level == OFF || scope != MUSIC || playing.beats || SDL_GetTicks() < amountUntil) return;
    start(BEAT, std::clamp(strength, .7f, 1.f));
}
// Uma vez por quadro. Um quadro atrasado pula os pulsos que já passaram em vez de juntar todos.
inline void pump(uint64_t now) {
    if (amountUntil && now >= amountUntil) { amount = 0; amountUntil = 0; }
    if (!playing.beats || now < began) return;
    const int el = now > began ? int(std::min<uint64_t>(now - began, 60000)) : 0;
    while (next < playing.count && el >= playing.beats[next].at) {
        const Beat& b = playing.beats[next++];
        // As respostas de um pulso só nunca se perdem, nem num quadro lento.
        if (el >= b.at + b.ms && (special || el > 400)) continue;
        const float k = boost * power(level);
        int ms = length(level, b.ms);
        if (next < playing.count) ms = std::min(ms, playing.beats[next].at - b.at - 25);  // os toques seguidos continuam separados
        auto motor = [&](float v) { return Uint16(std::clamp(v * k, 0.f, 1.f) * 65535); };
        amount = std::clamp(std::max(b.low, b.high) * k, 0.f, 1.f); amountUntil = now + uint64_t(ms);
        if (pad) SDL_RumbleGamepad(pad, motor(b.low), motor(b.high), Uint32(ms));
    }
    if (next >= playing.count) playing = {nullptr, 0};
}
}  // namespace haptics
