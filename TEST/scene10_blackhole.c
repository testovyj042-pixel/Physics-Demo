/* Невесомость, чёрная дыра и сверхновая. */
#include "scenes.h"

#define CY 6.0f

static void setup(phys_world* w, scene_state* s) {
    phys_world_set_gravity(w, 0, 0, 0);
    s->ids[SCENE_IDS - 1] = scene_ball(w, 0, CY, 0, 1.0f, 0, 0x0b0b12);
    for (int i = 0; i < 200; ++i) {
        float a = scene_rand(s) * 6.283f, r = 3.5f + scene_rand(s) * 5.5f;
        float y = CY + (scene_rand(s) - 0.5f) * 1.6f;
        phys_body b = scene_box(w, r * cosf(a), y, r * sinf(a), 0.17f, 0.17f, 0.17f, 0.2f,
                                scene_palette((int)r));
        float v = sqrtf(45.0f / r);  /* почти круговая орбита */
        phys_body_set_velocity(w, b, -sinf(a) * v, 0, cosf(a) * v);
        phys_body_set_damping(w, b, 0.0f, 0.0f);
        if (s->n < SCENE_IDS - 1) s->ids[s->n++] = b;
    }
}

static void update(phys_world* w, scene_state* s, float dt) {
    (void)dt;
    if (s->t > 11.0f) {
        if (s->step == 0) { /* сверхновая */
            phys_explode(w, 0, CY, 0, 14.0f, 5.0f);
            s->flash = 1.0f;
            s->step = 1;
        }
        return;
    }
    float g = 45.0f + (s->t > 4.0f ? (s->t - 4.0f) * 14.0f : 0.0f); /* дыра растёт */
    for (int i = 0; i < s->n; ++i) {
        phys_body_info b;
        phys_body_get(w, s->ids[i], &b);
        float dx = -b.pos[0], dy = CY - b.pos[1], dz = -b.pos[2];
        float r2 = dx * dx + dy * dy + dz * dz + 0.5f;
        float r = sqrtf(r2), m = 0.2f;
        float f = g * m / (r2 * r);
        float drag = s->t > 4.0f ? 0.25f * m : 0.0f; /* орбиты начинают падать */
        phys_body_apply_force(w, s->ids[i], dx * f - b.vel[0] * drag, dy * f - b.vel[1] * drag,
                              dz * f - b.vel[2] * drag);
    }
}

const scene scene10_blackhole = {"Чёрная дыра", "Орбиты, падение и сверхновая",
                                 {0, CY, 0}, 0.4f, 0.55f, 23, 15, setup, update};
