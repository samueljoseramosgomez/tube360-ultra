#pragma once
// Progresso estilo "liga": EXP, racha diária, níveis, rangos, objetos desbloqueáveis e temas de temporada.
// Só lógica e arquivo (progress.txt ao lado de settings.txt); o desenho fica em progress_ui.hpp e o ranking em rank.hpp.
//
// Regras de EXP (com tetos diários para ninguém "farmar" deixando um vídeo rodando a noite toda):
//   - Visita diária: +10, e +2 por dia de racha (até +14).
//   - Assistir: +2 por minuto de vídeo tocando, até 120 por dia. Em data comemorativa vale o dobro (teto também).
//   - Vídeo assistido (3 min do mesmo vídeo): +5, até 50 por dia.
//   - Meta diária (30 EXP no dia): +10.
//   - Guia: +25 de boas-vindas, +20 por passo e +50 ao terminar.
//   - Presente de temporada: +30 na primeira abertura em cada data comemorativa do ano.
#include <algorithm>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>
#include "i18n.hpp"

namespace prog {
using std::string;

struct Name {
    const char* t[4];
    const char* get(i18n::Lang l) const { int i = int(l); return t[i >= 0 && i < 4 ? i : 0]; }
};

// ---------- Calendário (dias desde 1970-01-01, hora local) ----------
inline int daysFromCivil(int y, int m, int d) {
    y -= m <= 2;
    const int era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = unsigned(y - era * 400);
    const unsigned doy = unsigned((153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1);
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + int(doe) - 719468;
}
inline int weekOf(int day) { return (day + 3) / 7; }        // semanas começam na segunda-feira
inline int weekdayMon0(int day) { return (day + 3) % 7; }   // 0 = segunda ... 6 = domingo
// n-ésimo dia da semana (0 = segunda) do mês.
inline int nthWeekday(int y, int m, int weekday, int n) {
    int first = daysFromCivil(y, m, 1);
    return first + (weekday - weekdayMon0(first) + 7) % 7 + 7 * (n - 1);
}
struct Date { int y = 0, m = 0, d = 0, day = 0; bool valid = false; };
// 8.0.1: últimos dias (inclusive) em que o progresso ficou desligado nas Configurações: não quebram a racha nem o cofre.
inline int pauseFrom = 0, pauseTo = 0;
inline int pausedDays(int last, int day) {  // quantos dias entre last e day (sem eles) estavam em pausa
    if (last <= 0 || pauseFrom <= 0 || pauseTo < pauseFrom) return 0;
    return std::max(0, std::min(day - 1, pauseTo) - std::max(last + 1, pauseFrom) + 1);
}
// Relógio do console. Antes de 2024 o relógio não foi acertado: sem racha nem temporadas.
// XT_DATE=AAAA-MM-DD simula uma data nos testes.
inline Date today() {
    Date r;
    if (const char* fake = std::getenv("XT_DATE")) {
        if (std::sscanf(fake, "%d-%d-%d", &r.y, &r.m, &r.d) == 3) { r.day = daysFromCivil(r.y, r.m, r.d); r.valid = true; return r; }
    }
    std::time_t t = std::time(nullptr);
    std::tm* lt = std::localtime(&t);
    if (!lt) return r;
    r.y = lt->tm_year + 1900; r.m = lt->tm_mon + 1; r.d = lt->tm_mday;
    r.day = daysFromCivil(r.y, r.m, r.d);
    r.valid = r.y >= 2024 && r.y < 2100;
    return r;
}

// Minuto do dia no relógio do console (0-1439; -1 sem relógio). XT_TIME=HH:MM simula a hora nos testes.
inline int localMinute() {
    if (const char* fake = std::getenv("XT_TIME")) { int h = 0, m = 0; if (std::sscanf(fake, "%d:%d", &h, &m) == 2) return std::clamp(h, 0, 23) * 60 + std::clamp(m, 0, 59); }
    const std::time_t t = std::time(nullptr); const std::tm* lt = std::localtime(&t);
    return lt ? lt->tm_hour * 60 + lt->tm_min : -1;
}
inline int64_t nowSecs() { return int64_t(std::time(nullptr)); }

// Segundos que faltam para o dia virar no relógio do console (1 a 86400): contagens do baú, das missões e do passe.
inline int secsToMidnight() {
    const std::time_t t = std::time(nullptr); const std::tm* lt = std::localtime(&t);
    return lt ? std::max(1, 86400 - (lt->tm_hour * 3600 + lt->tm_min * 60 + std::min(lt->tm_sec, 59))) : 86400;
}
// "5 d 3 h" ou, no último dia, "05:32:10".
inline string countdown(int secs, bool arabic = false) {
    secs = std::max(0, secs); char b[48];
    if (secs >= 86400) std::snprintf(b, sizeof b, arabic ? "%d ي %d س" : "%d d %d h", secs / 86400, secs % 86400 / 3600);
    else std::snprintf(b, sizeof b, "%02d:%02d:%02d", secs / 3600, secs % 3600 / 60, secs % 60);
    return b;
}

// ---------- Efeitos de partículas (objetos e temporadas) ----------
enum Fx { FX_NONE, FX_BUBBLES, FX_STARS, FX_FIREFLIES, FX_SNOW, FX_PETALS, FX_CONFETTI, FX_HEARTS, FX_AURORA, FX_BATS, FX_BALLOONS,
          FX_NOTES, FX_LEAVES, FX_RAIN, FX_PIXELS, FX_LIGHTNING, FX_FIREWORKS, FX_COUNT };

// ---------- Datas comemorativas: todos veem, conforme o calendário ----------
enum Season { S_NONE, S_NEW_YEAR, S_VALENTINE, S_WOMEN, S_CHILD, S_MOTHER, S_FATHER, S_FRIENDSHIP, S_HALLOWEEN, S_MEN, S_CHRISTMAS, S_COUNT };
struct SeasonInfo { Name name; Name greeting; Fx fx; uint32_t c1, c2; const char* key; };
inline const SeasonInfo& seasonInfo(int s) {
    static const SeasonInfo table[S_COUNT] = {
        {{{"", "", "", ""}}, {{"", "", "", ""}}, FX_NONE, 0xff0f3c, 0xff5a52, "none"},
        {{{"New Year", "Ano Novo", "Año Nuevo", "رأس السنة"}}, {{"Happy New Year!", "Feliz Ano Novo!", "¡Feliz Año Nuevo!", "سنة سعيدة!"}}, FX_CONFETTI, 0xffd23f, 0xfff4c2, "newyear"},
        {{{"Valentine's Day", "Dia dos Namorados", "San Valentín", "عيد الحب"}}, {{"Happy Valentine's Day!", "Feliz Dia dos Namorados!", "¡Feliz San Valentín!", "عيد حب سعيد!"}}, FX_HEARTS, 0xff3d7f, 0xff9ec4, "valentine"},
        {{{"Women's Day", "Dia da Mulher", "Día de la Mujer", "يوم المرأة"}}, {{"Happy Women's Day!", "Feliz Dia da Mulher!", "¡Feliz Día de la Mujer!", "يوم امرأة سعيد!"}}, FX_PETALS, 0xa855f7, 0xf0abfc, "women"},
        {{{"Children's Day", "Dia das Crianças", "Día del Niño", "يوم الطفل"}}, {{"Happy Children's Day!", "Feliz Dia das Crianças!", "¡Feliz Día del Niño!", "يوم طفل سعيد!"}}, FX_BALLOONS, 0x38bdf8, 0xfacc15, "children"},
        {{{"Mother's Day", "Dia das Mães", "Día de la Madre", "عيد الأم"}}, {{"Happy Mother's Day!", "Feliz Dia das Mães!", "¡Feliz Día de la Madre!", "عيد أم سعيد!"}}, FX_PETALS, 0xf472b6, 0xfbcfe8, "mother"},
        {{{"Father's Day", "Dia dos Pais", "Día del Padre", "عيد الأب"}}, {{"Happy Father's Day!", "Feliz Dia dos Pais!", "¡Feliz Día del Padre!", "عيد أب سعيد!"}}, FX_STARS, 0x3b82f6, 0x93c5fd, "father"},
        {{{"Love & Friendship", "Amor e Amizade", "Amor y Amistad", "الحب والصداقة"}}, {{"Happy Love & Friendship Day!", "Feliz Dia do Amor e da Amizade!", "¡Feliz Día del Amor y la Amistad!", "يوم حب وصداقة سعيد!"}}, FX_HEARTS, 0xfacc15, 0xff5a8a, "friendship"},
        {{{"Halloween", "Halloween", "Halloween", "الهالوين"}}, {{"Happy Halloween!", "Feliz Halloween!", "¡Feliz Halloween!", "هالوين سعيد!"}}, FX_BATS, 0xff7a00, 0x8b5cf6, "halloween"},
        {{{"Men's Day", "Dia do Homem", "Día del Hombre", "يوم الرجل"}}, {{"Happy Men's Day!", "Feliz Dia do Homem!", "¡Feliz Día del Hombre!", "يوم رجل سعيد!"}}, FX_STARS, 0x0ea5e9, 0x22d3ee, "men"},
        {{{"Christmas", "Natal", "Navidad", "عيد الميلاد"}}, {{"Merry Christmas!", "Feliz Natal!", "¡Feliz Navidad!", "عيد ميلاد مجيد!"}}, FX_SNOW, 0xe11d48, 0x22c55e, "christmas"},
    };
    return table[s >= 0 && s < S_COUNT ? s : 0];
}
inline int seasonOf(const Date& d) {
    if (const char* fake = std::getenv("XT_SEASON")) {
        for (int s = 1; s < S_COUNT; ++s) if (!std::strcmp(fake, seasonInfo(s).key)) return s;
    }
    if (!d.valid) return S_NONE;
    const int m = d.m, day = d.d, n = d.day;
    if ((m == 12 && day == 31) || (m == 1 && day <= 2)) return S_NEW_YEAR;
    if (m == 2 && day >= 12 && day <= 15) return S_VALENTINE;
    if (m == 3 && day >= 7 && day <= 9) return S_WOMEN;
    if (m == 4 && day >= 28) return S_CHILD;
    if (m == 5) { int sun = nthWeekday(d.y, 5, 6, 2); if (n >= sun - 3 && n <= sun) return S_MOTHER; }
    if (m == 6) { int sun = nthWeekday(d.y, 6, 6, 3); if (n >= sun - 3 && n <= sun) return S_FATHER; }
    if (m == 9) { int sat = nthWeekday(d.y, 9, 5, 3); if (n >= sat - 3 && n <= sat + 1) return S_FRIENDSHIP; }
    if ((m == 10 && day >= 25) || (m == 11 && day <= 2)) return S_HALLOWEEN;
    if (m == 11 && day >= 18 && day <= 20) return S_MEN;
    if (m == 12 && day <= 30) return S_CHRISTMAS;
    return S_NONE;
}

// ---------- Níveis e rangos ----------
inline constexpr int MAX_LEVEL = 99;
// EXP total para chegar ao nível L: cada nível pede 20 a mais que o anterior, começando em 60.
inline int xpAt(int level) { int l = std::clamp(level, 1, MAX_LEVEL) - 1; return 60 * l + 10 * l * (l - 1); }
inline int levelOf(int xp) { int l = 1; while (l < MAX_LEVEL && xp >= xpAt(l + 1)) ++l; return l; }

struct RankInfo { int level; Name name; uint32_t c1, c2; };
inline constexpr int RANK_COUNT = 12;
inline const RankInfo& rankInfo(int i) {
    static const RankInfo table[RANK_COUNT] = {
        {1,  {{"Rookie", "Novato", "Novato", "مبتدئ"}}, 0x9ca3af, 0xd4d4d8},
        {3,  {{"Apprentice", "Aprendiz", "Aprendiz", "متدرب"}}, 0xb45309, 0xf59e0b},
        {6,  {{"Viewer", "Espectador", "Espectador", "مشاهد"}}, 0x16a34a, 0x4ade80},
        {10, {{"Fan", "Fã", "Fan", "معجب"}}, 0x2563eb, 0x60a5fa},
        {15, {{"Cinephile", "Cinéfilo", "Cinéfilo", "عاشق السينما"}}, 0x7c3aed, 0xc084fc},
        {20, {{"Expert", "Especialista", "Experto", "خبير"}}, 0x0891b2, 0x22d3ee},
        {30, {{"Master", "Mestre", "Maestro", "أستاذ"}}, 0xb8860b, 0xffd700},
        {45, {{"Legend", "Lenda", "Leyenda", "أسطورة"}}, 0xdc2626, 0xff7a59},
        {60, {{"Ultra", "Ultra", "Ultra", "ألترا"}}, 0xff0f3c, 0xffd23f},
        // 8.1.4: o caminho continua depois do Ultra
        {75, {{"Mythic", "Mítico", "Mítico", "أسطوري خارق"}}, 0x0ea5e9, 0xa855f7},
        {90, {{"Immortal", "Imortal", "Inmortal", "خالد"}}, 0xf59e0b, 0xfff7d6},
        {99, {{"Supreme", "Supremo", "Supremo", "الأعلى"}}, 0xff0f3c, 0x22d3ee},
    };
    return table[std::clamp(i, 0, RANK_COUNT - 1)];
}
inline int rankOf(int level) { int r = 0; while (r + 1 < RANK_COUNT && level >= rankInfo(r + 1).level) ++r; return r; }

// ---------- Objetos: cor do app, efeito do início, moldura do emblema, título e barra do vídeo ----------
// level 0 = objeto de data comemorativa: libera ao receber o presente de qualquer data (gift).
// LV_CHEST = só sai no cofre diário; LV_PASS = prêmio final do passe do mês (some quando o mês acaba).
inline constexpr int LV_CHEST = -1, LV_PASS = -2;
inline constexpr int ACCENT_RAINBOW = 17;  // muda de cor sem parar (main recalcula A1/A2 a cada quadro)
struct AccentInfo { int level; Name name; uint32_t c1, c2; };
inline constexpr int ACCENT_COUNT = 31;
inline const AccentInfo& accentInfo(int i) {
    static const AccentInfo table[ACCENT_COUNT] = {
        {1,  {{"Replay red", "Vermelho Replay", "Rojo Replay", "أحمر Replay"}}, 0xff0f3c, 0xff5a52},
        {2,  {{"Ocean blue", "Azul oceano", "Azul océano", "أزرق المحيط"}}, 0x2563eb, 0x38bdf8},
        {4,  {{"Mint green", "Verde menta", "Verde menta", "أخضر النعناع"}}, 0x16a34a, 0x4ade80},
        {6,  {{"Violet", "Violeta", "Violeta", "بنفسجي"}}, 0x7c3aed, 0xc084fc},
        {8,  {{"Orange", "Laranja", "Naranja", "برتقالي"}}, 0xea580c, 0xfbbf24},
        {11, {{"Pink", "Rosa", "Rosa", "وردي"}}, 0xdb2777, 0xf472b6},
        {14, {{"Cyan", "Ciano", "Cian", "سماوي"}}, 0x0891b2, 0x22d3ee},
        {18, {{"Gold", "Dourado", "Dorado", "ذهبي"}}, 0xb8860b, 0xffd700},
        {22, {{"Xbox green", "Verde Xbox", "Verde Xbox", "أخضر Xbox"}}, 0x107c10, 0x9bf00b},
        {27, {{"Sunset", "Pôr do sol", "Atardecer", "غروب"}}, 0xf43f5e, 0xf59e0b},
        {33, {{"Midnight", "Meia-noite", "Medianoche", "منتصف الليل"}}, 0x4338ca, 0xec4899},
        {45, {{"Legend", "Lenda", "Leyenda", "أسطورة"}}, 0xff0f3c, 0xffd700},
        {13, {{"Turquoise", "Turquesa", "Turquesa", "فيروزي"}}, 0x0d9488, 0x5eead4},
        {38, {{"Neon", "Neon", "Neón", "نيون"}}, 0x22d3ee, 0xa855f7},
        {42, {{"Ice", "Gelo", "Hielo", "جليد"}}, 0x0284c7, 0xbae6fd},
        {50, {{"Lava", "Lava", "Lava", "حمم"}}, 0xb91c1c, 0xf97316},
        {55, {{"Galaxy", "Galáxia", "Galaxia", "مجرة"}}, 0x6d28d9, 0xec4899},
        {70, {{"Rainbow", "Arco-íris", "Arcoíris", "قوس قزح"}}, 0xff0f3c, 0x22d3ee},
        {LV_CHEST, {{"Cherry", "Cereja", "Cereza", "كرز"}}, 0xbe123c, 0xfda4af},
        {LV_CHEST, {{"Emerald", "Esmeralda", "Esmeralda", "زمرد"}}, 0x047857, 0x34d399},
        {LV_CHEST, {{"Northern lights", "Aurora boreal", "Aurora boreal", "الشفق القطبي"}}, 0x0d9488, 0xa855f7},
        // 8.1.4: níveis 52-97
        {52, {{"Ruby", "Rubi", "Rubí", "ياقوتي"}}, 0x9f1239, 0xfb7185},
        {57, {{"Coral", "Coral", "Coral", "مرجاني"}}, 0xf43f5e, 0xfdba74},
        {63, {{"Sapphire", "Safira", "Zafiro", "زفيري"}}, 0x1e40af, 0x60a5fa},
        {67, {{"Amber", "Âmbar", "Ámbar", "كهرماني"}}, 0xd97706, 0xfde68a},
        {72, {{"Lavender", "Lavanda", "Lavanda", "خزامى"}}, 0x7c3aed, 0xddd6fe},
        {77, {{"Jade", "Jade", "Jade", "يشم"}}, 0x047857, 0x6ee7b7},
        {82, {{"Copper", "Cobre", "Cobre", "نحاسي"}}, 0x9a3412, 0xfb923c},
        {87, {{"Obsidian", "Obsidiana", "Obsidiana", "سبج"}}, 0x3f3f46, 0xa78bfa},
        {92, {{"Plasma", "Plasma", "Plasma", "بلازما"}}, 0xd946ef, 0x22d3ee},
        {97, {{"Cosmic", "Cósmico", "Cósmico", "كوني"}}, 0x4338ca, 0xf0abfc},
    };
    return table[std::clamp(i, 0, ACCENT_COUNT - 1)];
}
struct EffectInfo { int level; Name name; Fx fx; uint32_t c1 = 0, c2 = 0; };  // c1 = 0: usa a cor do app
inline constexpr int EFFECT_COUNT = 21;
inline const EffectInfo& effectInfo(int i) {
    static const EffectInfo table[EFFECT_COUNT] = {
        {1,  {{"None", "Nenhum", "Ninguno", "بدون"}}, FX_NONE},
        {3,  {{"Bubbles", "Bolhas", "Burbujas", "فقاعات"}}, FX_BUBBLES},
        {5,  {{"Stars", "Estrelas", "Estrellas", "نجوم"}}, FX_STARS},
        {9,  {{"Fireflies", "Vaga-lumes", "Luciérnagas", "يراعات"}}, FX_FIREFLIES},
        {12, {{"Snow", "Neve", "Nieve", "ثلج"}}, FX_SNOW},
        {16, {{"Petals", "Pétalas", "Pétalos", "بتلات"}}, FX_PETALS},
        {20, {{"Confetti", "Confete", "Confeti", "قصاصات"}}, FX_CONFETTI},
        {25, {{"Hearts", "Corações", "Corazones", "قلوب"}}, FX_HEARTS},
        {35, {{"Aurora", "Aurora", "Aurora", "شفق"}}, FX_AURORA},
        {18, {{"Music notes", "Notas musicais", "Notas musicales", "نوتات موسيقية"}}, FX_NOTES},
        {23, {{"Autumn leaves", "Folhas de outono", "Hojas de otoño", "أوراق الخريف"}}, FX_LEAVES},
        {28, {{"Rain", "Chuva", "Lluvia", "مطر"}}, FX_RAIN},
        {32, {{"Pixels", "Pixels", "Píxeles", "بكسلات"}}, FX_PIXELS},
        {40, {{"Lightning", "Raios", "Rayos", "برق"}}, FX_LIGHTNING},
        {50, {{"Fireworks", "Fogos de artifício", "Fuegos artificiales", "ألعاب نارية"}}, FX_FIREWORKS},
        // 8.1.4: os mesmos movimentos com cores próprias
        {54, {{"Golden bubbles", "Bolhas douradas", "Burbujas doradas", "فقاعات ذهبية"}}, FX_BUBBLES, 0xf59e0b, 0xfde68a},
        {62, {{"Sakura", "Sakura", "Sakura", "ساكورا"}}, FX_PETALS, 0xf9a8d4, 0xfce7f3},
        {69, {{"Neon stars", "Estrelas neon", "Estrellas de neón", "نجوم نيون"}}, FX_STARS, 0x22d3ee, 0xf472b6},
        {76, {{"Neon notes", "Notas neon", "Notas de neón", "نوتات نيون"}}, FX_NOTES, 0xff2d95, 0x22d3ee},
        {84, {{"Golden confetti", "Confete dourado", "Confeti dorado", "قصاصات ذهبية"}}, FX_CONFETTI, 0xb8860b, 0xffd700},
        {93, {{"Hearts of fire", "Corações de fogo", "Corazones de fuego", "قلوب نارية"}}, FX_HEARTS, 0xdc2626, 0xf97316},
    };
    return table[std::clamp(i, 0, EFFECT_COUNT - 1)];
}
// Moldura do emblema (perfil, cabeçalho e ranking). style: 0 liso, 1 chamas, 2 neon, 3 diamante, 4 coroa, 5 arco-íris.
struct FrameInfo { int level; Name name; uint32_t c1, c2; int style; int season; };
inline constexpr int FRAME_COUNT = 31, FRAME_MONTH0 = 12, FRAME_TREASURE = 24;  // servidor: 0-31
inline const FrameInfo& frameInfo(int i) {
    static const FrameInfo table[FRAME_COUNT] = {
        {1,  {{"Basic", "Básica", "Básico", "أساسي"}}, 0x52525b, 0x71717a, 0, 0},
        {8,  {{"Bronze", "Bronze", "Bronce", "برونزي"}}, 0x92400e, 0xd97706, 0, 0},
        {15, {{"Silver", "Prata", "Plata", "فضي"}}, 0x9ca3af, 0xf4f4f5, 0, 0},
        {20, {{"Gold", "Ouro", "Oro", "ذهبي"}}, 0xb8860b, 0xffd700, 0, 0},
        {30, {{"Flames", "Chamas", "Llamas", "لهب"}}, 0xef4444, 0xfde047, 1, 0},
        {40, {{"Neon", "Neon", "Neón", "نيون"}}, 0x22d3ee, 0xa855f7, 2, 0},
        {50, {{"Diamond", "Diamante", "Diamante", "ماسي"}}, 0x7dd3fc, 0xf0f9ff, 3, 0},
        {60, {{"Crown", "Coroa", "Corona", "تاج"}}, 0xd97706, 0xffd700, 4, 0},
        {99, {{"Ultra", "Ultra", "Ultra", "ألترا"}}, 0xff0f3c, 0xffd23f, 5, 0},
        {0,  {{"Halloween", "Halloween", "Halloween", "الهالوين"}}, 0xff7a00, 0x8b5cf6, 0, S_HALLOWEEN},
        {0,  {{"Christmas", "Natal", "Navidad", "عيد الميلاد"}}, 0xe11d48, 0x22c55e, 0, S_CHRISTMAS},
        {0,  {{"Valentine", "Namorados", "San Valentín", "عيد الحب"}}, 0xff3d7f, 0xff9ec4, 0, S_VALENTINE},
        // Passe do mês: um por mês (índice 12 + mês - 1)
        {LV_PASS, {{"January frost", "Gelo de janeiro", "Escarcha de enero", "صقيع يناير"}}, 0x0284c7, 0xe0f2fe, 3, 0},
        {LV_PASS, {{"February rose", "Rosa de fevereiro", "Rosa de febrero", "وردة فبراير"}}, 0xbe185d, 0xfda4af, 2, 0},
        {LV_PASS, {{"March clover", "Trevo de março", "Trébol de marzo", "برسيم مارس"}}, 0x15803d, 0x86efac, 0, 0},
        {LV_PASS, {{"April blossom", "Flor de abril", "Flor de abril", "زهرة أبريل"}}, 0xdb2777, 0xfbcfe8, 2, 0},
        {LV_PASS, {{"May meadow", "Campo de maio", "Pradera de mayo", "مرج مايو"}}, 0x65a30d, 0xfde047, 0, 0},
        {LV_PASS, {{"June sun", "Sol de junho", "Sol de junio", "شمس يونيو"}}, 0xf59e0b, 0xfef08a, 1, 0},
        {LV_PASS, {{"July wave", "Onda de julho", "Ola de julio", "موجة يوليو"}}, 0x0369a1, 0x67e8f9, 2, 0},
        {LV_PASS, {{"August blaze", "Fogo de agosto", "Fuego de agosto", "لهيب أغسطس"}}, 0xdc2626, 0xfb923c, 1, 0},
        {LV_PASS, {{"September harvest", "Colheita de setembro", "Cosecha de septiembre", "حصاد سبتمبر"}}, 0xb45309, 0xfcd34d, 3, 0},
        {LV_PASS, {{"October phantom", "Fantasma de outubro", "Fantasma de octubre", "شبح أكتوبر"}}, 0x6d28d9, 0xf97316, 2, 0},
        {LV_PASS, {{"November ember", "Brasa de novembro", "Brasa de noviembre", "جمرة نوفمبر"}}, 0x9a3412, 0xfdba74, 1, 0},
        {LV_PASS, {{"December aurora", "Aurora de dezembro", "Aurora de diciembre", "شفق ديسمبر"}}, 0x0f766e, 0xa78bfa, 3, 0},
        {LV_CHEST, {{"Treasure", "Tesouro", "Tesoro", "كنز"}}, 0x047857, 0xfbbf24, 4, 0},
        // 8.1.4: níveis 58-96
        {58, {{"Ruby", "Rubi", "Rubí", "ياقوتي"}}, 0x9f1239, 0xfda4af, 3, 0},
        {66, {{"Emerald", "Esmeralda", "Esmeralda", "زمردي"}}, 0x047857, 0x6ee7b7, 3, 0},
        {74, {{"Sapphire", "Safira", "Zafiro", "زفيري"}}, 0x1e40af, 0x93c5fd, 3, 0},
        {81, {{"Plasma", "Plasma", "Plasma", "بلازما"}}, 0xd946ef, 0x22d3ee, 2, 0},
        {89, {{"Cosmic", "Cósmica", "Cósmico", "كوني"}}, 0x4338ca, 0xf0abfc, 5, 0},
        {96, {{"Immortal", "Imortal", "Inmortal", "خالد"}}, 0xf59e0b, 0xfff7d6, 4, 0},
    };
    return table[std::clamp(i, 0, FRAME_COUNT - 1)];
}
// Título que aparece embaixo do nome no ranking e no perfil.
struct TitleInfo { int level; Name name; uint32_t color; };
inline constexpr int TITLE_COUNT = 26;  // servidor: 0-31
inline const TitleInfo& titleInfo(int i) {
    static const TitleInfo table[TITLE_COUNT] = {
        {1,  {{"Rookie", "Novato", "Novato", "مبتدئ"}}, 0xa1a1aa},
        {5,  {{"Early bird", "Madrugador", "Madrugador", "مبكر"}}, 0x38bdf8},
        {7,  {{"Night owl", "Coruja", "Noctámbulo", "سهران"}}, 0x818cf8},
        {10, {{"Music lover", "Melômano", "Melómano", "عاشق الموسيقى"}}, 0xc084fc},
        {15, {{"Cinephile", "Cinéfilo", "Cinéfilo", "عاشق السينما"}}, 0xfb7185},
        {20, {{"Marathoner", "Maratonista", "Maratonista", "عداء ماراثون"}}, 0xfbbf24},
        {25, {{"Collector", "Colecionador", "Coleccionista", "جامع"}}, 0x34d399},
        {30, {{"Iron streak", "Sequência de ferro", "Racha de hierro", "سلسلة حديدية"}}, 0xfb923c},
        {35, {{"Explorer", "Explorador", "Explorador", "مستكشف"}}, 0x2dd4bf},
        {45, {{"Legend", "Lenda", "Leyenda", "أسطورة"}}, 0xffd700},
        {0,  {{"Holiday fan", "Fã das datas", "Fan de temporada", "محب المناسبات"}}, 0xf472b6},
        {60, {{"Ultra", "Ultra", "Ultra", "ألترا"}}, 0xff5a52},
        {LV_CHEST, {{"Lucky", "Sortudo", "Afortunado", "محظوظ"}}, 0x4ade80},
        {LV_CHEST, {{"Treasure hunter", "Caçador de tesouros", "Cazatesoros", "صائد الكنوز"}}, 0xfbbf24},
        // 8.1.4: níveis 51-98
        {51, {{"Unstoppable", "Imparável", "Imparable", "لا يُوقف"}}, 0xf97316},
        {53, {{"Veteran", "Veterano", "Veterano", "محارب قديم"}}, 0x94a3b8},
        {56, {{"DJ", "DJ", "DJ", "دي جي"}}, 0xe879f9},
        {59, {{"Karaoke king", "Rei do karaokê", "Rey del karaoke", "ملك الكاريوكي"}}, 0xff5aa0},
        {61, {{"Tireless", "Incansável", "Incansable", "لا يتعب"}}, 0x4ade80},
        {64, {{"Critic", "Crítico", "Crítico", "ناقد"}}, 0xfacc15},
        {68, {{"Globetrotter", "Viajante", "Trotamundos", "رحالة"}}, 0x38bdf8},
        {71, {{"Living legend", "Lenda viva", "Leyenda viva", "أسطورة حية"}}, 0xffd700},
        {79, {{"Sage", "Sábio", "Sabio", "حكيم"}}, 0xa78bfa},
        {86, {{"Master collector", "Colecionador total", "Coleccionista total", "جامع محترف"}}, 0x34d399},
        {91, {{"Immortal", "Imortal", "Inmortal", "خالد"}}, 0xfde68a},
        {98, {{"Myth", "Mito", "Mito", "أسطورة خالدة"}}, 0x22d3ee},
    };
    return table[std::clamp(i, 0, TITLE_COUNT - 1)];
}
// Barra do vídeo (preenchimento da linha do tempo nos estilos Clássico, Vidro e Mínimo).
struct BarInfo { int level; Name name; uint32_t c1, c2, c3; };
inline constexpr int BAR_COUNT = 16, BAR_RAINBOW = 2;
inline const BarInfo& barInfo(int i) {
    static const BarInfo table[BAR_COUNT] = {
        {1,  {{"Classic", "Clássica", "Clásica", "كلاسيكي"}}, 0xff0033, 0xff0033, 0xff0033},
        {9,  {{"Ocean", "Oceano", "Océano", "محيط"}}, 0x06b6d4, 0x3b82f6, 0x3b82f6},
        {17, {{"Rainbow", "Arco-íris", "Arcoíris", "قوس قزح"}}, 0xef4444, 0x84cc16, 0x8b5cf6},
        {26, {{"Fire", "Fogo", "Fuego", "نار"}}, 0xb91c1c, 0xf97316, 0xfde047},
        {36, {{"Galaxy", "Galáxia", "Galaxia", "مجرة"}}, 0x4c1d95, 0x7c3aed, 0xec4899},
        {48, {{"Gold", "Ouro", "Oro", "ذهبي"}}, 0xb45309, 0xfbbf24, 0xfde68a},
        {LV_CHEST, {{"Neon", "Neon", "Neón", "نيون"}}, 0x22d3ee, 0xa855f7, 0xf472b6},
        {LV_CHEST, {{"Mint", "Menta", "Menta", "نعناع"}}, 0x059669, 0x34d399, 0xa7f3d0},
        // 8.1.4: níveis 55-99
        {55, {{"Aurora", "Aurora", "Aurora", "شفق"}}, 0x22c55e, 0x2dd4bf, 0xa855f7},
        {60, {{"Golden rainbow", "Arco-íris dourado", "Arcoíris dorado", "قوس قزح ذهبي"}}, 0xf59e0b, 0xfde047, 0xf472b6},
        {73, {{"Ice", "Gelo", "Hielo", "جليد"}}, 0x0284c7, 0x7dd3fc, 0xf0f9ff},
        {78, {{"Lava", "Lava", "Lava", "حمم"}}, 0x7f1d1d, 0xdc2626, 0xf97316},
        {83, {{"Pink neon", "Neon rosa", "Neón rosa", "نيون وردي"}}, 0xdb2777, 0xff5aa0, 0xfbcfe8},
        {88, {{"Sunset", "Pôr do sol", "Atardecer", "غروب"}}, 0xf43f5e, 0xf97316, 0xfbbf24},
        {94, {{"Plasma", "Plasma", "Plasma", "بلازما"}}, 0x7c3aed, 0xd946ef, 0x22d3ee},
        {99, {{"Ultra", "Ultra", "Ultra", "ألترا"}}, 0xff0f3c, 0xffd23f, 0x22d3ee},
    };
    return table[std::clamp(i, 0, BAR_COUNT - 1)];
}
// Salvapantallas (screensaver.hpp): o estilo do quadro que aparece depois de alguns minutos sem tocar no controle.
struct SaverInfo { int level; Name name; uint32_t c1, c2; int base = -1, hue = 0; };  // base: estilo desenhado (-1 = o próprio)
inline constexpr int SAVER_COUNT = 14, SAVER_STYLES = 8;
inline const SaverInfo& saverInfo(int i) {
    static const SaverInfo table[SAVER_COUNT] = {
        {1,  {{"Ambient", "Ambiente", "Ambiente", "أجواء"}}, 0xff0f3c, 0xff5a52},
        {1,  {{"Clock", "Relógio", "Reloj", "ساعة"}}, 0x52525b, 0xe4e4e7},
        {5,  {{"Starry night", "Noite estrelada", "Noche estrellada", "ليلة مرصعة بالنجوم"}}, 0x1e3a8a, 0xe0e7ff},
        {12, {{"Aurora", "Aurora", "Aurora", "شفق"}}, 0x22c55e, 0xa855f7},
        {20, {{"Retro", "Retrô", "Retro", "ريترو"}}, 0xff2d95, 0x22d3ee},
        {30, {{"Galaxy", "Galáxia", "Galaxia", "مجرة"}}, 0x7c3aed, 0xf472b6},
        {40, {{"Fireworks", "Fogos de artifício", "Fuegos artificiales", "ألعاب نارية"}}, 0xf59e0b, 0xef4444},
        {60, {{"Ultra cosmos", "Cosmos Ultra", "Cosmos Ultra", "كون ألترا"}}, 0x7c3aed, 0xf472b6},
        // 8.1.4: os mesmos quadros com outras cores
        {65, {{"Red aurora", "Aurora vermelha", "Aurora roja", "شفق أحمر"}}, 0xef4444, 0xf472b6, 3, 200},
        {70, {{"Ocean retro", "Retrô oceano", "Retro océano", "ريترو المحيط"}}, 0x14b8a6, 0x6366f1, 4, 200},
        {80, {{"Blue galaxy", "Galáxia azul", "Galaxia azul", "مجرة زرقاء"}}, 0x2563eb, 0x67e8f9, 5, 310},
        {85, {{"Emerald night", "Noite esmeralda", "Noche esmeralda", "ليلة زمردية"}}, 0x065f46, 0xa7f3d0, 2, 260},
        {90, {{"Emerald fireworks", "Fogos esmeralda", "Fuegos esmeralda", "ألعاب نارية زمردية"}}, 0x10b981, 0x22d3ee, 6, 120},
        {95, {{"Ruby cosmos", "Cosmos rubi", "Cosmos rubí", "كون ياقوتي"}}, 0xe11d48, 0xfb923c, 7, 80},
    };
    return table[std::clamp(i, 0, SAVER_COUNT - 1)];
}
inline int saverBase(int i) { const int b = saverInfo(i).base; return b < 0 ? std::clamp(i, 0, SAVER_STYLES - 1) : b; }
enum Cat { CAT_ACCENT, CAT_EFFECT, CAT_FRAME, CAT_TITLE, CAT_BAR, CAT_SAVER, CAT_COUNT };
inline int catCount(int c) { const int n[CAT_COUNT] = {ACCENT_COUNT, EFFECT_COUNT, FRAME_COUNT, TITLE_COUNT, BAR_COUNT, SAVER_COUNT}; return n[std::clamp(c, 0, CAT_COUNT - 1)]; }
inline int itemLevel(int c, int i) {
    switch (c) {
    case CAT_ACCENT: return accentInfo(i).level;
    case CAT_EFFECT: return effectInfo(i).level;
    case CAT_FRAME: return frameInfo(i).level;
    case CAT_TITLE: return titleInfo(i).level;
    case CAT_SAVER: return saverInfo(i).level;
    default: return barInfo(i).level;
    }
}
// Raridade: pelo nível (comum < 15, raro < 35, épico < 60, lendário), datas comemorativas épicas,
// cofre épico (o marco Tesouro é lendário) e o prêmio do passe lendário.
enum Rarity { RAR_COMMON, RAR_RARE, RAR_EPIC, RAR_LEGEND, RAR_COUNT };
struct RarityInfo { Name name; uint32_t color; };
inline const RarityInfo& rarityInfo(int r) {
    static const RarityInfo t[RAR_COUNT] = {
        {{{"Common", "Comum", "Común", "عادي"}}, 0xa1a1aa},
        {{{"Rare", "Raro", "Raro", "نادر"}}, 0x38bdf8},
        {{{"Epic", "Épico", "Épico", "ملحمي"}}, 0xc084fc},
        {{{"Legendary", "Lendário", "Legendario", "أسطوري"}}, 0xffd23f},
    };
    return t[std::clamp(r, 0, RAR_COUNT - 1)];
}
inline int itemRarity(int c, int i) {
    const int lv = itemLevel(c, i);
    if (lv == LV_PASS) return RAR_LEGEND;
    if (lv == LV_CHEST) return c == CAT_FRAME ? RAR_LEGEND : RAR_EPIC;
    if (lv == 0) return RAR_EPIC;
    return lv >= 60 ? RAR_LEGEND : lv >= 35 ? RAR_EPIC : lv >= 15 ? RAR_RARE : RAR_COMMON;
}
inline int monthFrame(int month) { return FRAME_MONTH0 + std::clamp(month, 1, 12) - 1; }

// Ligas semanais (servidor): o primeiro quarto do grupo sobe e o último quarto desce toda segunda-feira.
struct LeagueInfo { Name name; uint32_t c1, c2; };
inline constexpr int LEAGUE_COUNT = 5;
inline const LeagueInfo& leagueInfo(int i) {
    static const LeagueInfo t[LEAGUE_COUNT] = {
        {{{"Bronze", "Bronze", "Bronce", "برونزي"}}, 0x92400e, 0xd97706},
        {{{"Silver", "Prata", "Plata", "فضي"}}, 0x71717a, 0xe4e4e7},
        {{{"Gold", "Ouro", "Oro", "ذهبي"}}, 0xb8860b, 0xffd700},
        {{{"Diamond", "Diamante", "Diamante", "ماسي"}}, 0x0ea5e9, 0xbae6fd},
        {{{"Ultra", "Ultra", "Ultra", "ألترا"}}, 0xff0f3c, 0xffd23f},
    };
    return t[std::clamp(i, 0, LEAGUE_COUNT - 1)];
}

inline const char* itemName(int c, int i, i18n::Lang l) {
    switch (c) {
    case CAT_ACCENT: return accentInfo(i).name.get(l);
    case CAT_EFFECT: return effectInfo(i).name.get(l);
    case CAT_FRAME: return frameInfo(i).name.get(l);
    case CAT_TITLE: return titleInfo(i).name.get(l);
    case CAT_SAVER: return saverInfo(i).name.get(l);
    default: return barInfo(i).name.get(l);
    }
}

// Nome da conta para o ranking: letras (de qualquer idioma), números, espaço e . ' - _; sem emojis nem símbolos.
// Até 24 letras; com menos de 3 volta vazio (o app usa o apelido).
inline string cleanName(const string& in) {
    string out; bool space = false; int count = 0;
    for (size_t i = 0; i < in.size() && count < 24;) {
        const unsigned char c = (unsigned char)in[i];
        const int n = c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : (c >> 3) == 30 ? 4 : 1;
        if (i + n > in.size()) break;
        bool keep;
        if (n == 1) keep = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '.' || c == '\'' || c == '-' || c == '_';
        else keep = n <= 3 && !(n == 2 && c == 0xc2) && !(n == 3 && c == 0xe2);  // fora: U+0080-00BF e U+2000-2FFF (símbolos)
        if (keep) { if (space && !out.empty()) out += ' '; space = false; out.append(in, i, (size_t)n); ++count; }
        else space = true;
        i += (size_t)n;
    }
    return count >= 3 ? out : string();
}
// Arquivo do progresso de cada conta: progress-<hash do nome>.txt.
inline string accountFile(const string& account) {
    uint32_t h = 2166136261u;
    for (unsigned char c : account) { h ^= c; h *= 16777619u; }
    char buf[32]; std::snprintf(buf, sizeof(buf), "progress-%08x.txt", h);
    return buf;
}

// ---------- Guia de boas-vindas ----------
enum Step { STEP_OPEN_SETTINGS, STEP_CHANGE_SETTING, STEP_OPEN_PROGRESS, STEP_SEARCH, STEP_WATCH, STEP_COUNT };
enum Reason { R_DAILY, R_STREAK, R_WATCH, R_VIDEO, R_GOAL, R_WELCOME, R_GUIDE, R_GUIDE_DONE, R_GIFT, R_INVITE, R_MISSION, R_ACHIEVE, R_UPDATE,
              R_CHEST, R_PASS, R_DAYVIDEO, R_GUEST, R_HEARTS, R_SHIELD, R_LOST, R_NOTE, R_SETTINGS, R_MUSIC, R_FIRST,
              R_COMBO, R_HAPPY, R_RISK, R_SAVED, R_SPIN };  // R_SHIELD/R_LOST/R_NOTE/R_COMBO/R_HAPPY/R_RISK/R_SAVED: avisos sem EXP

// ---------- Cofre diário, protetor de racha e passe do mês ----------
// Cofre: um por dia; o calendário vai do dia 1 ao 7 (o 7 é o cofre grande) e volta ao 1 se pular um dia.
// Protetor: se faltar um dia, gasta um e a racha continua. Leva até 2; saem no cofre, no passe e nas 3 missões da semana.
// Passe: a cada PASS_STEP EXP ganha no mês sobe um degrau; o 30 dá o marco do mês, que não volta.
inline constexpr int CHEST_DAYS = 7, MAX_SHIELDS = 2, PASS_TIERS = 30, PASS_STEP = 80, PASS_XP = 10;
enum PassReward { PR_XP, PR_CHEST, PR_SHIELD, PR_FRAME };
inline int passReward(int tier) { return tier >= PASS_TIERS ? PR_FRAME : tier % 10 == 0 ? PR_SHIELD : tier % 5 == 0 ? PR_CHEST : PR_XP; }
struct ChestResult { int rarity = 0, xp = 0, cat = -1, idx = -1, run = 0; bool shield = false, big = false, ok = false; };
inline constexpr int UPDATE_XP = 100;  // uma vez por versão nova instalada

// ---------- Missões semanais ----------
// Três por semana, sorteadas pela semana e pelo uid (cada console tem as suas); fácil, média e difícil.
// Completar as três dá um bônus. Renovam toda segunda-feira.
enum MissionKind { M_MINUTES, M_VIDEOS, M_DAYS, M_GOALS, M_XP, M_KIND_COUNT };
inline constexpr int MISSION_COUNT = 3, MISSION_BONUS = 50;
inline constexpr int MISSION_XP[MISSION_COUNT] = {40, 60, 80};
inline int missionTarget(int kind, int tier) {
    static const int t[M_KIND_COUNT][MISSION_COUNT] = {{45, 90, 180}, {4, 8, 15}, {3, 4, 5}, {2, 3, 5}, {150, 300, 500}};
    return t[std::clamp(kind, 0, M_KIND_COUNT - 1)][std::clamp(tier, 0, MISSION_COUNT - 1)];
}
struct Mission { int kind = 0, target = 0, xp = 0; };

// ---------- Conquistas ----------
// Uma vez só cada; o tipo diz o que conta e o alvo, quanto.
enum AchKind { A_VIDEOS, A_MINUTES, A_STREAK, A_LEVEL, A_GOALS, A_FRIENDS, A_WEEKS, A_MISSIONS, A_EQUIP, A_GIFT, A_REFERRED, A_COLLECT,  // A_COLLECT: target = categoria
               A_HEARTS, A_COLLECT_ALL, A_CHEST, A_PASS, A_LINKED, A_UPDATED,  // 5.7.1
               A_SONGS, A_MUSIC_MIN, A_ARTISTS, A_KARAOKE, A_PARTY, A_MUSIC_CHAL,  // 5.7.7: música
               A_DUELS };  // 7.2.0: duelos ganados contra amigos
// tier: degrau na série do mesmo tipo (0 bronze, 1 prata, 2 ouro, 3 diamante, 4 ultra; -1 = sozinha). A cor segue o degrau.
struct AchInfo { int kind, target, xp; uint32_t color; Name name; int tier = -1; };
// As 27 primeiras são as de antes da 5.7.1 (campo "ach"); as novas vão em "ach2" (bit = índice - ACH_OLD).
inline constexpr int ACH_COUNT = 58, ACH_OLD = 27;
inline constexpr uint64_t ACH_LOW = (uint64_t(1) << ACH_OLD) - 1;
inline constexpr uint32_t ACH_T0 = 0xcd7f32, ACH_T1 = 0xcbd5e1, ACH_T2 = 0xffd23f, ACH_T3 = 0x67e8f9, ACH_T4 = 0xff1744;
inline const AchInfo& achInfo(int i) {
    static const AchInfo table[ACH_COUNT] = {
        {A_VIDEOS, 1, 25, ACH_T0, {{"First video", "Primeiro vídeo", "Primer vídeo", "أول فيديو"}}, 0},
        {A_VIDEOS, 10, 25, ACH_T1, {{"Getting hooked", "Pegando o gosto", "Enganchado", "بداية الشغف"}}, 1},
        {A_VIDEOS, 100, 50, ACH_T2, {{"Binge watcher", "Maratonista de vídeos", "Maratón de vídeos", "مشاهد نهم"}}, 2},
        {A_VIDEOS, 500, 100, ACH_T3, {{"Video legend", "Lenda dos vídeos", "Leyenda del vídeo", "أسطورة الفيديو"}}, 3},
        {A_MINUTES, 60, 25, ACH_T0, {{"First hour", "Primeira hora", "Primera hora", "الساعة الأولى"}}, 0},
        {A_MINUTES, 600, 50, ACH_T1, {{"Ten hours", "Dez horas", "Diez horas", "عشر ساعات"}}, 1},
        {A_MINUTES, 3000, 100, ACH_T3, {{"Fifty hours", "Cinquenta horas", "Cincuenta horas", "خمسون ساعة"}}, 3},
        {A_STREAK, 3, 25, ACH_T0, {{"On a roll", "Embalado", "En racha", "على الطريق"}}, 0},
        {A_STREAK, 7, 50, ACH_T1, {{"Full week", "Semana completa", "Semana completa", "أسبوع كامل"}}, 1},
        {A_STREAK, 30, 100, ACH_T3, {{"Unstoppable", "Imparável", "Imparable", "لا يمكن إيقافه"}}, 3},
        {A_LEVEL, 10, 25, ACH_T0, {{"Level 10", "Nível 10", "Nivel 10", "المستوى 10"}}, 0},
        {A_LEVEL, 25, 50, ACH_T1, {{"Level 25", "Nível 25", "Nivel 25", "المستوى 25"}}, 1},
        {A_LEVEL, 50, 100, ACH_T3, {{"Level 50", "Nível 50", "Nivel 50", "المستوى 50"}}, 3},
        {A_GOALS, 7, 50, ACH_T0, {{"Goal getter", "Cumpridor de metas", "Cumplidor", "محقق الأهداف"}}, 0},
        {A_FRIENDS, 1, 50, ACH_T0, {{"Friendly", "Amigável", "Amistoso", "ودود"}}, 0},
        {A_FRIENDS, 5, 100, ACH_T2, {{"Squad leader", "Líder da turma", "Líder del grupo", "قائد الفريق"}}, 2},
        {A_REFERRED, 1, 25, 0xfde047, {{"Welcome, friend", "Bem-vindo, amigo", "Bienvenido, amigo", "أهلًا يا صديق"}}},
        {A_WEEKS, 1, 50, ACH_T0, {{"Perfect week", "Semana perfeita", "Semana perfecta", "أسبوع مثالي"}}, 0},
        {A_MISSIONS, 10, 100, ACH_T1, {{"Mission expert", "Especialista em missões", "Experto en misiones", "خبير المهام"}}, 1},
        {A_EQUIP, 1, 25, 0xf472b6, {{"New look", "Visual novo", "Nuevo look", "مظهر جديد"}}},
        {A_GIFT, 1, 25, 0xec4899, {{"Party time", "Hora da festa", "Hora de fiesta", "وقت الاحتفال"}}},
        {A_COLLECT, CAT_ACCENT, 150, 0xf43f5e, {{"Color collector", "Colecionador de cores", "Coleccionista de colores", "جامع الألوان"}}},
        {A_COLLECT, CAT_EFFECT, 150, 0x22d3ee, {{"Effect collector", "Colecionador de efeitos", "Coleccionista de efectos", "جامع المؤثرات"}}},
        {A_COLLECT, CAT_FRAME, 300, 0xffd23f, {{"Frame collector", "Colecionador de molduras", "Coleccionista de marcos", "جامع الإطارات"}}},
        {A_COLLECT, CAT_TITLE, 150, 0x34d399, {{"Title collector", "Colecionador de títulos", "Coleccionista de títulos", "جامع الألقاب"}}},
        {A_COLLECT, CAT_BAR, 150, 0xa855f7, {{"Bar collector", "Colecionador de barras", "Coleccionista de barras", "جامع الأشرطة"}}},
        {A_COLLECT, CAT_SAVER, 150, 0x818cf8, {{"Screensaver collector", "Colecionador de proteções", "Coleccionista de salvapantallas", "جامع شاشات التوقف"}}},
        // 5.7.1
        {A_VIDEOS, 1000, 200, ACH_T4, {{"A thousand videos", "Mil vídeos", "Mil vídeos", "ألف فيديو"}}, 4},
        {A_MINUTES, 6000, 200, ACH_T4, {{"A hundred hours", "Cem horas", "Cien horas", "مئة ساعة"}}, 4},
        {A_STREAK, 100, 250, ACH_T4, {{"Centurion", "Centenário", "Centenario", "مئة يوم"}}, 4},
        {A_LEVEL, 75, 150, ACH_T4, {{"Level 75", "Nível 75", "Nivel 75", "المستوى 75"}}, 4},
        {A_LEVEL, 99, 250, ACH_T2, {{"Max level", "Nível máximo", "Nivel máximo", "المستوى الأقصى"}}},
        {A_GOALS, 30, 100, ACH_T2, {{"Consistent", "Constante", "Constante", "مثابر"}}, 2},
        {A_GOALS, 100, 200, ACH_T4, {{"Iron discipline", "Disciplina de ferro", "Disciplina de hierro", "انضباط حديدي"}}, 4},
        {A_MISSIONS, 50, 200, ACH_T2, {{"Mission hunter", "Caçador de missões", "Cazador de misiones", "صياد المهام"}}, 2},
        {A_WEEKS, 4, 100, ACH_T2, {{"Perfect month", "Mês perfeito", "Mes perfecto", "شهر مثالي"}}, 2},
        {A_WEEKS, 12, 200, ACH_T4, {{"Perfect quarter", "Trimestre perfeito", "Trimestre perfecto", "فصل مثالي"}}, 4},
        {A_FRIENDS, 10, 200, ACH_T4, {{"Popular", "Popular", "Popular", "محبوب الجميع"}}, 4},
        {A_HEARTS, 10, 50, ACH_T1, {{"Beloved", "Querido", "Querido", "محبوب"}}, 1},
        {A_HEARTS, 50, 150, ACH_T2, {{"Idol", "Ídolo", "Ídolo", "نجم"}}, 2},
        {A_COLLECT_ALL, CAT_COUNT, 250, 0xffd23f, {{"Collected it all", "Coleção completa", "Todo coleccionado", "جمعت كل شيء"}}},
        {A_CHEST, 1, 50, 0xd97706, {{"Big chest", "Baú grande", "Cofre grande", "الصندوق الكبير"}}},
        {A_PASS, PASS_TIERS, 150, 0xa78bfa, {{"Full pass", "Passe completo", "Pase completo", "التذكرة كاملة"}}},
        {A_LINKED, 1, 50, 0x38bdf8, {{"Two consoles", "Dois consoles", "Dos consolas", "جهازان"}}},
        {A_UPDATED, 1, 25, 0x4ade80, {{"Always up to date", "Sempre em dia", "Siempre al día", "دائمًا محدّث"}}},
        // 5.7.7: música
        {A_SONGS, 1, 25, ACH_T0, {{"First song", "Primeira música", "Primera canción", "أول أغنية"}}, 0},
        {A_SONGS, 50, 50, ACH_T1, {{"Music lover", "Melômano", "Melómano", "عاشق الموسيقى"}}, 1},
        {A_SONGS, 250, 100, ACH_T2, {{"Resident DJ", "DJ residente", "DJ residente", "دي جي مقيم"}}, 2},
        {A_SONGS, 1000, 200, ACH_T4, {{"Music legend", "Lenda da música", "Leyenda musical", "أسطورة الموسيقى"}}, 4},
        {A_MUSIC_MIN, 600, 100, ACH_T3, {{"Ten hours of music", "Dez horas de música", "Diez horas de música", "عشر ساعات من الموسيقى"}}, 3},
        {A_ARTISTS, 25, 50, 0x34d399, {{"Music explorer", "Explorador musical", "Explorador musical", "مستكشف موسيقي"}}},
        {A_KARAOKE, 1, 25, 0xf472b6, {{"On the mic", "No microfone", "Al micrófono", "على الميكروفون"}}},
        {A_KARAOKE, 10, 75, 0xec4899, {{"Karaoke star", "Estrela do karaokê", "Estrella del karaoke", "نجم الكاريوكي"}}},
        {A_PARTY, 10, 100, 0xffd23f, {{"Life of the party", "Alma da festa", "Alma de la fiesta", "روح الحفلة"}}},
        {A_MUSIC_CHAL, 7, 100, 0xa855f7, {{"Daily rhythm", "Ritmo diário", "Ritmo diario", "إيقاع يومي"}}},
        // 7.2.0: duelos (uma vez cada; ganhar mais duelos não dá EXP)
        {A_DUELS, 1, 25, ACH_T0, {{"Duelist", "Duelista", "Duelista", "مبارز"}}, 0},
        {A_DUELS, 5, 50, ACH_T1, {{"Rival to beat", "Rival a vencer", "Rival a vencer", "منافس صعب"}}, 1},
        {A_DUELS, 10, 100, ACH_T2, {{"Duel champion", "Campeão de duelos", "Campeón de duelos", "بطل المبارزات"}}, 2},
    };
    return table[std::clamp(i, 0, ACH_COUNT - 1)];
}
// Ordem na tela: por grupo (vídeos, tempo, racha, nível, metas e missões, amigos, coleção, especiais).
inline constexpr int ACH_GROUPS = 9;
inline const int ACH_ORDER[ACH_COUNT] = {0, 1, 2, 3, 27,  4, 5, 6, 28,  7, 8, 9, 29,  10, 11, 12, 30, 31,  13, 32, 33, 18, 34, 17, 35, 36,
                                         14, 15, 37, 16, 38, 39, 55, 56, 57,  19, 20, 21, 22, 23, 24, 25, 26, 40,  41, 42, 43, 44,
                                         45, 46, 47, 48, 49, 50, 51, 52, 53, 54};
static_assert(ACH_COUNT == 58, "ACH_ORDER");
inline int achGroupOf(int pos) { const int end[ACH_GROUPS] = {5, 9, 13, 18, 26, 35, 44, 48, 58}; int gi = 0; while (gi < ACH_GROUPS - 1 && pos >= end[gi]) ++gi; return gi; }
inline const Name& achGroupName(int gi) {
    static const Name n[ACH_GROUPS] = {
        {{"Videos", "Vídeos", "Vídeos", "الفيديوهات"}}, {{"Watch time", "Tempo assistindo", "Tiempo viendo", "وقت المشاهدة"}},
        {{"Streak", "Sequência", "Racha", "الأيام المتتالية"}}, {{"Level", "Nível", "Nivel", "المستوى"}},
        {{"Goals and missions", "Metas e missões", "Metas y misiones", "الأهداف والمهام"}}, {{"Friends", "Amigos", "Amigos", "الأصدقاء"}},
        {{"Collection", "Coleção", "Colección", "المجموعة"}}, {{"Specials", "Especiais", "Especiales", "خاصة"}},
        {{"Music", "Música", "Música", "الموسيقى"}}};
    return n[std::clamp(gi, 0, ACH_GROUPS - 1)];
}

// Convites: código de 8 caracteres tirado dos primeiros 40 bits do uid (igual ao servidor), sem 0/O nem 1/I.
inline constexpr const char* CODE_ABC = "23456789ABCDEFGHJKLMNPQRSTUVWXYZ";
inline constexpr int CODE_LEN = 8, INVITEE_XP = 100, INVITER_XP = 150, MAX_INVITES = 20;
inline string inviteCode(const string& uid) {
    if (uid.size() < 10) return string();
    uint64_t v = std::strtoull(uid.substr(0, 10).c_str(), nullptr, 16);
    string s(CODE_LEN, '2');
    for (int i = CODE_LEN - 1; i >= 0; --i) { s[i] = CODE_ABC[v & 31]; v >>= 5; }
    return s;
}

inline constexpr int DAILY_GOAL = 30, WATCH_CAP = 120, VIDEO_CAP = 50;
// 8.1.5: combo maratón (cada vídeo visto de verdad sube x0,1 hasta x2,0; se corta con 10 min sin ver nada),
// hora feliz (una hora al día, EXP doble viendo vídeos) y ruleta diaria. Topes por día para no pasar lo que acepta el servidor.
inline constexpr int COMBO_MAX = 10, COMBO_GAP = 600, COMBO_CAP = 120, HAPPY_CAP = 100, RESCUE_NEED = 3, BOOST_SECS = 1800;
inline constexpr int SPIN_N = 8;
enum SpinPrize { SP_XP10, SP_XP20, SP_XP30, SP_XP50, SP_SHIELD, SP_CHEST, SP_BOOST, SP_XP100 };
inline int spinXp(int k) { static const int x[SPIN_N] = {10, 20, 30, 50, 0, 0, 0, 100}; return x[k < 0 || k >= SPIN_N ? 0 : k]; }
// Hora feliz del día: empieza entre las 18:00 y las 22:00 (cambia cada día, la misma para todos).
inline int happyHour(int day) { return 18 + int((unsigned(day) * 2654435761u >> 7) % 5u); }

// Gerador simples (xorshift64*) para id, chave e apelido; a entropia vem do relógio e do contador de desempenho.
struct Rng {
    uint64_t s;
    explicit Rng(uint64_t seed) : s(seed ? seed : 0x9e3779b97f4a7c15ull) {}
    uint64_t next() { s ^= s >> 12; s ^= s << 25; s ^= s >> 27; return s * 2685821657736338717ull; }
    string hex(int n) { static const char* d = "0123456789abcdef"; string r; while ((int)r.size() < n) { uint64_t v = next(); for (int i = 0; i < 16 && (int)r.size() < n; ++i, v >>= 4) r += d[v & 15]; } return r; }
};
// Apelido anônimo e amigável ("Zorro Veloz 42"): ninguém aparece no ranking com dados da conta.
inline string randomName(i18n::Lang lang, uint64_t seed) {
    static const char* adjEn[] = {"Swift","Brave","Happy","Wise","Bright","Bold","Calm","Epic","Clever","Loyal","Rapid","Cool"};
    static const char* nounEn[] = {"Fox","Tiger","Falcon","Wolf","Panda","Owl","Dolphin","Puma","Koala","Dragon","Jaguar","Lion"};
    static const char* adjPt[] = {"Veloz","Valente","Feliz","Sábio","Brilhante","Audaz","Tranquilo","Épico","Astuto","Leal","Rápido","Genial"};
    static const char* nounPt[] = {"Lobo","Tigre","Falcão","Panda","Golfinho","Puma","Coala","Dragão","Jaguar","Leão","Urso","Gavião"};
    static const char* adjEs[] = {"Veloz","Valiente","Feliz","Sabio","Brillante","Audaz","Tranquilo","Épico","Astuto","Leal","Rápido","Genial"};
    static const char* nounEs[] = {"Zorro","Tigre","Halcón","Lobo","Panda","Búho","Delfín","Puma","Koala","Dragón","Jaguar","León"};
    Rng r(seed);
    int a = int(r.next() % 12), n = int(r.next() % 12), num = int(r.next() % 90) + 10;
    if (lang == i18n::Lang::PT) return string(nounPt[n]) + " " + adjPt[a] + " " + std::to_string(num);
    if (lang == i18n::Lang::ES) return string(nounEs[n]) + " " + adjEs[a] + " " + std::to_string(num);
    return string(adjEn[a]) + " " + nounEn[n] + " " + std::to_string(num);
}

struct Event { int xp = 0; Reason why = R_DAILY; int level = 0, oldLevel = 0; int item = -1; };  // item: missão (0-2, 3 = bônus) ou conquista

// Convidado (sem sessão): a EXP de ver vídeos fica no console (guest.txt) e vai, uma vez só, para a primeira conta que entrar.
// Limites para não virar fazenda: DAY_CAP por dia e MAX no total.
struct Guest {
    static constexpr int DAY_CAP = 100, MAX = 300;
    string dir; int day = 0, dayXp = 0, xp = 0; bool claimed = false;
    int watchMs = 0, videoMs = 0; string videoId; bool counted = false;
    void load(const string& d) {
        dir = d;
        FILE* f = std::fopen((dir + "guest.txt").c_str(), "r"); if (!f) return;
        char k[32]; int v;
        while (std::fscanf(f, " %31[^=]=%d", k, &v) == 2) {
            const string key = k;
            if (key == "day") day = v; else if (key == "day_xp") dayXp = std::clamp(v, 0, DAY_CAP);
            else if (key == "xp") xp = std::clamp(v, 0, MAX); else if (key == "claimed") claimed = v != 0;
        }
        std::fclose(f);
    }
    void save() const {
        if (dir.empty()) return;
        if (FILE* f = std::fopen((dir + "guest.txt").c_str(), "w")) { std::fprintf(f, "day=%d\nday_xp=%d\nxp=%d\nclaimed=%d\n", day, dayXp, xp, claimed ? 1 : 0); std::fclose(f); }
    }
    bool canEarn() const { return !claimed && xp < MAX; }
    int gain(int n) {
        const Date d = today();
        if (!d.valid || claimed) return 0;
        if (d.day != day) { day = d.day; dayXp = 0; }
        n = std::min(n, std::min(DAY_CAP - dayXp, MAX - xp));
        if (n <= 0) return 0;
        dayXp += n; xp += n; save();
        return n;
    }
    // Mesmo ritmo da conta: +2 por minuto de vídeo e +5 por vídeo assistido 3 minutos. Devolve a EXP ganha agora.
    int watch(int ms, const string& id) {
        if (ms <= 0 || ms > 1000 || !canEarn()) return 0;
        if (id != videoId) { videoId = id; videoMs = 0; counted = false; }
        watchMs += ms; videoMs += ms; int got = 0;
        if (watchMs >= 60000) { watchMs -= 60000; got += gain(2); }
        if (!counted && videoMs >= 180000) { counted = true; got += gain(5); }
        return got;
    }
    int claim() { if (claimed || dir.empty()) return 0; const int n = xp; xp = 0; claimed = true; save(); return n; }
};

struct Progress {
    // Guardado
    int xp = 0, week = 0, weekXp = 0;
    int streak = 0, best = 0, lastDay = 0;
    uint32_t activeMask = 0;  // bit k = ativo no dia lastDay - k
    int todayDay = 0, todayXp = 0, todayWatch = 0, todayVideo = 0;
    bool goalDone = false;
    int minutes = 0, videos = 0;
    // 5.7.7: música. Totais (logros) e o reto musical do dia (um por dia, troca sozinho: minutos, canções ou artistas).
    int mMin = 0, mSongs = 0, mArt = 0, mKar = 0, mParty = 0, mChal = 0;
    int mDay = 0, mDayMin = 0, mDaySongs = 0, mDayArt = 0; bool mDayDone = false; int mMs = 0;
    unsigned guide = 0; bool welcomed = false, guideDone = false;
    int accent = 0, effect = 0, frame = 0, title = 0, bar = 0, saver = 0; bool seasonal = true;
    int gift[S_COUNT] = {};  // ano do último presente de cada temporada
    string uid, key, name;   // name = apelido aleatório ("Zorro Veloz 42")
    bool useNick = false;    // no ranking: apelido em vez do nome da conta
    int bonusGot = 0;        // EXP de convites já somada (o servidor manda o total)
    int heartsGot = 0, heartXpGot = 0;  // corações recebidos e EXP de corações já somada (o servidor manda os totais)
    int duelWins = 0;                    // duelos ganhos contra amigos (o servidor manda o total)
    int64_t friendSeen = 0;              // momento do último aviso de amigos já mostrado
    int frAheadWeek = 0; string frAhead;  // amigos que já estavam na minha frente nesta semana (ids com vírgula): "te superou" só uma vez
    int heartDay = 0; string heartGiven;  // a quem já dei coração hoje (ids separados por vírgula)
    int invited = 0;         // amigos que usaram o meu código
    bool referred = false; string referrer;  // já usei o código de alguém (e de quem)
    int wkMin = 0, wkVid = 0, wkGoals = 0, wkBonus = 0;  // da semana: minutos, vídeos, metas e EXP de missões/conquistas
    unsigned wkDone = 0;     // missões cumpridas na semana (bits 0-2; bit 3 = bônus)
    uint64_t ach = 0;        // conquistas (bit i = achInfo(i))
    int funMask = 0;  // 6.4: Karaoke (bit 0) e Fiesta (bit 1) já abertos uma vez (deram FIRST_TRY_XP)
    int setDay = 0; uint64_t setMask = 0;  // Configuração (5.7.1): dia em que a visita deu EXP; opções que já deram EXP (bit = linha)
    int updGot = 0;          // já ganhou a recompensa de atualizar pelo app (conquista "Sempre em dia")
    int goalsTotal = 0, missionsTotal = 0, weeksDone = 0;
    int updBuild = 0;        // última versão do app que já deu a recompensa de atualizar
    uint32_t owned[CAT_COUNT] = {};        // objetos ganhos no cofre ou no passe (bit i)
    int chestDay = 0, chestRun = 0, chestKeys = 0;  // cofre: último dia aberto, dia do calendário (1-7), cofres extras do passe
    int shields = 0;                       // protetores de racha (até MAX_SHIELDS)
    int passMonth = 0, passXp = 0, passTier = 0;    // passe: mês (ano*12+mês), EXP ganha no mês, degraus alcançados
    string dayVideo; int dayVideoDay = 0; bool dayVideoDone = false;  // vídeo do dia (Início): EXP extra uma vez
    int seenAch = -1, seenItems = -1;              // conquistas e objetos que já tinha na última visita ao Progresso (-1: ainda não visitou)
    int lgWeek = 0, lgRank = 0, lgSeen = 0;         // liga: semana e posição vistas por último; semana cujo resultado já avisou
    bool linked = false; int syncVer = 0;           // Xbox vinculadas (5.6): versão do progresso no servidor que esta Xbox já tem
    string baseText;                               // esse progresso (o último em comum com o servidor), em progress-…-sync.txt
    // Sessão
    bool checking = false;
    bool looks = false;      // 8.0.1: progresso desligado: só a cor, o efeito, a barra e o salvapantallas da conta
    bool active = false;     // só com sessão iniciada: sem conta não ganha EXP nem entra no ranking
    string account, file = "progress.txt";
    bool existed = false, dirty = false;
    uint64_t savedAt = 0;
    int season = S_NONE;
    Date date;
    int watchMs = 0, videoMs = 0; string videoId; bool videoCounted = false;
    // 8.1.5: combo, hora feliz, ruleta y rescate de racha (guardado)
    int comboN = 0; int64_t comboAt = 0; int comboTenths = 0; bool comboCounted = false;
    int todayCombo = 0, todayHappy = 0, happyNoted = 0;
    int spinDay = 0, spinPrize = -1; int64_t boostUntil = 0;
    int rescueDay = 0, rescueVid = 0;
    std::vector<Event> events;  // para os avisos "+20 EXP" e "¡Subiste de nivel!"
    string dir;

    int level() const { return levelOf(xp); }
    int rank() const { return rankOf(level()); }
    bool anyGift() const { for (int s = 1; s < S_COUNT; ++s) if (gift[s]) return true; return false; }
    bool unlocked(int cat, int i) const {
        if (cat >= 0 && cat < CAT_COUNT && i >= 0 && i < 32 && ((owned[cat] >> i) & 1u)) return true;
        if (itemLevel(cat, i) < 0) return false;
        if (cat == CAT_FRAME && frameInfo(i).season) return gift[frameInfo(i).season] != 0;
        const int lv = itemLevel(cat, i);
        return lv == 0 ? anyGift() : level() >= lv;
    }
    bool unlockedAccent(int i) const { return unlocked(CAT_ACCENT, i); }
    bool unlockedEffect(int i) const { return unlocked(CAT_EFFECT, i); }
    int& equipped(int cat) { int* v[CAT_COUNT] = {&accent, &effect, &frame, &title, &bar, &saver}; return *v[std::clamp(cat, 0, CAT_COUNT - 1)]; }
    int equippedC(int cat) const { const int v[CAT_COUNT] = {accent, effect, frame, title, bar, saver}; return v[std::clamp(cat, 0, CAT_COUNT - 1)]; }
    // Nome no ranking: sempre o da conta (limpo); o apelido só se o nome da conta não servir. Não dá para trocar.
    string displayName() const { string c = cleanName(account); return c.empty() ? name : c; }
    bool guideActive() const { return welcomed && !guideDone; }
    int guideStep() const { for (int s = 0; s < STEP_COUNT; ++s) if (!(guide & (1u << s))) return s; return STEP_COUNT; }
    int guideCount() const { int n = 0; for (int s = 0; s < STEP_COUNT; ++s) n += (guide >> s) & 1; return n; }
    bool doubleXp() const { return season != S_NONE; }
    // Dia da semana atual (0 = segunda) teve atividade?
    bool activeOn(int day) const { int k = lastDay - day; return lastDay > 0 && k >= 0 && k < 32 && ((activeMask >> k) & 1u); }

    void add(int amount, Reason why, int item = -1) {
        if (amount <= 0 || !active) return;
        int before = level();
        xp += amount; weekXp += amount; todayXp += amount; dirty = true;
        if (why == R_MISSION || why == R_ACHIEVE) wkBonus += amount;
        if (why != R_PASS) passXp += amount;
        Event e; e.xp = amount; e.why = why; e.oldLevel = before; e.level = level(); e.item = item;
        events.push_back(e);
        if (!goalDone && todayXp >= DAILY_GOAL && why != R_GOAL) { goalDone = true; ++wkGoals; ++goalsTotal; add(10, R_GOAL); }
        passClimb();
        check();
    }
    // Aviso sem EXP (protetor, racha perdida, prêmio do passe).
    void note(Reason why, int item) { Event e; e.why = why; e.level = e.oldLevel = level(); e.item = item; events.push_back(e); }
    void passClimb() {
        while (passMonth && passTier < PASS_TIERS && passXp >= (passTier + 1) * PASS_STEP) {
            const int tier = ++passTier; dirty = true;
            switch (passReward(tier)) {
            case PR_FRAME: owned[CAT_FRAME] |= 1u << monthFrame(date.m); note(R_PASS, tier); break;
            case PR_SHIELD: if (shields < MAX_SHIELDS) { ++shields; note(R_PASS, tier); } else add(PASS_XP * 3, R_PASS, tier); break;
            case PR_CHEST: ++chestKeys; note(R_PASS, tier); break;
            default: add(PASS_XP, R_PASS, tier); break;
            }
        }
    }
    int passDaysLeft() const {
        if (!date.valid) return 0;
        const int ny = date.m == 12 ? date.y + 1 : date.y, nm = date.m == 12 ? 1 : date.m + 1;
        return daysFromCivil(ny, nm, 1) - date.day;
    }
    int weekSecsLeft() const { return date.valid ? (6 - weekdayMon0(date.day)) * 86400 + secsToMidnight() : 0; }       // missões: até segunda
    int passSecsLeft() const { return date.valid ? std::max(0, passDaysLeft() - 1) * 86400 + secsToMidnight() : 0; }  // passe: até o mês acabar
    // ----- Cofre diário -----
    bool chestReady() const { return active && welcomed && date.valid && chestDay != date.day; }
    bool chestAvailable() const { return active && welcomed && (chestReady() || chestKeys > 0); }
    // Dia do calendário do próximo cofre diário (1-7): segue se abriu ontem, senão volta ao 1.
    int chestNextRun() const { return chestDay > 0 && chestDay == date.day - 1 ? chestRun % CHEST_DAYS + 1 : 1; }
    // Dias já abertos no calendário que aparece hoje (0-7).
    int chestShownRun() const {
        if (chestDay == date.day) return chestRun;
        if (chestDay == date.day - 1 && chestRun < CHEST_DAYS) return chestRun;
        return 0;
    }
    int collected(int cat) const { int n = 0; for (int i = 0; i < catCount(cat); ++i) n += unlocked(cat, i) ? 1 : 0; return n; }
    void pickChestItem(int rarity, Rng& rng, int& cat, int& idx) const {
        int n = 0, cs[32], is[32];
        for (int c = 0; c < CAT_COUNT; ++c)
            for (int i = 0; i < catCount(c) && i < 32; ++i)
                if (itemLevel(c, i) == LV_CHEST && itemRarity(c, i) == rarity && !((owned[c] >> i) & 1u) && n < 32) { cs[n] = c; is[n] = i; ++n; }
        if (!n) return;
        const int k = int(rng.next() % uint64_t(n)); cat = cs[k]; idx = is[k];
    }
    // Abre o cofre do dia (ou um extra do passe). O sorteio sai do uid e do dia: fechar o app não troca o prêmio.
    ChestResult openChest() {
        ChestResult r;
        if (!chestAvailable()) return r;
        const bool daily = chestReady();
        if (daily) { r.run = chestNextRun(); chestRun = r.run; chestDay = date.day; } else --chestKeys;
        dirty = true; r.ok = true;
        uint64_t h = 1469598103934665603ull;
        for (char c : uid) { h ^= (unsigned char)c; h *= 1099511628211ull; }
        Rng rng(h ^ (uint64_t(unsigned(date.day)) * 0x9e3779b97f4a7c15ull) ^ (daily ? 0 : uint64_t(chestKeys + 1) * 0x51ed2701ull));
        rng.next();
        r.big = r.run == CHEST_DAYS;
        const int roll = int(rng.next() % 1000);
        r.rarity = r.big ? (roll < 250 ? RAR_LEGEND : RAR_EPIC) : roll < 600 ? RAR_COMMON : roll < 850 ? RAR_RARE : roll < 970 ? RAR_EPIC : RAR_LEGEND;
        if (r.rarity >= RAR_EPIC) {
            for (int want = r.rarity; want >= RAR_EPIC && r.cat < 0; --want) pickChestItem(want, rng, r.cat, r.idx);
            if (r.cat >= 0) { owned[r.cat] |= 1u << r.idx; r.rarity = itemRarity(r.cat, r.idx); }
            else r.xp = r.rarity == RAR_LEGEND ? 150 : 80;  // já tem todos: EXP
        } else if (r.rarity == RAR_RARE) {
            if (shields < MAX_SHIELDS) { ++shields; r.shield = true; r.xp = 25; } else r.xp = 50;
        } else r.xp = 15 + int(rng.next() % 16);
        if (r.big) r.xp += 50;
        if (r.xp) add(r.xp, R_CHEST);
        check();
        return r;
    }

    // ----- Missões e conquistas -----
    Mission mission(int slot) const {
        uint64_t h = 1469598103934665603ull;
        for (char c : uid) { h ^= (unsigned char)c; h *= 1099511628211ull; }
        Rng r(h ^ (uint64_t(unsigned(week)) * 0x9e3779b97f4a7c15ull));
        int kinds[M_KIND_COUNT]; for (int i = 0; i < M_KIND_COUNT; ++i) kinds[i] = i;
        for (int i = M_KIND_COUNT - 1; i > 0; --i) std::swap(kinds[i], kinds[int(r.next() % uint64_t(i + 1))]);
        slot = std::clamp(slot, 0, MISSION_COUNT - 1);
        Mission m; m.kind = kinds[slot]; m.target = missionTarget(m.kind, slot); m.xp = MISSION_XP[slot];
        return m;
    }
    int daysThisWeek() const { int n = 0; const int start = week * 7 - 3; for (int d = start; d < start + 7; ++d) n += activeOn(d) ? 1 : 0; return n; }
    int missionValue(int kind) const {
        switch (kind) {
        case M_MINUTES: return wkMin;
        case M_VIDEOS: return wkVid;
        case M_DAYS: return daysThisWeek();
        case M_GOALS: return wkGoals;
        default: return std::max(0, weekXp - wkBonus);
        }
    }
    bool missionDone(int slot) const { return (wkDone >> slot) & 1u; }
    int missionsDoneCount() const { int n = 0; for (int i = 0; i < MISSION_COUNT; ++i) n += missionDone(i) ? 1 : 0; return n; }
    bool equippedAny() const { return accent || effect || frame || title || bar; }
    int achValue(int i) const {
        switch (achInfo(i).kind) {
        case A_VIDEOS: return videos;
        case A_MINUTES: return minutes;
        case A_STREAK: return std::max(best, streak);
        case A_LEVEL: return level();
        case A_GOALS: return goalsTotal;
        case A_FRIENDS: return invited;
        case A_WEEKS: return weeksDone;
        case A_MISSIONS: return missionsTotal;
        case A_EQUIP: return equippedAny() ? 1 : 0;
        case A_GIFT: return anyGift() ? 1 : 0;
        case A_COLLECT: return collected(achInfo(i).target);
        case A_HEARTS: return heartsGot;
        case A_COLLECT_ALL: { int n = 0; for (int c = 0; c < CAT_COUNT; ++c) n += collected(c) >= catCount(c) ? 1 : 0; return n; }
        case A_CHEST: return chestRun >= CHEST_DAYS ? 1 : 0;
        case A_PASS: return passTier;
        case A_LINKED: return linked ? 1 : 0;
        case A_UPDATED: return updGot;
        case A_SONGS: return mSongs;
        case A_MUSIC_MIN: return mMin;
        case A_ARTISTS: return mArt;
        case A_KARAOKE: return mKar;
        case A_PARTY: return mParty;
        case A_MUSIC_CHAL: return mChal;
        case A_DUELS: return duelWins;
        default: return referred ? 1 : 0;
        }
    }
    // Recompensa por atualizar: +UPDATE_XP na primeira abertura de cada versão nova, por conta.
    // Sem registro ainda (arquivo de antes da 5.4) só ganha se esta abertura é a de uma versão nova.
    void updated(int build, bool justUpdated) {
        if (!active || build <= 0 || updBuild >= build) return;
        const bool give = (updBuild > 0 || justUpdated) && welcomed;
        updBuild = build; dirty = true;
        if (give) { updGot = 1; add(UPDATE_XP, R_UPDATE); }
    }
    // Configuração (5.7.1): +SETTINGS_XP ao entrar (uma vez por dia) e por cada opção mudada (a primeira vez de cada uma).
    static constexpr int SETTINGS_XP = 10;
    void settingsVisit() {
        if (!active || !welcomed || !date.valid || setDay == date.day) return;
        setDay = date.day; dirty = true; add(SETTINGS_XP, R_SETTINGS);
    }
    // 6.4: +FIRST_TRY_XP na primeira vez que abre o Karaoke (0) e a Fiesta (1); a pista brilha até lá.
    static constexpr int FIRST_TRY_XP = 20;
    bool firstTryOpen(int what) const { return active && welcomed && what >= 0 && what < 8 && !((funMask >> what) & 1); }
    void firstTry(int what) {
        if (!firstTryOpen(what)) return;
        funMask |= 1 << what; dirty = true; add(FIRST_TRY_XP, R_FIRST, what);
    }
    void settingChanged(int row) {
        if (!active || !welcomed || row < 0 || row > 63 || ((setMask >> row) & 1u)) return;
        setMask |= uint64_t(1) << row; dirty = true; add(SETTINGS_XP, R_SETTINGS, row);
    }
    int achTarget(int i) const { const auto& a = achInfo(i); return a.kind == A_COLLECT ? catCount(a.target) : a.target; }
    bool achieved(int i) const { return (ach >> i) & 1u; }
    static constexpr int DAY_VIDEO_XP = 20, WELCOME_XP = 300;
    void applyHearts(int hearts, int xpTotal) {
        if (!active) return;
        if (hearts != heartsGot) { heartsGot = hearts; dirty = true; }
        if (xpTotal > heartXpGot) { const int gain = xpTotal - heartXpGot; heartXpGot = xpTotal; dirty = true; add(gain, R_HEARTS); check(); }
    }
    bool gaveHeart(int id) const {
        if (!date.valid || heartDay != date.day || id <= 0) return false;
        const string k = "," + std::to_string(id) + ",";
        return ("," + heartGiven + ",").find(k) != string::npos;
    }
    void markHeart(int id) {
        if (!date.valid || id <= 0 || gaveHeart(id)) return;
        if (heartDay != date.day) { heartDay = date.day; heartGiven.clear(); }
        if (heartGiven.size() < 200) heartGiven += (heartGiven.empty() ? "" : ",") + std::to_string(id);
        dirty = true;
    }
    // Dias ativos dos últimos 7 (bit 0 = hoje), para o perfil.
    int activeWeek() const {
        if (!date.valid || lastDay <= 0 || date.day < lastDay || date.day - lastDay >= 7) return 0;
        return int((activeMask << (date.day - lastDay)) & 127u);
    }
    void addGuest(int n) { if (!active || n <= 0) return; add(n, R_GUEST); check(); }
    // Vídeo do dia: o primeiro vídeo do Início de cada dia; assistido (3 min) dá EXP extra uma vez.
    void pickDayVideo(const string& id) {
        // Só troca se ainda não ganhou o bônus hoje (o vídeo escolhido sumiu do Início, por exemplo depois de atualizar).
        if (!active || !welcomed || !date.valid || id.empty() || (dayVideoDay == date.day && (dayVideoDone || id == dayVideo))) return;
        dayVideo = id; dayVideoDay = date.day; dayVideoDone = false; dirty = true;
    }
    bool isDayVideo(const string& id) const { return date.valid && dayVideoDay == date.day && !id.empty() && id == dayVideo; }
    int dayVideoXp() const { return DAY_VIDEO_XP * (doubleXp() ? 2 : 1); }
    // EXP que um vídeo ainda dá hoje (0 quando o limite do dia já foi alcançado).
    int videoXpLeft() const { const int m = doubleXp() ? 2 : 1; return std::max(0, std::min(5 * m, VIDEO_CAP * m - todayVideo)); }
    int itemsUnlocked() const { int n = 0; for (int c = 0; c < CAT_COUNT; ++c) n += collected(c); return n; }
    // Contador do troféu no menu lateral: baús por abrir + conquistas e objetos novos desde a última visita.
    int badgeCount() const {
        if (!active || !welcomed) return 0;
        int n = chestAvailable() ? (chestReady() ? 1 : 0) + chestKeys : 0;
        if (seenAch >= 0) n += std::max(0, achCount() - seenAch);
        if (seenItems >= 0) n += std::max(0, itemsUnlocked() - seenItems);
        return n;
    }
    void markSeen() { const int a = achCount(), i = itemsUnlocked(); if (a != seenAch || i != seenItems) { seenAch = a; seenItems = i; dirty = true; } }
    int achCount() const { int n = 0; for (int i = 0; i < ACH_COUNT; ++i) n += achieved(i) ? 1 : 0; return n; }
    // Dá o que foi cumprido (repete: a EXP de uma pode subir o nível e cumprir outra).
    void check() {
        if (!active || !welcomed || checking || uid.empty()) return;
        checking = true;
        for (bool again = true; again;) {
            again = false;
            for (int s = 0; s < MISSION_COUNT; ++s) {
                if (missionDone(s)) continue;
                const Mission m = mission(s);
                if (missionValue(m.kind) < m.target) continue;
                wkDone |= 1u << s; ++missionsTotal; dirty = true; add(m.xp, R_MISSION, s); again = true;
            }
            if (missionsDoneCount() == MISSION_COUNT && !(wkDone & 8u)) {
                wkDone |= 8u; ++weeksDone; dirty = true; add(MISSION_BONUS, R_MISSION, 3); again = true;
                if (shields < MAX_SHIELDS) { ++shields; note(R_SHIELD, 0); }  // as 3 missões também dão um protetor
            }
            for (int i = 0; i < ACH_COUNT; ++i) {
                if (achieved(i) || achValue(i) < achTarget(i)) continue;
                ach |= uint64_t(1) << i; dirty = true; add(achInfo(i).xp, R_ACHIEVE, i); again = true;
            }
        }
        checking = false;
    }

    // Troca de dia e de semana (também à meia-noite com o app aberto).
    void roll() {
        Date d = today();
        if (!d.valid) { date = d; season = seasonOf(d); return; }
        if (d.day == date.day && date.valid) return;
        date = d; season = seasonOf(d);
        if (d.y * 12 + d.m != passMonth) { passMonth = d.y * 12 + d.m; passXp = passTier = 0; dirty = true; }
        if (d.day != todayDay) { todayDay = d.day; todayXp = todayWatch = todayVideo = todayCombo = todayHappy = 0; goalDone = false; dirty = true; }
        if (weekOf(d.day) != week) { week = weekOf(d.day); weekXp = wkMin = wkVid = wkGoals = wkBonus = 0; wkDone = 0; dirty = true; }
    }
    // Visita do dia: conta a racha e dá o bônus. Só depois das boas-vindas.
    void checkIn() {
        if (!welcomed || !date.valid) return;
        const int day = date.day;
        if (const int n = pausedDays(chestDay, day)) { chestDay += n; dirty = true; }
        if (day > lastDay) {
            if (const int n = pausedDays(lastDay, day)) { lastDay += n; activeMask = n < 32 ? activeMask << n : 0; }
            if (rescueDay > 0 && rescueDay < day) { note(R_LOST, streak); streak = 0; }  // 8.1.5: no la rescató a tiempo
            rescueDay = 0; rescueVid = 0;
            int gap = day - lastDay;
            const int missed = lastDay > 0 ? gap - 1 : 0;
            if (missed > 0 && streak > 0 && missed <= shields) {  // protetores cobrem os dias que faltaram
                shields -= missed; streak += 1; note(R_SHIELD, missed);
            } else if (missed > 0 && missed <= 2 && streak >= 3) {  // 8.1.5: en peligro: hoy puede rescatarla viendo vídeos
                rescueDay = day; rescueVid = 0; note(R_RISK, streak);
            } else {
                if (missed > 0 && streak >= 2) note(R_LOST, streak);
                streak = lastDay > 0 && gap == 1 ? streak + 1 : 1;
            }
            activeMask = (lastDay > 0 && gap < 32 ? activeMask << gap : 0) | 1u;
            lastDay = day; best = std::max(best, streak); dirty = true;
            add(10, R_DAILY);
            if (streak > 1 && !rescueDay) add(std::min(streak, 7) * 2, R_STREAK);
        }
        if (season != S_NONE && gift[season] != date.y) { gift[season] = date.y; add(30, R_GIFT); }
        check();
    }
    void step(Step s) {
        if (!guideActive() || (guide & (1u << s))) return;
        guide |= 1u << s; add(20, R_GUIDE);
        if (guideCount() == STEP_COUNT) { guideDone = true; add(50, R_GUIDE_DONE); }
    }
    void welcome() { if (welcomed) return; welcomed = true; dirty = true; shields = std::min(MAX_SHIELDS, shields + 1); add(WELCOME_XP, R_WELCOME); checkIn(); }
    // Tempo de vídeo tocando (não pausado). Chamado a cada quadro com o tempo decorrido.
    // ---- 8.1.5: combo maratón, hora feliz, ruleta y rescate ----
    int comboLive(int64_t now = nowSecs()) const { return comboAt > 0 && now - comboAt <= COMBO_GAP ? comboN : 0; }
    float comboMult(int64_t now = nowSecs()) const { return 1.f + 0.1f * comboLive(now); }
    int happyStart() const { return date.valid ? happyHour(date.day) * 60 : -1; }
    bool happyNow() const { const int m = localMinute(), h = happyStart(); return h >= 0 && m >= h && m < h + 60; }
    bool boostNow(int64_t now = nowSecs()) const { return boostUntil > now && boostUntil - now <= BOOST_SECS; }
    bool xpRush() const { return happyNow() || boostNow(); }
    bool rescuing() const { return rescueDay > 0 && rescueDay == date.day; }
    bool canSpin() const { return active && welcomed && date.valid && spinDay != date.day; }
    void happyTick() {  // avisa una vez al empezar la hora feliz (o al abrir el app durante ella)
        if (!active || !welcomed || !date.valid || happyNoted == date.day || !happyNow()) return;
        happyNoted = date.day; dirty = true; note(R_HAPPY, happyHour(date.day));
    }
    // EXP extra de ver vídeos: combo (x0,1 por vídeo) y hora feliz o ruleta (x2), cada una con su tope del día.
    int watchBonus(int base) {
        int extra = 0;
        if (const int c = comboLive()) { comboTenths += base * c; int b = comboTenths / 10; comboTenths %= 10; b = std::min(b, COMBO_CAP - todayCombo); if (b > 0) { todayCombo += b; extra += b; } }
        if (xpRush()) { const int b = std::min(base, HAPPY_CAP - todayHappy); if (b > 0) { todayHappy += b; extra += b; } }
        return extra;
    }
    // Gira la ruleta del día: el premio sale del id y del día (no se puede repetir para sacar otro).
    int spinRoll() const {
        uint64_t h = 1469598103934665603ull;
        for (char c : uid) { h ^= (unsigned char)c; h *= 1099511628211ull; }
        Rng rng(h ^ (uint64_t(unsigned(date.day)) * 0xd1b54a32d192ed03ull)); rng.next();
        static const int w[SPIN_N] = {24, 22, 16, 9, 10, 7, 9, 3};  // de cada 100
        int roll = int(rng.next() % 100), k = 0; while (k < SPIN_N - 1 && roll >= w[k]) roll -= w[k++];
        return k;
    }
    int spin() {
        if (!canSpin()) return -1;
        const int k = spinRoll();
        spinDay = date.day; spinPrize = k; dirty = true;
        if (k == SP_SHIELD) { if (shields < MAX_SHIELDS) { ++shields; note(R_SHIELD, 0); } else add(40, R_SPIN, k); }
        else if (k == SP_CHEST) { chestKeys = std::min(99, chestKeys + 1); note(R_SPIN, k); }
        else if (k == SP_BOOST) { boostUntil = nowSecs() + BOOST_SECS; note(R_SPIN, k); }
        else add(spinXp(k), R_SPIN, k);
        check();
        return k;
    }
    // Tempo de vídeo tocando (não pausado). Chamado a cada quadro com o tempo decorrido. durMs: duração do vídeo (0 = não sei).
    void watch(int ms, const string& id, int durMs = 0) {
        if (ms <= 0 || ms > 1000) return;
        const int mult = doubleXp() ? 2 : 1;
        const int64_t now = nowSecs();
        if (comboAt > 0 && now - comboAt > COMBO_GAP && comboN) { comboN = 0; comboTenths = 0; dirty = true; }  // 10 min sin ver nada
        if (id != videoId) { videoId = id; videoMs = 0; videoCounted = false; comboCounted = false; }
        watchMs += ms; videoMs += ms;
        if (comboN || comboCounted || comboAt) comboAt = now;  // seguir viendo mantiene el combo
        if (!comboCounted && videoMs >= std::min(120000, std::max(30000, durMs / 2))) {  // visto de verdad: 2 min o la mitad
            comboCounted = true; comboAt = now; dirty = true;
            if (comboN < COMBO_MAX) { ++comboN; if (active && welcomed) note(R_COMBO, comboN); }
            if (rescuing() && rescueVid < RESCUE_NEED && ++rescueVid >= RESCUE_NEED) {
                streak += 1; best = std::max(best, streak); rescueDay = 0; rescueVid = 0; note(R_SAVED, streak);
                add(std::min(streak, 7) * 2, R_STREAK);
            }
        }
        if (watchMs >= 60000) {
            watchMs -= 60000; ++minutes; ++wkMin; dirty = true;
            step(STEP_WATCH);
            int gain = std::min(2 * mult, WATCH_CAP * mult - todayWatch);
            if (gain > 0) { todayWatch += gain; add(gain + watchBonus(gain), R_WATCH); }
        }
        if (!videoCounted && videoMs >= 180000) {
            videoCounted = true; ++videos; ++wkVid; dirty = true;
            int gain = std::min(5 * mult, VIDEO_CAP * mult - todayVideo);
            if (gain > 0) { todayVideo += gain; add(gain + watchBonus(gain), R_VIDEO); }
            if (isDayVideo(id) && !dayVideoDone) { dayVideoDone = true; dirty = true; add(dayVideoXp(), R_DAYVIDEO); }
        }
        check();
    }
    // ---- Música (5.7.7) ----
    // Reto do dia: o tipo gira com o dia (0 minutos, 1 canções, 2 artistas diferentes); +MUSIC_CHAL_XP (dobra nos dias de EXP dupla).
    static constexpr int MUSIC_CHAL_XP = 40;
    int musicChalKind() const { return date.valid ? int(((unsigned)date.day * 2654435761u + (uid.empty() ? 0u : (unsigned)uid[0])) % 3u) : 0; }
    static int musicChalTarget(int kind) { return kind == 0 ? 20 : kind == 1 ? 8 : 4; }
    int musicChalValue() const { const int k = musicChalKind(); return k == 0 ? mDayMin : k == 1 ? mDaySongs : mDayArt; }
    int musicChalXp() const { return MUSIC_CHAL_XP * (doubleXp() ? 2 : 1); }
    void musicRoll() {
        if (!date.valid || mDay == date.day) return;
        mDay = date.day; mDayMin = mDaySongs = mDayArt = 0; mDayDone = false; dirty = true;
    }
    void musicChalCheck() {
        if (!active || !welcomed || mDayDone || !date.valid) return;
        if (musicChalValue() < musicChalTarget(musicChalKind())) return;
        mDayDone = true; ++mChal; dirty = true; add(musicChalXp(), R_MUSIC, musicChalKind()); check();
    }
    void musicListen(int ms) {
        if (!active || ms <= 0 || ms > 1000) return;
        musicRoll(); mMs += ms;
        if (mMs >= 60000) { mMs -= 60000; ++mMin; ++mDayMin; dirty = true; musicChalCheck(); check(); }
    }
    void musicSong() { if (!active) return; musicRoll(); ++mSongs; ++mDaySongs; dirty = true; musicChalCheck(); check(); }
    void musicArtist(bool everNew, bool todayNew) {
        if (!active) return; musicRoll();
        if (everNew) ++mArt; if (todayNew) ++mDayArt;
        if (everNew || todayNew) { dirty = true; musicChalCheck(); check(); }
    }
    void musicKaraoke() { if (!active) return; ++mKar; dirty = true; check(); }
    void musicParty() { if (!active) return; ++mParty; dirty = true; check(); }

    void rename(i18n::Lang lang, uint64_t seed) { name = randomName(lang, seed); dirty = true; }
    string code() const { return inviteCode(uid); }
    // Total de EXP de convites que o servidor já deu: soma só o que ainda não foi somado.
    void applyBonus(int total, int friends, bool wasReferred) {
        if (!active) return;
        if (friends != invited || wasReferred != referred) { invited = friends; referred = referred || wasReferred; dirty = true; }
        if (total > bonusGot) { int gain = total - bonusGot; bonusGot = total; dirty = true; add(gain, R_INVITE); }
        check();
    }

    // Abre o progresso da conta (salva e fecha o anterior). Conta vazia = sem sessão: tudo bloqueado.
    // O progress.txt antigo (da 5.0, sem conta) passa para a primeira conta que entrar neste console.
    void open(const string& directory, const string& acct, i18n::Lang lang, uint64_t seed) {
        if (active && dirty) save();
        Progress fresh; *this = fresh; dir = directory;
        if (acct.empty()) return;
        account = acct; file = accountFile(acct);
        if (FILE* f = std::fopen((dir + file).c_str(), "r")) std::fclose(f);
        else if (FILE* legacy = std::fopen((dir + "progress.txt").c_str(), "r")) {
            std::fclose(legacy);
            std::rename((dir + "progress.txt").c_str(), (dir + file).c_str());
        }
        active = true;
        begin(directory, lang, seed);
    }
    // 8.0.1: progresso desligado nas Configurações: guarda e fecha a conta; ficam só os objetos visuais escolhidos.
    void openOff(const string& directory, const string& acct) {
        if (active && dirty) save();
        Progress saved, fresh; saved.dir = directory;
        if (!acct.empty()) { saved.file = accountFile(acct); saved.load(); }
        *this = fresh; dir = directory; account = acct; looks = true;
        if (!acct.empty()) file = accountFile(acct);
        for (int c = 0; c < CAT_COUNT; ++c) { const int v = saved.equipped(c); equipped(c) = v >= 0 && v < catCount(c) && saved.unlocked(c, v) ? v : 0; }
        seasonal = saved.seasonal;
        roll(); dirty = false;
    }
    void begin(const string& directory, i18n::Lang lang, uint64_t seed) {
        dir = directory; load();
        Rng r(seed ^ uint64_t(std::time(nullptr)) * 0x9e3779b97f4a7c15ull);
        if (uid.size() != 16) { uid = r.hex(16); dirty = true; }
        if (key.size() != 32) { key = r.hex(32); dirty = true; }
        if (name.empty()) { name = randomName(lang, r.next()); dirty = true; }
        for (int c = 0; c < CAT_COUNT; ++c) {
            int& v = equipped(c); v = std::clamp(v, 0, catCount(c) - 1);
            if (!unlocked(c, v)) v = 0;
        }
        roll();
        check();    // conquistas que já estavam cumpridas antes da 5.3
        checkIn();  // os avisos "+EXP" ficam na fila até a Home estar livre
    }

    static string readFile(const string& path) {
        string out;
        if (FILE* f = std::fopen(path.c_str(), "rb")) { char b[1024]; size_t n; while ((n = std::fread(b, 1, sizeof b, f)) > 0) out.append(b, n); std::fclose(f); }
        return out;
    }
    string syncPath() const { return dir + (file.size() > 4 ? file.substr(0, file.size() - 4) : file) + "-sync.txt"; }
    void load() {
        FILE* f = std::fopen((dir + file).c_str(), "r");
        if (!f) return;
        std::fclose(f);
        existed = true;
        parse(readFile(dir + file));
        if (linked) baseText = readFile(syncPath());
    }
    // Lê "chave=valor" por linha (arquivo do progresso ou o progresso que veio do servidor).
    void parse(const string& all) {
        size_t pos = 0;
        while (pos < all.size()) {
            size_t nl = all.find('\n', pos); if (nl == string::npos) nl = all.size();
            string s = all.substr(pos, std::min<size_t>(nl - pos, 255)); pos = nl + 1;
            while (!s.empty() && (s.back() == '\r' || s.back() == '\n' || s.back() == ' ')) s.pop_back();
            size_t eq = s.find('='); if (eq == string::npos) continue;
            string k = s.substr(0, eq), v = s.substr(eq + 1);
            if (k == "uid") uid = v.size() == 16 ? v : "";
            else if (k == "key") key = v.size() == 32 ? v : "";
            else if (k == "name") name = v.substr(0, 40);
            else if (k == "referrer") referrer = v.substr(0, 40);
            else if (k == "day_video") dayVideo = v.substr(0, 20);
            else if (k == "heart_given") heartGiven = v.substr(0, 200);
            else if (k == "fr_ahead") { const size_t c = v.find(':'); if (c != string::npos) { frAheadWeek = std::atoi(v.substr(0, c).c_str()); frAhead = v.substr(c + 1, 600); } }
            else if (k.compare(0, 5, "gift_") == 0) {
                for (int i = 1; i < S_COUNT; ++i) if (k.substr(5) == seasonInfo(i).key) gift[i] = std::atoi(v.c_str());
            } else {
                char* end = nullptr; long n = std::strtol(v.c_str(), &end, 10);
                if (v.empty() || *end) continue;
                const int i = int(std::clamp(n, -1000000000L, 1000000000L));
                if (k == "xp") xp = std::max(0, i);
                else if (k == "week") week = i;
                else if (k == "week_xp") weekXp = std::max(0, i);
                else if (k == "streak") streak = std::max(0, i);
                else if (k == "best") best = std::max(0, i);
                else if (k == "last_day") lastDay = std::max(0, i);
                else if (k == "active") activeMask = uint32_t(std::strtoul(v.c_str(), nullptr, 10));
                else if (k == "today") todayDay = i;
                else if (k == "today_xp") todayXp = std::max(0, i);
                else if (k == "today_watch") todayWatch = std::max(0, i);
                else if (k == "today_video") todayVideo = std::max(0, i);
                else if (k == "goal_done") goalDone = i != 0;
                else if (k == "minutes") minutes = std::max(0, i);
                else if (k == "videos") videos = std::max(0, i);
                else if (k == "guide") guide = unsigned(i) & ((1u << STEP_COUNT) - 1);
                else if (k == "welcomed") welcomed = i != 0;
                else if (k == "guide_done") guideDone = i != 0;
                else if (k == "accent") accent = i;
                else if (k == "effect") effect = i;
                else if (k == "seasonal") seasonal = i != 0;
                else if (k == "frame") frame = i;
                else if (k == "title") title = i;
                else if (k == "bar") bar = i;
                else if (k == "saver") saver = i;
                else if (k == "nick") useNick = i != 0;
                else if (k == "bonus") bonusGot = std::max(0, i);
                else if (k == "invited") invited = std::max(0, i);
                else if (k == "referred") referred = i != 0;
                else if (k == "wk_min") wkMin = std::max(0, i);
                else if (k == "wk_vid") wkVid = std::max(0, i);
                else if (k == "wk_goals") wkGoals = std::max(0, i);
                else if (k == "wk_bonus") wkBonus = std::max(0, i);
                else if (k == "wk_done") wkDone = unsigned(i) & 15u;
                else if (k == "ach") ach = (ach & ~ACH_LOW) | (uint64_t(std::strtoul(v.c_str(), nullptr, 10)) & ACH_LOW);
                else if (k == "ach2") ach = (ach & ACH_LOW) | ((uint64_t(std::strtoul(v.c_str(), nullptr, 10)) & ((uint64_t(1) << (ACH_COUNT - ACH_OLD)) - 1)) << ACH_OLD);
                else if (k == "set_day") setDay = i;
                else if (k == "m_min") mMin = std::max(0, i);
                else if (k == "m_songs") mSongs = std::max(0, i);
                else if (k == "m_art") mArt = std::max(0, i);
                else if (k == "m_kar") mKar = std::max(0, i);
                else if (k == "m_party") mParty = std::max(0, i);
                else if (k == "m_chal") mChal = std::max(0, i);
                else if (k == "m_day") mDay = i;
                else if (k == "m_day_min") mDayMin = std::max(0, i);
                else if (k == "m_day_songs") mDaySongs = std::max(0, i);
                else if (k == "m_day_art") mDayArt = std::max(0, i);
                else if (k == "m_day_done") mDayDone = i != 0;
                else if (k == "set_mask") setMask = std::strtoull(v.c_str(), nullptr, 10);
                else if (k == "fun_mask") funMask = std::max(0, i);
                else if (k == "upd_got") updGot = i != 0;
                else if (k == "goals_total") goalsTotal = std::max(0, i);
                else if (k == "missions_total") missionsTotal = std::max(0, i);
                else if (k == "weeks_done") weeksDone = std::max(0, i);
                else if (k == "upd_build") updBuild = std::max(0, i);
                else if (k == "chest_day") chestDay = std::max(0, i);
                else if (k == "chest_run") chestRun = std::clamp(i, 0, CHEST_DAYS);
                else if (k == "chest_keys") chestKeys = std::clamp(i, 0, 99);
                else if (k == "shields") shields = std::clamp(i, 0, MAX_SHIELDS);
                else if (k == "today_combo") todayCombo = std::clamp(i, 0, COMBO_CAP);
                else if (k == "today_happy") todayHappy = std::clamp(i, 0, HAPPY_CAP);
                else if (k == "spin_day") spinDay = std::max(0, i);
                else if (k == "spin_prize") spinPrize = std::clamp(i, -1, SPIN_N - 1);
                else if (k == "boost_until") boostUntil = std::max<long long>(0, std::strtoll(v.c_str(), nullptr, 10));
                else if (k == "rescue_day") rescueDay = std::max(0, i);
                else if (k == "rescue_vid") rescueVid = std::clamp(i, 0, RESCUE_NEED);
                else if (k == "combo") comboN = std::clamp(i, 0, COMBO_MAX);
                else if (k == "combo_at") comboAt = std::max<long long>(0, std::strtoll(v.c_str(), nullptr, 10));
                else if (k == "happy_noted") happyNoted = std::max(0, i);
                else if (k == "pass_month") passMonth = std::max(0, i);
                else if (k == "pass_xp") passXp = std::max(0, i);
                else if (k == "pass_tier") passTier = std::clamp(i, 0, PASS_TIERS);
                else if (k == "lg_week") lgWeek = i;
                else if (k == "lg_rank") lgRank = std::max(0, i);
                else if (k == "lg_seen") lgSeen = i;
                else if (k == "seen_ach") seenAch = std::max(-1, i);
                else if (k == "day_video_day") dayVideoDay = std::max(0, i);
                else if (k == "day_video_done") dayVideoDone = i != 0;
                else if (k == "hearts") heartsGot = std::max(0, i);
                else if (k == "heart_xp") heartXpGot = std::max(0, i);
                else if (k == "duel_wins") duelWins = std::max(0, i);
                else if (k == "friend_seen") friendSeen = std::max<int64_t>(0, std::strtoll(v.c_str(), nullptr, 10));
                else if (k == "heart_day") heartDay = std::max(0, i);
                else if (k == "seen_items") seenItems = std::max(-1, i);
                else if (k == "linked") linked = i != 0;
                else if (k == "sync_ver") syncVer = std::max(0, i);
                else if (k.compare(0, 4, "own_") == 0) { const int c = std::atoi(k.c_str() + 4); if (c >= 0 && c < CAT_COUNT) owned[c] = uint32_t(std::strtoul(v.c_str(), nullptr, 10)); }
            }
        }
    }
    static void appendf(string& s, const char* fmt, ...) {
        char b[600]; va_list ap; va_start(ap, fmt); const int n = std::vsnprintf(b, sizeof b, fmt, ap); va_end(ap);
        if (n > 0) s.append(b, size_t(std::min(n, int(sizeof b) - 1)));
    }
    // O progresso em texto. forSync: o que vai para o servidor quando há Xbox vinculadas (sem id, chave nem o que é
    // só desta consola, como o que já viu na liga).
    string text(bool forSync) const {
        string s;
        if (!forSync) appendf(s, "uid=%s\nkey=%s\n", uid.c_str(), key.c_str());
        appendf(s, "name=%s\nxp=%d\nweek=%d\nweek_xp=%d\nstreak=%d\nbest=%d\nlast_day=%d\nactive=%u\n",
                name.c_str(), xp, week, weekXp, streak, best, lastDay, unsigned(activeMask));
        appendf(s, "today=%d\ntoday_xp=%d\ntoday_watch=%d\ntoday_video=%d\ngoal_done=%d\nminutes=%d\nvideos=%d\n",
                todayDay, todayXp, todayWatch, todayVideo, goalDone ? 1 : 0, minutes, videos);
        appendf(s, "guide=%u\nwelcomed=%d\nguide_done=%d\naccent=%d\neffect=%d\nseasonal=%d\nframe=%d\ntitle=%d\nbar=%d\nnick=%d\n",
                guide, welcomed ? 1 : 0, guideDone ? 1 : 0, accent, effect, seasonal ? 1 : 0, frame, title, bar, useNick ? 1 : 0);
        appendf(s, "bonus=%d\ninvited=%d\nreferred=%d\nreferrer=%s\nsaver=%d\n", bonusGot, invited, referred ? 1 : 0, referrer.c_str(), saver);
        appendf(s, "wk_min=%d\nwk_vid=%d\nwk_goals=%d\nwk_bonus=%d\nwk_done=%u\nach=%u\ngoals_total=%d\nmissions_total=%d\nweeks_done=%d\nupd_build=%d\n",
                wkMin, wkVid, wkGoals, wkBonus, wkDone, unsigned(ach & ACH_LOW), goalsTotal, missionsTotal, weeksDone, updBuild);
        appendf(s, "ach2=%u\nset_day=%d\nupd_got=%d\n", unsigned(ach >> ACH_OLD), setDay, updGot);
        s += "set_mask=" + std::to_string((unsigned long long)setMask) + "\n";
        s += "fun_mask=" + std::to_string(funMask) + "\n";
        appendf(s, "chest_day=%d\nchest_run=%d\nchest_keys=%d\nshields=%d\npass_month=%d\npass_xp=%d\npass_tier=%d\n",
                chestDay, chestRun, chestKeys, shields, passMonth, passXp, passTier);
        if (!forSync) appendf(s, "lg_week=%d\nlg_rank=%d\nlg_seen=%d\nseen_ach=%d\nseen_items=%d\nlinked=%d\nsync_ver=%d\n",
                              lgWeek, lgRank, lgSeen, seenAch, seenItems, linked ? 1 : 0, syncVer);
        appendf(s, "day_video=%s\nday_video_day=%d\nday_video_done=%d\n", dayVideo.c_str(), dayVideoDay, dayVideoDone ? 1 : 0);
        appendf(s, "hearts=%d\nheart_xp=%d\nheart_day=%d\nheart_given=%s\n", heartsGot, heartXpGot, heartDay, heartGiven.c_str());
        appendf(s, "duel_wins=%d\nfriend_seen=%lld\n", duelWins, (long long)friendSeen);
        if (frAheadWeek) appendf(s, "fr_ahead=%d:%s\n", frAheadWeek, frAhead.c_str());
        appendf(s, "m_min=%d\nm_songs=%d\nm_art=%d\nm_kar=%d\nm_party=%d\nm_chal=%d\n", mMin, mSongs, mArt, mKar, mParty, mChal);
        appendf(s, "today_combo=%d\ntoday_happy=%d\nspin_day=%d\nspin_prize=%d\nboost_until=%lld\nrescue_day=%d\nrescue_vid=%d\n",
                todayCombo, todayHappy, spinDay, spinPrize, (long long)boostUntil, rescueDay, rescueVid);
        if (!forSync) appendf(s, "combo=%d\ncombo_at=%lld\nhappy_noted=%d\n", comboN, (long long)comboAt, happyNoted);
        appendf(s, "m_day=%d\nm_day_min=%d\nm_day_songs=%d\nm_day_art=%d\nm_day_done=%d\n", mDay, mDayMin, mDaySongs, mDayArt, mDayDone ? 1 : 0);
        for (int c = 0; c < CAT_COUNT; ++c) if (owned[c]) appendf(s, "own_%d=%u\n", c, unsigned(owned[c]));
        for (int i = 1; i < S_COUNT; ++i) if (gift[i]) appendf(s, "gift_%s=%d\n", seasonInfo(i).key, gift[i]);
        return s;
    }
    bool save() {
        if (!active || uid.empty()) return false;
        string tmp = dir + "progress.tmp", dest = dir + file;
        FILE* f = std::fopen(tmp.c_str(), "w"); if (!f) return false;
        const string body = text(false);
        bool ok = std::fwrite(body.data(), 1, body.size(), f) == body.size();
        if (std::fclose(f) != 0) ok = false;
        if (ok && std::rename(tmp.c_str(), dest.c_str()) != 0) { std::remove(dest.c_str()); ok = std::rename(tmp.c_str(), dest.c_str()) == 0; }  // onde o rename não substitui
        if (!ok) std::remove(tmp.c_str());
        dirty = !ok; existed = existed || ok;
        return ok;
    }
    void saveBase() {
        if (!active || dir.empty()) return;
        if (FILE* f = std::fopen(syncPath().c_str(), "wb")) { std::fwrite(baseText.data(), 1, baseText.size(), f); std::fclose(f); }
    }
    // Xbox vinculadas: junta o progresso desta Xbox (*this) com o do servidor (S), sabendo o que as duas tinham em comum
    // (B, a última versão sincronizada). Contadores somam o que esta Xbox ganhou desde B; conquistas, objetos e dias ativos
    // se juntam; o que é do dia, da semana ou do mês só soma se for o mesmo período; o cofre e os corações dados contam uma vez.
    void mergeFrom(const Progress& B, const Progress& S) {
        auto add = [](int l, int b, int sv) { return std::max(0, sv + l - b); };
        auto scoped = [](int sc, int scS, int scB, int& l, int vS, int vB) {
            if (sc < scS) l = vS; else if (sc == scS) l = std::max(0, vS + l - (scB == sc ? vB : 0));
        };
        auto pick = [](auto& l, const auto& b, const auto& sv) { if (l == b) l = sv; };  // escolha (objeto equipado): vale a que mudou
        // Presentes do servidor (convites, corações) chegam às duas Xbox: não somar duas vezes.
        const int overlap = std::max(0, std::min(bonusGot, S.bonusGot) - B.bonusGot) + std::max(0, std::min(heartXpGot, S.heartXpGot) - B.heartXpGot);
        xp = std::max(S.xp, add(xp, B.xp, S.xp) - overlap);
        minutes = add(minutes, B.minutes, S.minutes); videos = add(videos, B.videos, S.videos);
        goalsTotal = add(goalsTotal, B.goalsTotal, S.goalsTotal); missionsTotal = add(missionsTotal, B.missionsTotal, S.missionsTotal);
        weeksDone = add(weeksDone, B.weeksDone, S.weeksDone);
        bonusGot = std::max(bonusGot, S.bonusGot); heartXpGot = std::max(heartXpGot, S.heartXpGot);
        heartsGot = std::max(heartsGot, S.heartsGot); invited = std::max(invited, S.invited);
        if (!referred && S.referred) { referred = true; referrer = S.referrer; }
        // semana
        scoped(week, S.week, B.week, weekXp, S.weekXp, B.weekXp);
        scoped(week, S.week, B.week, wkMin, S.wkMin, B.wkMin);
        scoped(week, S.week, B.week, wkVid, S.wkVid, B.wkVid);
        scoped(week, S.week, B.week, wkGoals, S.wkGoals, B.wkGoals);
        scoped(week, S.week, B.week, wkBonus, S.wkBonus, B.wkBonus);
        if (week < S.week) wkDone = S.wkDone; else if (week == S.week) wkDone |= S.wkDone;
        week = std::max(week, S.week);
        // dia
        scoped(todayDay, S.todayDay, B.todayDay, todayXp, S.todayXp, B.todayXp);
        scoped(todayDay, S.todayDay, B.todayDay, todayWatch, S.todayWatch, B.todayWatch);
        scoped(todayDay, S.todayDay, B.todayDay, todayVideo, S.todayVideo, B.todayVideo);
        scoped(todayDay, S.todayDay, B.todayDay, todayCombo, S.todayCombo, B.todayCombo);
        scoped(todayDay, S.todayDay, B.todayDay, todayHappy, S.todayHappy, B.todayHappy);
        todayCombo = std::min(todayCombo, COMBO_CAP); todayHappy = std::min(todayHappy, HAPPY_CAP);
        if (S.spinDay > spinDay) { spinDay = S.spinDay; spinPrize = S.spinPrize; }
        boostUntil = std::max(boostUntil, S.boostUntil);
        if (todayDay < S.todayDay) goalDone = S.goalDone; else if (todayDay == S.todayDay) goalDone = goalDone || S.goalDone;
        todayDay = std::max(todayDay, S.todayDay);
        if (dayVideoDay < S.dayVideoDay) { dayVideo = S.dayVideo; dayVideoDay = S.dayVideoDay; dayVideoDone = S.dayVideoDone; }
        else if (dayVideoDay == S.dayVideoDay) dayVideoDone = dayVideoDone || S.dayVideoDone;
        // passe do mês
        if (passMonth < S.passMonth) { passXp = S.passXp; passTier = S.passTier; }
        else if (passMonth == S.passMonth) { passXp = std::max(0, S.passXp + passXp - (B.passMonth == passMonth ? B.passXp : 0)); passTier = std::max(passTier, S.passTier); }
        passMonth = std::max(passMonth, S.passMonth);
        // sequência: dias ativos das duas
        const int ld = std::max(lastDay, S.lastDay);
        auto at = [&](uint32_t m, int d) { const int gp = ld - d; return d > 0 && gp < 32 ? m << gp : 0u; };
        const uint32_t mask = at(activeMask, lastDay) | at(S.activeMask, S.lastDay);
        if (S.lastDay > lastDay) { rescueDay = S.rescueDay; rescueVid = S.rescueVid; }  // 8.1.5: racha en peligro: la del día más nuevo
        else if (S.lastDay == lastDay) { if (!S.rescueDay || !rescueDay) rescueDay = 0; else rescueVid = std::max(rescueVid, S.rescueVid); }
        if (S.lastDay > lastDay) streak = S.streak; else if (S.lastDay == lastDay) streak = std::max(streak, S.streak);
        lastDay = ld; activeMask = mask;
        best = std::max({best, S.best, streak});
        // cofre, chaves e protetores
        if (S.chestDay > chestDay) { chestDay = S.chestDay; chestRun = S.chestRun; } else if (S.chestDay == chestDay) chestRun = std::max(chestRun, S.chestRun);
        chestKeys = std::clamp(S.chestKeys + chestKeys - B.chestKeys, 0, 99);
        shields = std::clamp(S.shields + shields - B.shields, 0, MAX_SHIELDS);
        // conquistas, objetos e presentes de temporada
        ach |= S.ach;
        setMask |= S.setMask; funMask |= S.funMask; setDay = std::max(setDay, S.setDay); updGot = std::max(updGot, S.updGot);
        for (int c = 0; c < CAT_COUNT; ++c) owned[c] |= S.owned[c];
        for (int i = 1; i < S_COUNT; ++i) gift[i] = std::max(gift[i], S.gift[i]);
        guide |= S.guide; welcomed = welcomed || S.welcomed; guideDone = guideDone || S.guideDone;
        updBuild = std::max(updBuild, S.updBuild);
        pick(accent, B.accent, S.accent); pick(effect, B.effect, S.effect); pick(frame, B.frame, S.frame);
        pick(title, B.title, S.title); pick(bar, B.bar, S.bar); pick(saver, B.saver, S.saver);
        pick(seasonal, B.seasonal, S.seasonal); pick(useNick, B.useNick, S.useNick);
        // corações dados hoje: os das duas
        if (S.heartDay > heartDay) { heartDay = S.heartDay; heartGiven = S.heartGiven; }
        else if (S.heartDay == heartDay) {
            for (size_t i = 0; i <= S.heartGiven.size();) {
                size_t c = S.heartGiven.find(',', i); if (c == string::npos) c = S.heartGiven.size();
                const string id = S.heartGiven.substr(i, c - i); i = c + 1;
                if (!id.empty() && ("," + heartGiven + ",").find("," + id + ",") == string::npos && heartGiven.size() < 200)
                    heartGiven += (heartGiven.empty() ? "" : ",") + id;
            }
        }
        for (int c = 0; c < CAT_COUNT; ++c) { int& v = equipped(c); v = std::clamp(v, 0, catCount(c) - 1); if (!unlocked(c, v)) v = 0; }
        dirty = true;
        check();
    }
    // Usou o código de outra Xbox: o progresso desta passa a ser o daquela (mesmo jogador no ranking).
    void adopt(const string& id, const string& k, int ver, const string& blob) {
        const string d = dir, a = account, fl = file; const Date dt = date; const int se = season;
        Progress fresh; *this = fresh;
        dir = d; account = a; file = fl; date = dt; season = se; active = true; existed = true;
        parse(blob);
        uid = id; key = k; linked = true; syncVer = ver; baseText = blob; welcomed = true;
        for (int c = 0; c < CAT_COUNT; ++c) { int& v = equipped(c); v = std::clamp(v, 0, catCount(c) - 1); if (!unlocked(c, v)) v = 0; }
        roll(); check();
        dirty = true; save(); saveBase();
    }
    // Grava no máximo a cada 20 s (o HD do Xbox agradece); force grava já (saída, troca de objeto).
    uint64_t rolledAt = 0;
    void tick(uint64_t now, bool force = false) {
        if (now - rolledAt > 1000) { rolledAt = now; roll(); happyTick(); }  // a data é lida a cada segundo: o baú abre assim que a contagem chega a zero
        if (active && dirty && (force || now - savedAt > 20000)) { savedAt = now; save(); }
    }
};
}  // namespace prog
