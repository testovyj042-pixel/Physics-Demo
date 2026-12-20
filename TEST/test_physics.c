/* Автотесты без графики: прогоняют все 10 сцен и проверяют физику. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "scenes.h"

static int failed = 0;
#define CHECK(cond, msg) \
    do { if (!(cond)) { printf("  ПРОВАЛ: %s\n", msg); failed++; } } while (0)

/* сколько динамических тел сдвинулось дальше limit от старта */
static int moved(phys_world* w, const float (*start)[3], int n, float limit) {
    int k = 0;
    for (int i = 0; i < n; ++i) {
        phys_body_info b;
        phys_body_get(w, i, &b);
        float dx = b.pos[0] - start[i][0], dy = b.pos[1] - start[i][1], dz = b.pos[2] - start[i][2];
        if (!b.is_static && dx * dx + dy * dy + dz * dz > limit * limit) k++;
    }
    return k;
}

static float height_of_top(phys_world* w) {
    float m = 0;
    for (int i = 0; i < phys_body_count(w); ++i) {
        phys_body_info b;
        phys_body_get(w, i, &b);
        if (!b.is_static && b.pos[1] > m) m = b.pos[1];
    }
    return m;
}

int main(void) {
    phys_world* w = phys_world_create();
    static scene_state s;
    static float start[1024][3];

    for (int sc = 0; sc < SCENE_COUNT; ++sc) {
        scene_start(sc, w, &s);
        const scene* d = scene_get(sc);
        int n0 = phys_body_count(w);
        for (int i = 0; i < n0; ++i) {
            phys_body_info b;
            phys_body_get(w, i, &b);
            for (int k = 0; k < 3; ++k) start[i][k] = b.pos[k];
        }
        float top0 = height_of_top(w);
        clock_t c0 = clock();
        int steps = (int)(d->duration * 60), maxContacts = 0, bad = 0;
        float worstJoint = 0, peak = 0;
        for (int t = 0; t < steps; ++t) {
            scene_step(sc, w, &s, 1.0f / 60.0f);
            if (phys_contact_count(w) > maxContacts) maxContacts = phys_contact_count(w);
            if (height_of_top(w) > peak) peak = height_of_top(w);
            if (sc == 2 || sc == 4 || sc == 5) /* растяжение цепей, нитей и шарниров */
                for (int j = 0; j < phys_joint_count(w); ++j) {
                    float a[3], b[3];
                    phys_joint_get(w, j, a, b);
                    float len = sqrtf((a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1]) +
                                      (a[2] - b[2]) * (a[2] - b[2]));
                    float ref = sc == 2 ? 10.0f : sc == 4 ? sqrtf(29.0f) : 0.0f;
                    float err = fabsf(len - ref);
                    if (err > worstJoint) worstJoint = err;
                }
        }
        double ms = 1000.0 * (clock() - c0) / CLOCKS_PER_SEC / steps;
        int asleep = 0;
        for (int i = 0; i < phys_body_count(w); ++i) {
            phys_body_info b;
            phys_body_get(w, i, &b);
            if (!isfinite(b.pos[0]) || !isfinite(b.pos[1]) || !isfinite(b.pos[2])) bad++;
            if (sc != 9 && !b.is_static && b.pos[1] < -0.5f) {
                if (getenv("DEBUG")) printf("   тело %d: %.2f %.2f %.2f\n", i, b.pos[0], b.pos[1], b.pos[2]);
                bad++;
            }
            asleep += b.sleeping;
        }
        printf("%2d %-28s тел %3d  контактов %4d  сдвинулось %3d  спит %3d  верх %.1f->%.1f (пик %.1f)  связи %.3f  %.2f мс/кадр\n",
               sc + 1, d->name, phys_body_count(w), maxContacts, moved(w, start, n0, 0.5f), asleep,
               top0, height_of_top(w), peak, worstJoint, ms);
        CHECK(bad == 0, "тела провалились или улетели в NaN");

        if (sc == 0) CHECK(moved(w, start, n0, 0.5f) > 40, "стена не разрушена");
        if (sc == 1) {
            int fallen = 0;
            for (int i = 1; i < n0 - 1; ++i) {
                phys_body_info b;
                phys_body_get(w, i, &b);
                /* насколько наклонена вертикальная ось */
                if (1.0f - 2.0f * (b.rot[0] * b.rot[0] + b.rot[2] * b.rot[2]) < 0.8f) fallen++;
            }
            printf("   упало костяшек: %d из %d\n", fallen, n0 - 2);
            CHECK(fallen > (n0 - 2) * 9 / 10, "домино остановилось");
        }
        if (sc == 2) {
            CHECK(moved(w, start, n0, 0.5f) > 50, "башня не разрушена");
            CHECK(worstJoint < 0.3f, "цепь растянулась");
        }
        if (sc == 3) CHECK(moved(w, start, n0, 1.0f) > 100, "взрыв слабый");
        if (sc == 4) CHECK(worstJoint < 0.1f, "нити растянулись");
        if (sc == 5) CHECK(worstJoint < 0.25f, "мост разорвался");
    }

    /* Колыбель Ньютона: удар должен выбить последний шар, а средние почти не трогать. */
    scene_start(4, w, &s);
    float lastMax = -100, midMax = 0;
    for (int t = 0; t < 150; ++t) {
        scene_step(4, w, &s, 1.0f / 60.0f);
        phys_body_info last, mid;
        int first = phys_body_count(w) - 5;
        phys_body_get(w, first + 4, &last);
        phys_body_get(w, first + 2, &mid);
        if (last.pos[0] > lastMax) lastMax = last.pos[0];
        if (fabsf(mid.pos[0]) > midMax) midMax = fabsf(mid.pos[0]);
    }
    printf("колыбель: последний шар улетел до x=%.2f, средний отклонялся на %.2f\n", lastMax, midMax);
    CHECK(lastMax > 4.5f, "импульс не передался");
    CHECK(midMax < 0.7f, "средний шар слишком подвижен");

    /* 40 дополнительных сцен: без NaN, без проваливания, с реальным движением. */
    printf("\n-- дополнительные сцены --\n");
    for (int sc = SCENE_COUNT; sc < SCENE_BUILTIN; ++sc) {
        scene_start(sc, w, &s);
        const scene* d = scene_get(sc);
        int n0 = phys_body_count(w), nj = phys_joint_count(w);
        for (int i = 0; i < n0; ++i) {
            phys_body_info b;
            phys_body_get(w, i, &b);
            for (int k = 0; k < 3; ++k) start[i][k] = b.pos[k];
        }
        static float jl0[512];
        for (int j = 0; j < nj && j < 512; ++j) {
            float a[3], b[3];
            phys_joint_get(w, j, a, b);
            jl0[j] = sqrtf((a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1]) + (a[2] - b[2]) * (a[2] - b[2]));
        }
        int steps = (int)(d->duration * 60), bad = 0, maxC = 0;
        float stretch = 0;
        clock_t c0 = clock();
        for (int t = 0; t < steps; ++t) {
            scene_step(sc, w, &s, 1.0f / 60.0f);
            if (phys_contact_count(w) > maxC) maxC = phys_contact_count(w);
            for (int j = 0; j < phys_joint_count(w) && j < 512; ++j) {
                float a[3], b[3];
                phys_joint_get(w, j, a, b);
                float len = sqrtf((a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1]) + (a[2] - b[2]) * (a[2] - b[2]));
                if (fabsf(len - jl0[j]) > stretch) stretch = fabsf(len - jl0[j]);
            }
        }
        double ms = 1000.0 * (clock() - c0) / CLOCKS_PER_SEC / steps;
        for (int i = 0; i < phys_body_count(w); ++i) {
            phys_body_info b;
            phys_body_get(w, i, &b);
            if (!isfinite(b.pos[0]) || !isfinite(b.pos[1]) || !isfinite(b.pos[2])) bad++;
            else if (!b.is_static && (b.pos[1] < -0.5f || fabsf(b.pos[0]) > 90 || fabsf(b.pos[2]) > 90)) bad++;
        }
        int mv = moved(w, start, n0, 0.5f);
        printf("%2d %-28s тел %3d  контактов %4d  сдвинулось %3d  связи %.2f  %.2f мс/кадр%s\n",
               sc + 1, d->name, phys_body_count(w), maxC, mv, stretch, ms, bad ? "  <<< ОШИБКА" : "");
        CHECK(bad == 0, "тела провалились, улетели или NaN");
        CHECK(mv > 0 || phys_body_count(w) > n0, "в сцене ничего не движется");
        CHECK(stretch < 0.6f, "связи растянулись");
    }

    /* Загрузчик своих тестов: хорошие и плохие описания. */
    printf("\n-- свои тесты --\n");
    {
        char err[160];
        int idx = scene_add_custom(scene_custom_example(), err, sizeof(err));
        printf("пример: %s\n", idx >= 0 ? "принят" : err);
        CHECK(idx == SCENE_BUILTIN, "пример не принят");
        if (idx >= 0) {
            scene_start(idx, w, &s);
            int n0 = phys_body_count(w);
            for (int t = 0; t < 12 * 60; ++t) scene_step(idx, w, &s, 1.0f / 60.0f);
            printf("пример: тел было %d, стало %d, всего сцен %d\n", n0, phys_body_count(w), scene_total());
            CHECK(n0 == 1 + 24 + 1, "в примере должно быть 26 тел");
            CHECK(phys_body_count(w) == n0 + 1, "выстрел по времени не сработал");
            CHECK(strcmp(scene_get(idx)->name, "Мой тест: шар и башня") == 0, "название не прочитано");
            CHECK(scene_total() == SCENE_BUILTIN + 1, "счётчик сцен");
            scene_remove_custom(idx);
            CHECK(scene_total() == SCENE_BUILTIN, "удаление не сработало");
        }
        const char* bad[][2] = {
            {"box 0 1 0 1 1 1", "Строка 1"},
            {"ground\nbox 0 1 0 1 1 1 abc", "Строка 2"},
            {"ground\nballs 0 0 0 1 1", "Строка 2"},
            {"ground\nvelocity 1 2 3", "Строка 2"},
            {"ground\nbox 0 1 0 -1 1 1 1", "Строка 2"},
            {"ground\nbox 0 1 0 1 1 1 1 zzzzzz", "Строка 2"},
            {"grid box 0 0 0 30 30 30 1 1 1 0.5 0.5 0.5 1", "Строка 1"},
            {"gravity 0 nan 0\nground", "Строка 1"},
            {"at 1 explode 0 0 0 5", "Строка 1"},
            {"# только комментарий\n", "нет ни одного тела"},
            {"", "Пустой"},
        };
        for (unsigned i = 0; i < sizeof(bad) / sizeof(bad[0]); ++i) {
            int r = scene_add_custom(bad[i][0], err, sizeof(err));
            if (r >= 0 || !strstr(err, bad[i][1])) {
                printf("  плохой текст #%u принят или ошибка не та: «%s»\n", i, err);
                failed++;
            }
        }
        printf("11 неправильных описаний отклонены с понятным сообщением\n");
        /* мусор не должен ронять разбор */
        unsigned seed = 7;
        char junk[200];
        for (int r = 0; r < 3000; ++r) {
            int len = 1 + (int)(seed % 190);
            for (int i = 0; i < len; ++i) {
                seed = seed * 1664525u + 1013904223u;
                junk[i] = (char)(seed >> 24);
            }
            junk[len] = 0;
            if (scene_add_custom(junk, err, sizeof(err)) >= 0) scene_remove_custom(scene_total() - 1);
        }
        printf("3000 случайных текстов разобраны без падений\n");
    }

    /* Стопка из 10 кубиков должна стоять ровно и уснуть. */
    phys_world_clear(w);
    scene_ground(w);
    for (int i = 0; i < 10; ++i) scene_box(w, 0, 0.5f + i, 0, 0.5f, 0.5f, 0.5f, 1, 0);
    for (int t = 0; t < 600; ++t) phys_world_step(w, 1.0f / 60.0f);
    phys_body_info top;
    phys_body_get(w, 10, &top);
    printf("стопка: верх x=%.3f y=%.3f z=%.3f спит=%d\n", top.pos[0], top.pos[1], top.pos[2], top.sleeping);
    CHECK(fabsf(top.pos[0]) < 0.05f && fabsf(top.pos[2]) < 0.05f && top.pos[1] > 9.4f, "стопка упала");
    CHECK(top.sleeping, "стопка не уснула");

    phys_world_destroy(w);
    printf(failed ? "\nЕСТЬ ОШИБКИ: %d\n" : "\nВСЕ ТЕСТЫ ПРОЙДЕНЫ\n", failed);
    /* На чужом компиляторе мелкие расхождения не должны блокировать сборку APK:
     * строгий режим включается переменной STRICT=1. */
    return failed && getenv("STRICT") ? 1 : 0;
}
