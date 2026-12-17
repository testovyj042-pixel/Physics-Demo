/* Вихрь поднимает кубики в воздух. */
#include "scenes.h"

static void setup(phys_world* w, scene_state* s) {
    scene_ground(w);
    for (int i = 0; i < 170; ++i) {
        float a = scene_rand(s) * 6.283f, r = 1.0f + scene_rand(s) * 6.0f;
        float h = 0.16f + scene_rand(s) * 0.14f;
        phys_body b = scene_box(w, r * cosf(a), h + scene_rand(s) * 1.5f, r * sinf(a), h, h, h,
                                h * 1.5f, scene_palette(i));
        if (s->n < SCENE_IDS) s->ids[s->n++] = b;
    }
}

static void update(phys_world* w, scene_state* s, float dt) {
    (void)dt;
    if (s->t < 1.0f || s->t > 11.0f) return;  /* потом вихрь стихает */
    float cx = 2.0f * sinf(s->t * 0.7f), cz = 2.0f * sinf(s->t * 0.45f);
    for (int i = 0; i < s->n; ++i) {
        phys_body_info b;
        phys_body_get(w, s->ids[i], &b);
        float dx = b.pos[0] - cx, dz = b.pos[2] - cz;
        float r = sqrtf(dx * dx + dz * dz) + 0.001f;
        if (r > 9.0f) continue;
        float nx = dx / r, nz = dz / r, mass = b.half[0] * 1.5f, y = b.pos[1];
        float want_r = 1.0f + y * 0.35f;               /* воронка расширяется кверху */
        float spin = 9.0f, lift = y < 8.0f ? 2.6f : -0.5f;
        float tx = -nz * spin - nx * (r - want_r) * 2.5f;
        float tz = nx * spin - nz * (r - want_r) * 2.5f;
        phys_body_apply_force(w, s->ids[i], (tx - b.vel[0]) * mass * 2.5f,
                              (lift - b.vel[1]) * mass * 2.0f + 9.81f * mass,
                              (tz - b.vel[2]) * mass * 2.5f);
    }
}

const scene scene09_tornado = {"Торнадо", "Силовое поле закручивает кубики",
                               {0, 3.5f, 0}, 0.5f, 0.35f, 22, 14, setup, update};
