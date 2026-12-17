/* Шар-разрушитель на цепи сносит башню. */
#include "scenes.h"

static void setup(phys_world* w, scene_state* s) {
    (void)s;
    scene_ground(w);
    /* полая башня */
    for (int y = 0; y < 11; ++y) {
        for (int x = 0; x < 4; ++x) {
            for (int z = 0; z < 4; ++z) {
                if (x > 0 && x < 3 && z > 0 && z < 3) continue;
                scene_box(w, (x - 1.5f) * 0.72f, 0.35f + y * 0.7f, (z - 1.5f) * 0.72f, 0.35f,
                          0.35f, 0.35f, 0.6f, scene_palette(y));
            }
        }
    }
    /* портальный кран: две стойки по бокам и балка, шар летает между ними */
    const float ax = -1.6f, ay = 12.0f, len = 10.0f, ang = 1.25f;
    for (int k = -1; k <= 1; k += 2)
        scene_box(w, ax, 6.1f, k * 3.6f, 0.3f, 6.1f, 0.3f, 0, 0xfbbf24);
    scene_box(w, ax, 12.5f, 0, 0.3f, 0.3f, 3.9f, 0, 0xfbbf24);
    /* шар, отведённый в сторону */
    float bx = ax - len * sinf(ang), by = ay - len * cosf(ang);
    phys_body ball = scene_ball(w, bx, by, 0, 1.2f, 40.0f, 0x334155);
    phys_body_set_damping(w, ball, 0.0f, 0.3f);
    phys_add_distance_joint(w, -1, ball, ax, ay, 0, bx, by, 0, 0, 0, PHYS_JOINT_CHAIN);
}

const scene scene03_wrecking = {"Шар-разрушитель", "Тяжёлый шар на цепи сносит башню",
                                {-2.0f, 4.5f, 0}, 0.6f, 0.22f, 22, 10, setup, 0};
