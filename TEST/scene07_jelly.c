/* Желе: мягкие тела из шариков и пружин. */
#include "scenes.h"

#define N 4

static void jelly(phys_world* w, float cx, float cy, float cz, uint32_t color, int group) {
    int id[N][N][N];
    const float d = 0.5f;
    for (int x = 0; x < N; ++x)
        for (int y = 0; y < N; ++y)
            for (int z = 0; z < N; ++z) {
                id[x][y][z] = scene_ball(w, cx + (x - 1.5f) * d, cy + (y - 1.5f) * d,
                                         cz + (z - 1.5f) * d, 0.27f, 0.15f, color);
                phys_body_set_group(w, id[x][y][z], group);
                phys_body_set_material(w, id[x][y][z], 0.7f, 0.2f);
            }
    /* пружины ко всем соседям, включая диагональных */
    for (int a = 0; a < N * N * N; ++a)
        for (int b = a + 1; b < N * N * N; ++b) {
            int ax = a / (N * N), ay = a / N % N, az = a % N;
            int bx = b / (N * N), by = b / N % N, bz = b % N;
            int dx = bx - ax, dy = by - ay, dz = bz - az;
            if (dx * dx > 1 || dy * dy > 1 || dz * dz > 1) continue;
            float pa[3] = {cx + (ax - 1.5f) * d, cy + (ay - 1.5f) * d, cz + (az - 1.5f) * d};
            int style = dx * dx + dy * dy + dz * dz == 1 ? PHYS_JOINT_ROD : PHYS_JOINT_HIDDEN;
            phys_add_distance_joint(w, id[ax][ay][az], id[bx][by][bz], pa[0], pa[1], pa[2],
                                    pa[0] + dx * d, pa[1] + dy * d, pa[2] + dz * d, 7.0f, 0.35f,
                                    style);
        }
}

static void setup(phys_world* w, scene_state* s) {
    (void)s;
    scene_ground(w);
    phys_body r1 = scene_box(w, -1.6f, 3.4f, 0, 2.2f, 0.15f, 2.0f, 0, 0x475569);
    phys_body_set_rotation(w, r1, 0, 0, 1, -0.42f);
    phys_body r2 = scene_box(w, 2.6f, 1.3f, 0, 2.0f, 0.15f, 2.0f, 0, 0x475569);
    phys_body_set_rotation(w, r2, 0, 0, 1, 0.38f);
    jelly(w, -2.0f, 6.5f, 0, 0x06d6a0, 1);
    jelly(w, -2.2f, 10.0f, 0.3f, 0xef476f, 2);
}

const scene scene07_jelly = {"Желе: мягкие тела", "Шарики, связанные пружинами",
                             {0, 2.8f, 0}, 0.3f, 0.25f, 15, 10, setup, 0};
