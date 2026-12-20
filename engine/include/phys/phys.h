/*
 * phys — маленький 3D-движок физики твёрдых тел.
 * Ядро написано на C++, это публичный интерфейс на чистом C.
 */
#ifndef PHYS_H
#define PHYS_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct phys_world phys_world;
typedef int phys_body;            /* индекс тела, -1 = "мир" (неподвижная точка) */

typedef enum { PHYS_SPHERE = 0, PHYS_BOX = 1 } phys_shape;

enum { PHYS_HIDDEN = 1, PHYS_GROUND = 2 };                 /* флаги отрисовки тела */
enum { PHYS_JOINT_HIDDEN = 0, PHYS_JOINT_ROD = 1, PHYS_JOINT_CHAIN = 2 };

typedef struct {
    float pos[3];
    float rot[4];        /* кватернион x, y, z, w */
    float half[3];       /* половины сторон (для шара — радиус трижды) */
    float vel[3];
    int shape;
    int flags;
    int sleeping;
    int is_static;
    uint32_t color;      /* 0xRRGGBB */
} phys_body_info;

phys_world* phys_world_create(void);
void phys_world_destroy(phys_world* w);
void phys_world_clear(phys_world* w);
void phys_world_set_gravity(phys_world* w, float x, float y, float z);
void phys_world_get_gravity(const phys_world* w, float out[3]);
/* Один шаг симуляции; внутри он делится на 4 подшага. */
void phys_world_step(phys_world* w, float dt);

/* mass = 0 — тело статичное. half — половины сторон. */
phys_body phys_add_box(phys_world* w, float x, float y, float z,
                       float hx, float hy, float hz, float mass);
phys_body phys_add_sphere(phys_world* w, float x, float y, float z,
                          float radius, float mass);

void phys_body_set_position(phys_world* w, phys_body b, float x, float y, float z);
void phys_body_set_rotation(phys_world* w, phys_body b, float ax, float ay, float az, float angle);
void phys_body_set_velocity(phys_world* w, phys_body b, float x, float y, float z);
void phys_body_set_angular_velocity(phys_world* w, phys_body b, float x, float y, float z);
void phys_body_set_material(phys_world* w, phys_body b, float friction, float restitution);
void phys_body_set_damping(phys_world* w, phys_body b, float linear, float angular);
void phys_body_set_color(phys_world* w, phys_body b, uint32_t rgb);
void phys_body_set_flags(phys_world* w, phys_body b, int flags);
/* Тела с одинаковой ненулевой группой не сталкиваются друг с другом. */
void phys_body_set_group(phys_world* w, phys_body b, int group);
void phys_body_apply_impulse(phys_world* w, phys_body b, float x, float y, float z);
/* Сила действует в течение следующего шага. */
void phys_body_apply_force(phys_world* w, phys_body b, float x, float y, float z);
void phys_explode(phys_world* w, float x, float y, float z, float radius, float impulse);

/* Шарнир в мировой точке. b = -1 — крепление к миру. */
int phys_add_ball_joint(phys_world* w, phys_body a, phys_body b,
                        float x, float y, float z, int style);
/* Связь на расстоянии. hz = 0 — жёсткая, hz > 0 — пружина. */
int phys_add_distance_joint(phys_world* w, phys_body a, phys_body b,
                            float ax, float ay, float az,
                            float bx, float by, float bz,
                            float hz, float damping_ratio, int style);

int phys_body_count(const phys_world* w);
void phys_body_get(const phys_world* w, phys_body b, phys_body_info* out);
int phys_joint_count(const phys_world* w);
/* Концы связи в мировых координатах; возвращает стиль отрисовки. */
int phys_joint_get(const phys_world* w, int j, float a[3], float b[3]);
int phys_contact_count(const phys_world* w);

#ifdef __cplusplus
}
#endif
#endif
