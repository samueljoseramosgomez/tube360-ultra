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
inline constexpr int RANK_COUNT = 9;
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
    };
    return table[std::clamp(i, 0, RANK_COUNT - 1)];
}
inline int rankOf(int level) { int r = 0; while (r + 1 < RANK_COUNT && level >= rankInfo(r + 1).level) ++r; return r; }

// ---------- Objetos: cor do app, efeito do início, moldura do emblema, título e barra do vídeo ----------
// level 0 = objeto de data comemorativa: libera ao receber o presente de qualquer data (gift).
inline constexpr int ACCENT_RAINBOW = 17;  // muda de cor sem parar (main recalcula A1/A2 a cada quadro)
struct AccentInfo { int level; Name name; uint32_t c1, c2; };
inline constexpr int ACCENT_COUNT = 18;
inline const AccentInfo& accentInfo(int i) {
    static const AccentInfo table[ACCENT_COUNT] = {
        {1,  {{"Tube360 red", "Vermelho Tube360", "Rojo Tube360", "أحمر Tube360"}}, 0xff0f3c, 0xff5a52},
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
    };
    return table[std::clamp(i, 0, ACCENT_COUNT - 1)];
}
struct EffectInfo { int level; Name name; Fx fx; };
inline constexpr int EFFECT_COUNT = 15;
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
    };
    return table[std::clamp(i, 0, EFFECT_COUNT - 1)];
}
// Moldura do emblema (perfil, cabeçalho e ranking). style: 0 liso, 1 chamas, 2 neon, 3 diamante, 4 coroa, 5 arco-íris.
struct FrameInfo { int level; Name name; uint32_t c1, c2; int style; int season; };
inline constexpr int FRAME_COUNT = 12;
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
    };
    return table[std::clamp(i, 0, FRAME_COUNT - 1)];
}
// Título que aparece embaixo do nome no ranking e no perfil.
struct TitleInfo { int level; Name name; uint32_t color; };
inline constexpr int TITLE_COUNT = 12;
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
    };
    return table[std::clamp(i, 0, TITLE_COUNT - 1)];
}
// Barra do vídeo (preenchimento da linha do tempo nos estilos Clássico, Vidro e Mínimo).
struct BarInfo { int level; Name name; uint32_t c1, c2, c3; };
inline constexpr int BAR_COUNT = 6, BAR_RAINBOW = 2;
inline const BarInfo& barInfo(int i) {
    static const BarInfo table[BAR_COUNT] = {
        {1,  {{"Classic", "Clássica", "Clásica", "كلاسيكي"}}, 0xff0033, 0xff0033, 0xff0033},
        {9,  {{"Ocean", "Oceano", "Océano", "محيط"}}, 0x06b6d4, 0x3b82f6, 0x3b82f6},
        {17, {{"Rainbow", "Arco-íris", "Arcoíris", "قوس قزح"}}, 0xef4444, 0x84cc16, 0x8b5cf6},
        {26, {{"Fire", "Fogo", "Fuego", "نار"}}, 0xb91c1c, 0xf97316, 0xfde047},
        {36, {{"Galaxy", "Galáxia", "Galaxia", "مجرة"}}, 0x4c1d95, 0x7c3aed, 0xec4899},
        {48, {{"Gold", "Ouro", "Oro", "ذهبي"}}, 0xb45309, 0xfbbf24, 0xfde68a},
    };
    return table[std::clamp(i, 0, BAR_COUNT - 1)];
}
// Salvapantallas (screensaver.hpp): o estilo do quadro que aparece depois de alguns minutos sem tocar no controle.
struct SaverInfo { int level; Name name; uint32_t c1, c2; };
inline constexpr int SAVER_COUNT = 8;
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
    };
    return table[std::clamp(i, 0, SAVER_COUNT - 1)];
}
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
enum Reason { R_DAILY, R_STREAK, R_WATCH, R_VIDEO, R_GOAL, R_WELCOME, R_GUIDE, R_GUIDE_DONE, R_GIFT, R_INVITE, R_MISSION, R_ACHIEVE, R_UPDATE };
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
enum AchKind { A_VIDEOS, A_MINUTES, A_STREAK, A_LEVEL, A_GOALS, A_FRIENDS, A_WEEKS, A_MISSIONS, A_EQUIP, A_GIFT, A_REFERRED };
struct AchInfo { int kind, target, xp; uint32_t color; Name name; };
inline constexpr int ACH_COUNT = 21;
inline const AchInfo& achInfo(int i) {
    static const AchInfo table[ACH_COUNT] = {
        {A_VIDEOS, 1, 25, 0xf87171, {{"First video", "Primeiro vídeo", "Primer vídeo", "أول فيديو"}}},
        {A_VIDEOS, 10, 25, 0xfb7185, {{"Getting hooked", "Pegando o gosto", "Enganchado", "بداية الشغف"}}},
        {A_VIDEOS, 100, 50, 0xf43f5e, {{"Binge watcher", "Maratonista de vídeos", "Maratón de vídeos", "مشاهد نهم"}}},
        {A_VIDEOS, 500, 100, 0xe11d48, {{"Video legend", "Lenda dos vídeos", "Leyenda del vídeo", "أسطورة الفيديو"}}},
        {A_MINUTES, 60, 25, 0x38bdf8, {{"First hour", "Primeira hora", "Primera hora", "الساعة الأولى"}}},
        {A_MINUTES, 600, 50, 0x0ea5e9, {{"Ten hours", "Dez horas", "Diez horas", "عشر ساعات"}}},
        {A_MINUTES, 3000, 100, 0x0284c7, {{"Fifty hours", "Cinquenta horas", "Cincuenta horas", "خمسون ساعة"}}},
        {A_STREAK, 3, 25, 0xfb923c, {{"On a roll", "Embalado", "En racha", "على الطريق"}}},
        {A_STREAK, 7, 50, 0xf97316, {{"Full week", "Semana completa", "Semana completa", "أسبوع كامل"}}},
        {A_STREAK, 30, 100, 0xea580c, {{"Unstoppable", "Imparável", "Imparable", "لا يمكن إيقافه"}}},
        {A_LEVEL, 10, 25, 0xa78bfa, {{"Level 10", "Nível 10", "Nivel 10", "المستوى 10"}}},
        {A_LEVEL, 25, 50, 0x8b5cf6, {{"Level 25", "Nível 25", "Nivel 25", "المستوى 25"}}},
        {A_LEVEL, 50, 100, 0x7c3aed, {{"Level 50", "Nível 50", "Nivel 50", "المستوى 50"}}},
        {A_GOALS, 7, 50, 0x34d399, {{"Goal getter", "Cumpridor de metas", "Cumplidor", "محقق الأهداف"}}},
        {A_FRIENDS, 1, 50, 0xfbbf24, {{"Friendly", "Amigável", "Amistoso", "ودود"}}},
        {A_FRIENDS, 5, 100, 0xf59e0b, {{"Squad leader", "Líder da turma", "Líder del grupo", "قائد الفريق"}}},
        {A_REFERRED, 1, 25, 0xfde047, {{"Welcome, friend", "Bem-vindo, amigo", "Bienvenido, amigo", "أهلًا يا صديق"}}},
        {A_WEEKS, 1, 50, 0x2dd4bf, {{"Perfect week", "Semana perfeita", "Semana perfecta", "أسبوع مثالي"}}},
        {A_MISSIONS, 10, 100, 0x14b8a6, {{"Mission expert", "Especialista em missões", "Experto en misiones", "خبير المهام"}}},
        {A_EQUIP, 1, 25, 0xf472b6, {{"New look", "Visual novo", "Nuevo look", "مظهر جديد"}}},
        {A_GIFT, 1, 25, 0xec4899, {{"Party time", "Hora da festa", "Hora de fiesta", "وقت الاحتفال"}}},
    };
    return table[std::clamp(i, 0, ACH_COUNT - 1)];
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

struct Progress {
    // Guardado
    int xp = 0, week = 0, weekXp = 0;
    int streak = 0, best = 0, lastDay = 0;
    uint32_t activeMask = 0;  // bit k = ativo no dia lastDay - k
    int todayDay = 0, todayXp = 0, todayWatch = 0, todayVideo = 0;
    bool goalDone = false;
    int minutes = 0, videos = 0;
    unsigned guide = 0; bool welcomed = false, guideDone = false;
    int accent = 0, effect = 0, frame = 0, title = 0, bar = 0, saver = 0; bool seasonal = true;
    int gift[S_COUNT] = {};  // ano do último presente de cada temporada
    string uid, key, name;   // name = apelido aleatório ("Zorro Veloz 42")
    bool useNick = false;    // no ranking: apelido em vez do nome da conta
    int bonusGot = 0;        // EXP de convites já somada (o servidor manda o total)
    int invited = 0;         // amigos que usaram o meu código
    bool referred = false; string referrer;  // já usei o código de alguém (e de quem)
    int wkMin = 0, wkVid = 0, wkGoals = 0, wkBonus = 0;  // da semana: minutos, vídeos, metas e EXP de missões/conquistas
    unsigned wkDone = 0;     // missões cumpridas na semana (bits 0-2; bit 3 = bônus)
    uint32_t ach = 0;        // conquistas (bit i = achInfo(i))
    int goalsTotal = 0, missionsTotal = 0, weeksDone = 0;
    int updBuild = 0;        // última versão do app que já deu a recompensa de atualizar
    // Sessão
    bool checking = false;
    bool active = false;     // só com sessão iniciada: sem conta não ganha EXP nem entra no ranking
    string account, file = "progress.txt";
    bool existed = false, dirty = false;
    uint64_t savedAt = 0;
    int season = S_NONE;
    Date date;
    int watchMs = 0, videoMs = 0; string videoId; bool videoCounted = false;
    std::vector<Event> events;  // para os avisos "+20 EXP" e "¡Subiste de nivel!"
    string dir;

    int level() const { return levelOf(xp); }
    int rank() const { return rankOf(level()); }
    bool anyGift() const { for (int s = 1; s < S_COUNT; ++s) if (gift[s]) return true; return false; }
    bool unlocked(int cat, int i) const {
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
        Event e; e.xp = amount; e.why = why; e.oldLevel = before; e.level = level(); e.item = item;
        events.push_back(e);
        if (!goalDone && todayXp >= DAILY_GOAL && why != R_GOAL) { goalDone = true; ++wkGoals; ++goalsTotal; add(10, R_GOAL); }
        check();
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
        default: return referred ? 1 : 0;
        }
    }
    // Recompensa por atualizar: +UPDATE_XP na primeira abertura de cada versão nova, por conta.
    // Sem registro ainda (arquivo de antes da 5.4) só ganha se esta abertura é a de uma versão nova.
    void updated(int build, bool justUpdated) {
        if (!active || build <= 0 || updBuild >= build) return;
        const bool give = (updBuild > 0 || justUpdated) && welcomed;
        updBuild = build; dirty = true;
        if (give) add(UPDATE_XP, R_UPDATE);
    }
    bool achieved(int i) const { return (ach >> i) & 1u; }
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
            if (missionsDoneCount() == MISSION_COUNT && !(wkDone & 8u)) { wkDone |= 8u; ++weeksDone; dirty = true; add(MISSION_BONUS, R_MISSION, 3); again = true; }
            for (int i = 0; i < ACH_COUNT; ++i) {
                if (achieved(i) || achValue(i) < achInfo(i).target) continue;
                ach |= 1u << i; dirty = true; add(achInfo(i).xp, R_ACHIEVE, i); again = true;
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
        if (d.day != todayDay) { todayDay = d.day; todayXp = todayWatch = todayVideo = 0; goalDone = false; dirty = true; }
        if (weekOf(d.day) != week) { week = weekOf(d.day); weekXp = wkMin = wkVid = wkGoals = wkBonus = 0; wkDone = 0; dirty = true; }
    }
    // Visita do dia: conta a racha e dá o bônus. Só depois das boas-vindas.
    void checkIn() {
        if (!welcomed || !date.valid) return;
        const int day = date.day;
        if (day > lastDay) {
            int gap = day - lastDay;
            streak = lastDay > 0 && gap == 1 ? streak + 1 : 1;
            activeMask = (lastDay > 0 && gap < 32 ? activeMask << gap : 0) | 1u;
            lastDay = day; best = std::max(best, streak); dirty = true;
            add(10, R_DAILY);
            if (streak > 1) add(std::min(streak, 7) * 2, R_STREAK);
        }
        if (season != S_NONE && gift[season] != date.y) { gift[season] = date.y; add(30, R_GIFT); }
        check();
    }
    void step(Step s) {
        if (!guideActive() || (guide & (1u << s))) return;
        guide |= 1u << s; add(20, R_GUIDE);
        if (guideCount() == STEP_COUNT) { guideDone = true; add(50, R_GUIDE_DONE); }
    }
    void welcome() { if (welcomed) return; welcomed = true; dirty = true; add(25, R_WELCOME); checkIn(); }
    // Tempo de vídeo tocando (não pausado). Chamado a cada quadro com o tempo decorrido.
    void watch(int ms, const string& id) {
        if (ms <= 0 || ms > 1000) return;
        const int mult = doubleXp() ? 2 : 1;
        if (id != videoId) { videoId = id; videoMs = 0; videoCounted = false; }
        watchMs += ms; videoMs += ms;
        if (watchMs >= 60000) {
            watchMs -= 60000; ++minutes; ++wkMin; dirty = true;
            step(STEP_WATCH);
            int gain = std::min(2 * mult, WATCH_CAP * mult - todayWatch);
            if (gain > 0) { todayWatch += gain; add(gain, R_WATCH); }
        }
        if (!videoCounted && videoMs >= 180000) {
            videoCounted = true; ++videos; ++wkVid; dirty = true;
            int gain = std::min(5 * mult, VIDEO_CAP * mult - todayVideo);
            if (gain > 0) { todayVideo += gain; add(gain, R_VIDEO); }
        }
        check();
    }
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

    void load() {
        FILE* f = std::fopen((dir + file).c_str(), "r");
        if (!f) return;
        existed = true;
        char line[256];
        while (std::fgets(line, sizeof(line), f)) {
            string s = line;
            while (!s.empty() && (s.back() == '\r' || s.back() == '\n' || s.back() == ' ')) s.pop_back();
            size_t eq = s.find('='); if (eq == string::npos) continue;
            string k = s.substr(0, eq), v = s.substr(eq + 1);
            if (k == "uid") uid = v.size() == 16 ? v : "";
            else if (k == "key") key = v.size() == 32 ? v : "";
            else if (k == "name") name = v.substr(0, 40);
            else if (k == "referrer") referrer = v.substr(0, 40);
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
                else if (k == "ach") ach = uint32_t(std::strtoul(v.c_str(), nullptr, 10)) & ((1u << ACH_COUNT) - 1);
                else if (k == "goals_total") goalsTotal = std::max(0, i);
                else if (k == "missions_total") missionsTotal = std::max(0, i);
                else if (k == "weeks_done") weeksDone = std::max(0, i);
                else if (k == "upd_build") updBuild = std::max(0, i);
            }
        }
        std::fclose(f);
    }
    bool save() {
        if (!active || uid.empty()) return false;
        string tmp = dir + "progress.tmp", dest = dir + file;
        FILE* f = std::fopen(tmp.c_str(), "w"); if (!f) return false;
        bool ok = std::fprintf(f, "uid=%s\nkey=%s\nname=%s\nxp=%d\nweek=%d\nweek_xp=%d\nstreak=%d\nbest=%d\nlast_day=%d\nactive=%u\n",
                               uid.c_str(), key.c_str(), name.c_str(), xp, week, weekXp, streak, best, lastDay, unsigned(activeMask)) > 0;
        ok = ok && std::fprintf(f, "today=%d\ntoday_xp=%d\ntoday_watch=%d\ntoday_video=%d\ngoal_done=%d\nminutes=%d\nvideos=%d\n",
                                todayDay, todayXp, todayWatch, todayVideo, goalDone ? 1 : 0, minutes, videos) > 0;
        ok = ok && std::fprintf(f, "guide=%u\nwelcomed=%d\nguide_done=%d\naccent=%d\neffect=%d\nseasonal=%d\nframe=%d\ntitle=%d\nbar=%d\nnick=%d\n",
                                guide, welcomed ? 1 : 0, guideDone ? 1 : 0, accent, effect, seasonal ? 1 : 0, frame, title, bar, useNick ? 1 : 0) > 0;
        ok = ok && std::fprintf(f, "bonus=%d\ninvited=%d\nreferred=%d\nreferrer=%s\nsaver=%d\n", bonusGot, invited, referred ? 1 : 0, referrer.c_str(), saver) > 0;
        ok = ok && std::fprintf(f, "wk_min=%d\nwk_vid=%d\nwk_goals=%d\nwk_bonus=%d\nwk_done=%u\nach=%u\ngoals_total=%d\nmissions_total=%d\nweeks_done=%d\nupd_build=%d\n",
                                wkMin, wkVid, wkGoals, wkBonus, wkDone, unsigned(ach), goalsTotal, missionsTotal, weeksDone, updBuild) > 0;
        for (int i = 1; i < S_COUNT && ok; ++i) if (gift[i]) ok = std::fprintf(f, "gift_%s=%d\n", seasonInfo(i).key, gift[i]) > 0;
        if (std::fclose(f) != 0) ok = false;
        if (ok && std::rename(tmp.c_str(), dest.c_str()) != 0) { std::remove(dest.c_str()); ok = std::rename(tmp.c_str(), dest.c_str()) == 0; }  // onde o rename não substitui
        if (!ok) std::remove(tmp.c_str());
        dirty = !ok; existed = existed || ok;
        return ok;
    }
    // Grava no máximo a cada 20 s (o HD do Xbox agradece); force grava já (saída, troca de objeto).
    uint64_t rolledAt = 0;
    void tick(uint64_t now, bool force = false) {
        if (now - rolledAt > 5000) { rolledAt = now; roll(); }  // a data só é lida a cada 5 s
        if (dirty && (force || now - savedAt > 20000)) { savedAt = now; save(); }
    }
};
}  // namespace prog
