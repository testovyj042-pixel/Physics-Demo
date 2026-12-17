/* Главная сцена: шар влетает в стену из кубиков. */
#include "scenes.h"

static void setup(phys_world* w, scene_state* s) {
    scene_ground(w);
    for (int y = 0; y < 8; ++y) {
        float shift = (y % 2) ? 0.17f : -0.17f;  /* кладка вразбежку; свес меньше половины кубика */
        for (int x = 0; x < 10; ++x)
            scene_box(w, (x - 4.5f) * 0.84f + shift, 0.4f + y * 0.8f, 0, 0.41f, 0.4f, 0.4f,
                      1.0f, scene_palette(y));
    }
    s->ids[0] = scene_ball(w, 0, 2.2f, 16, 1.0f, 25.0f, 0xf1f5f9);
    phys_body_set_position(w, s->ids[0], 0, 1.0f, 16);
}

static void update(phys_world* w, scene_state* s, float dt) {
    (void)dt;
    if (s->step == 0 && s->t > 1.0f) {
        phys_body_set_velocity(w, s->ids[0], 0, 6.0f, -24.0f);
        s->step = 1;
    }
}

const scene scene01_smash = {"Таран: шар против стены", "Шар разбивает стену из кубиков",
                             {0, 2.2f, 0}, 0.85f, 0.28f, 17, 9, setup, update};
