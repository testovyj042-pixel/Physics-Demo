/* Крепость и взрыв в центре. */
#include "scenes.h"

static void setup(phys_world* w, scene_state* s) {
    (void)s;
    scene_ground(w);
    const float h = 0.35f;
    for (int y = 0; y < 5; ++y) {  /* стены */
        for (int i = 0; i < 7; ++i) {
            float p = (i - 3) * 0.72f;
            uint32_t c = y % 2 ? 0x94a3b8 : 0xcbd5e1;
            scene_box(w, p, h + y * 0.7f, -2.9f, h, h, h, 0.7f, c);
            scene_box(w, p, h + y * 0.7f, 2.9f, h, h, h, 0.7f, c);
            scene_box(w, -2.9f, h + y * 0.7f, p, h, h, h, 0.7f, c);
            scene_box(w, 2.9f, h + y * 0.7f, p, h, h, h, 0.7f, c);
        }
    }
    for (int sx = -1; sx <= 1; sx += 2)  /* угловые башни */
        for (int sz = -1; sz <= 1; sz += 2) {
            for (int y = 0; y < 9; ++y)
                scene_box(w, sx * 2.9f, h + y * 0.7f, sz * 2.9f, h, h, h, 0.7f, 0x64748b);
            scene_box(w, sx * 2.9f, 6.3f + 0.3f, sz * 2.9f, 0.45f, 0.3f, 0.45f, 0.5f, 0xef476f);
        }
    for (int y = 0; y < 4; ++y)  /* сокровище в центре */
        for (int i = 0; i < 4 - y; ++i)
            for (int k = 0; k < 4 - y; ++k)
                scene_box(w, (i - (3 - y) * 0.5f) * 0.62f, 0.3f + y * 0.6f,
                          (k - (3 - y) * 0.5f) * 0.62f, 0.3f, 0.3f, 0.3f, 0.4f, 0xffd166);
}

static void update(phys_world* w, scene_state* s, float dt) {
    (void)dt;
    if (s->step == 0 && s->t > 2.0f) {
        phys_explode(w, 0, 0.2f, 0, 8.0f, 9.0f);
        s->flash = 1.0f;
        s->step = 1;
    }
}

const scene scene04_explosion = {"Взрыв крепости", "Ударная волна изнутри",
                                 {0, 2.0f, 0}, 0.6f, 0.45f, 19, 8, setup, update};
