/* Доска Гальтона: случайные отскоки складываются в "колокол". */
#include "scenes.h"

#define BALLS 200

static void setup(phys_world* w, scene_state* s) {
    (void)s;
    scene_ground(w);
    for (int row = 0; row < 8; ++row)
        for (int i = 0; i <= row + 2; ++i) {
            float x = (i - (row + 2) * 0.5f) * 0.8f;
            scene_ball(w, x, 10.4f - row * 0.68f, 0, 0.09f, 0, 0xfbbf24);
        }
    for (int i = 1; i < 13; ++i) /* перегородки лунок */
        scene_box(w, (i - 6.5f) * 0.8f, 2.1f, 0, 0.03f, 2.1f, 0.3f, 0, 0x94a3b8);
    for (int k = -1; k <= 1; k += 2) /* боковые стенки во всю высоту */
        scene_box(w, k * 5.25f, 6.0f, 0, 0.06f, 6.0f, 0.3f, 0, 0x94a3b8);
    scene_box(w, 0, 6.0f, -0.36f, 5.8f, 6.0f, 0.06f, 0, 0x1e293b); /* задняя стенка */
    phys_body glass = scene_box(w, 0, 6.0f, 0.36f, 5.8f, 6.0f, 0.06f, 0, 0x000000);
    phys_body_set_flags(w, glass, PHYS_HIDDEN);
}

static void update(phys_world* w, scene_state* s, float dt) {
    (void)dt;
    /* Гасим боковую скорость в зоне штырьков, как в настоящей тесной доске:
     * иначе шарики пролетают по диагонали сразу через несколько рядов. */
    for (int i = 0; i < s->n; ++i) {
        phys_body_info b;
        phys_body_get(w, s->ids[i], &b);
        if (b.pos[1] > 4.4f) phys_body_apply_force(w, s->ids[i], -b.vel[0] * 0.1f * 4.0f, 0, 0);
    }
    while (s->step < BALLS && s->t > 0.5f + s->step * 0.06f) {
        float x = (scene_rand(s) - 0.5f) * 0.12f;
        phys_body b = scene_ball(w, x, 11.4f, 0, 0.12f, 0.1f, scene_palette(s->step / 20));
        phys_body_set_material(w, b, 0.2f, 0.25f);
        s->ids[s->n++] = b;
        s->step++;
    }
}

const scene scene08_galton = {"Доска Гальтона", "Шарики складываются в колокол Гаусса",
                              {0, 6.0f, 0}, 0.0f, 0.02f, 19, 17, setup, update};
