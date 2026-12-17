/* Подвесной мост на шарнирах прогибается под грузом. */
#include "scenes.h"

#define PLANKS 18

static void setup(phys_world* w, scene_state* s) {
    (void)s;
    scene_ground(w);
    for (int k = -1; k <= 1; k += 2) { /* опоры; доски с ними не сталкиваются */
        int p = scene_box(w, k * 9.75f, 2.0f, 0, 1.5f, 2.0f, 2.0f, 0, 0x78716c);
        phys_body_set_group(w, p, 1);
    }
    /* Доски лежат по провисающей дуге: у туго натянутой цепи натяжение было бы
     * бесконечным, поэтому мосту нужна "слабина". */
    const float x0 = -8.25f, x1 = 8.25f, y0 = 3.85f, sag = 1.3f;
    int prev = -1;
    float px = x0, py = y0;
    for (int i = 0; i < PLANKS; ++i) {
        float u = (float)(i + 1) / PLANKS;
        float nx = x0 + (x1 - x0) * u, ny = y0 - sag * 4.0f * u * (1.0f - u);
        float len = sqrtf((nx - px) * (nx - px) + (ny - py) * (ny - py));
        int p = scene_box(w, (px + nx) * 0.5f, (py + ny) * 0.5f, 0, len * 0.5f - 0.02f, 0.12f,
                          1.4f, 2.0f, i % 2 ? 0xb45309 : 0xd97706);
        phys_body_set_rotation(w, p, 0, 0, 1, atan2f(ny - py, nx - px));
        phys_body_set_damping(w, p, 0.3f, 0.5f);
        phys_body_set_group(w, p, 1);
        for (int k = -1; k <= 1; k += 2)
            phys_add_ball_joint(w, prev, p, px, py, k * 1.2f, PHYS_JOINT_HIDDEN);
        prev = p;
        px = nx;
        py = ny;
    }
    for (int k = -1; k <= 1; k += 2)
        phys_add_ball_joint(w, prev, -1, px, py, k * 1.2f, PHYS_JOINT_HIDDEN);
}

static void update(phys_world* w, scene_state* s, float dt) {
    (void)dt;
    if (s->t < 1.0f + s->step * 0.35f || s->step >= 26) return;
    float x = (scene_rand(s) - 0.5f) * 10.0f, z = (scene_rand(s) - 0.5f) * 1.4f;
    if (s->step == 25)
        scene_ball(w, 0, 10.0f, 0, 1.0f, 8.0f, 0x334155); /* финальный тяжёлый шар */
    else if (s->step % 3 == 0)
        scene_ball(w, x, 7.5f, z, 0.4f, 0.8f, scene_palette(s->step));
    else
        scene_box(w, x, 7.5f, z, 0.35f, 0.35f, 0.35f, 0.6f, scene_palette(s->step));
    s->step++;
}

const scene scene06_bridge = {"Подвесной мост", "Шарниры держат груз",
                              {0, 3.0f, 0}, 0.35f, 0.3f, 21, 13, setup, update};
