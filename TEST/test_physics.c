/* Автотесты без графики: прогоняют все 10 сцен и проверяют физику. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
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
    return failed ? 1 : 0;
}
