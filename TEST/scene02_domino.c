/* Домино по спирали. */
#include "scenes.h"

static void setup(phys_world* w, scene_state* s) {
    scene_ground(w);
    float a = 0, r = 9.0f;
    float x0 = 0, z0 = 0, dx = 0, dz = 0;
    for (int i = 0; i < 105 && r > 1.6f; ++i) {
        float x = r * cosf(a), z = r * sinf(a);
        float na = a + 0.62f / r, nr = r - 0.62f / r * 0.27f;
        float tx = nr * cosf(na) - x, tz = nr * sinf(na) - z;
        float len = sqrtf(tx * tx + tz * tz);
        tx /= len;
        tz /= len;
        phys_body b = scene_box(w, x, 0.6f, z, 0.3f, 0.6f, 0.07f, 0.5f, scene_palette(i / 4));
        phys_body_set_rotation(w, b, 0, 1, 0, atan2f(tx, tz));
        if (i == 0) {
            x0 = x; z0 = z; dx = tx; dz = tz;
        }
        a = na;
        r = nr;
    }
    s->ids[0] = scene_ball(w, x0 - dx * 2.5f, 0.45f, z0 - dz * 2.5f, 0.45f, 1.5f, 0xf1f5f9);
    s->ids[1] = (int)(dx * 1000);
    s->ids[2] = (int)(dz * 1000);
}

static void update(phys_world* w, scene_state* s, float dt) {
    (void)dt;
    if (s->step == 0 && s->t > 1.0f) {
        phys_body_set_velocity(w, s->ids[0], s->ids[1] * 0.006f, 0, s->ids[2] * 0.006f);
        s->step = 1;
    }
}

const scene scene02_domino = {"Домино: спираль", "Цепная реакция из костяшек",
                              {0, 0, 0}, 0.3f, 0.85f, 25, 23, setup, update};
