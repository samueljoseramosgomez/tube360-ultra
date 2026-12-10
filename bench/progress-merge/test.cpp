// Prueba de la combinación del progreso entre Xbox vinculadas: g++ -std=c++17 -I client/src bench/progress-merge/test.cpp
#include "progress.hpp"
#include <cassert>
#include <cstdio>
using prog::Progress;

static Progress fromText(const std::string& t) { Progress p; p.parse(t); return p; }

int main() {
    // Base común: lo que las dos tenían en la última sincronización.
    Progress base; base.xp = 1000; base.minutes = 100; base.videos = 10; base.week = 2971; base.weekXp = 200; base.wkMin = 30;
    base.todayDay = 20796; base.todayXp = 40; base.lastDay = 20796; base.activeMask = 1; base.streak = 5; base.best = 5;
    base.chestDay = 20795; base.chestRun = 3; base.shields = 1; base.ach = 1; base.passMonth = 24324; base.passXp = 300; base.passTier = 3;
    base.accent = 1; base.frame = 0; base.heartDay = 20796; base.heartGiven = "11";
    const std::string B = base.text(true);
    // Round trip: texto -> progreso -> texto igual
    assert(fromText(B).text(true) == B);

    // Xbox A (servidor): +200 EXP, abrió el cofre hoy, logro 2, cambió el color, dio corazón a 12.
    Progress a = fromText(B); a.xp += 200; a.minutes += 20; a.weekXp += 200; a.todayXp += 200; a.chestDay = 20796; a.chestRun = 4;
    a.ach |= 2; a.accent = 3; a.heartGiven = "11,12"; a.passXp += 200;
    // Xbox B (local): +50 EXP el mismo día, usó el protector, logro 4, cambió el marco, dio corazón a 13; un día más tarde activa.
    Progress b = fromText(B); b.xp += 50; b.minutes += 5; b.weekXp += 50; b.todayXp += 50; b.shields = 0; b.ach |= 4; b.frame = 0;
    b.heartGiven = "11,13"; b.passXp += 50;
    b.mergeFrom(fromText(B), a);
    std::printf("xp=%d minutes=%d weekXp=%d todayXp=%d chest=%d/%d shields=%d ach=%u accent=%d hearts=%s pass=%d\n",
                b.xp, b.minutes, b.weekXp, b.todayXp, b.chestDay, b.chestRun, b.shields, unsigned(b.ach), b.accent, b.heartGiven.c_str(), b.passXp);
    assert(b.xp >= 1250 && b.minutes == 125 && b.weekXp >= 450 && b.todayXp >= 290);
    assert(b.chestDay == 20796 && b.chestRun == 4);   // el cofre de hoy cuenta una vez
    assert(b.shields == 0);                            // el protector gastado no vuelve
    assert((b.ach & 7u) == 7u);                        // logros de las dos
    assert(b.accent == 3);                             // el color que cambió A
    assert(b.heartGiven == "11,13,12");                // corazones de las dos
    assert(b.passXp == 550);

    // Presentes del servidor (invitaciones): llegan a las dos Xbox y no se suman dos veces.
    Progress s2 = fromText(B); s2.bonusGot = 150; s2.xp += 150;
    Progress l2 = fromText(B); l2.bonusGot = 150; l2.xp += 150 + 30;
    l2.mergeFrom(fromText(B), s2);
    std::printf("regalo: xp=%d (esperado 1180)\n", l2.xp);
    assert(l2.xp == 1180);

    // Semana nueva en el servidor: lo de la semana vieja de esta Xbox no se suma.
    Progress s3 = fromText(B); s3.week = 2972; s3.weekXp = 80;
    Progress l3 = fromText(B); l3.weekXp += 20;
    l3.mergeFrom(fromText(B), s3);
    assert(l3.week == 2972 && l3.weekXp == 80);

    // Días activos de las dos se juntan.
    Progress s4 = fromText(B); s4.lastDay = 20797; s4.activeMask = 0b11; s4.streak = 6;
    Progress l4 = fromText(B);
    l4.mergeFrom(fromText(B), s4);
    assert(l4.lastDay == 20797 && (l4.activeMask & 3u) == 3u && l4.streak == 6 && l4.best == 6);

    // Sin base (perdió el archivo de sincronización): la app usa el del servidor como base -> el mayor, nunca el doble.
    Progress s5 = fromText(B); s5.xp = 1300;
    Progress l5 = fromText(B); l5.xp = 1100;
    l5.mergeFrom(s5, s5);
    assert(l5.xp == 1300);
    std::printf("merge: ok\n");
    return 0;
}
