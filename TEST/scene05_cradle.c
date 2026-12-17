/* Колыбель Ньютона: сохранение импульса. */
#include "scenes.h"

static void setup(phys_world* w, scene_state* s) {
    (void)s;
    scene_ground(w);
    const float r = 0.6f, step = 2 * r + 0.028f, top = 7.0f, low = 2.0f;
    for (int i = -1; i <= 1; i += 2) { /* рама */
        scene_box(w, 0, top + 0.15f, i * 2.0f, 5.0f, 0.15f, 0.15f, 0, 0x8b5e34);
        for (int k = -1; k <= 1; k += 2)
            scene_box(w, k * 4.85f, top * 0.5f, i * 2.0f, 0.15f, top * 0.5f, 0.15f, 0, 0x8b5e34);
    }
    for (int i = 0; i < 5; ++i) {
        float x = (i - 2) * step, bx = x, by = low;
        if (i == 0) { /* первый шар отведён */
            float a = 0.85f, len = top - low;
            bx = x - len * sinf(a);
            by = top - len * cosf(a);
        }
        phys_body b = scene_ball(w, bx, by, 0, r, 2.0f, 0xe2e8f0);
        phys_body_set_material(w, b, 0.0f, 1.0f);
        phys_body_set_damping(w, b, 0.0f, 0.3f);
        for (int k = -1; k <= 1; k += 2) /* две нити, чтобы шар качался в одной плоскости */
            phys_add_distance_joint(w, -1, b, x, top, k * 2.0f, bx, by, 0, 0, 0,
                                    PHYS_JOINT_ROD);
    }
}

const scene scene05_cradle = {"Колыбель Ньютона", "Импульс передаётся через шары",
                              {0, 3.5f, 0}, 0.25f, 0.12f, 15, 12, setup, 0};
