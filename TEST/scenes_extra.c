/* 40 дополнительных демонстраций. Все построены из 14 типов (K_*),
 * а параметры каждой сцены берутся из таблицы defs. */
#include <math.h>
#include "scenes.h"

#define TAU 6.2831853f
#define TILT 0.35f

enum {
    K_PYRAMID, K_TOWER, K_WALL, K_SPHERE_PYRAMID, K_SPHERE_STACK, K_RAIN, K_ROPE,
    K_NET, K_RAMP, K_RING, K_BUMPERS, K_ZEROG, K_SHOOTER, K_SEESAW
};

typedef struct {
    const char* name;
    const char* hint;
    int kind, a;      /* a — главный параметр: ярусы, количество, звенья */
    float b;          /* b — второй параметр: скорость, масса, импульс */
    float cy, dist, dur;
} ex_def;

static const ex_def defs[EXTRA_COUNT] = {
    {"Пирамида 4 яруса", "Шар сбивает пирамиду из кубиков", K_PYRAMID, 4, 14, 2.5f, 15, 14},
    {"Пирамида 6 ярусов", "Большая пирамида", K_PYRAMID, 6, 22, 3.0f, 17, 16},
    {"Пирамида 8, сильный удар", "Быстрый шар против большой пирамиды", K_PYRAMID, 8, 26, 3.5f, 19, 16},
    {"Башня 4 яруса", "Столб из кубиков 3×3", K_TOWER, 4, 14, 2.5f, 15, 14},
    {"Башня 7 ярусов", "Высокая башня падает", K_TOWER, 7, 18, 4.0f, 18, 16},
    {"Башня 10, тяжёлый шар", "Высокая башня и мощный удар", K_TOWER, 10, 20, 5.0f, 20, 18},
    {"Стена 5×5", "Шар пробивает кладку", K_WALL, 5, 16, 2.5f, 16, 14},
    {"Стена 8×8", "Большая кирпичная стена", K_WALL, 8, 20, 3.5f, 19, 16},
    {"Стена 3×3, быстро", "Маленькая стена, большая скорость", K_WALL, 3, 18, 2.0f, 13, 12},
    {"Шаровая пирамида 4", "Шары рассыпаются", K_SPHERE_PYRAMID, 4, 14, 2.5f, 15, 14},
    {"Шаровая пирамида 6", "Шары катятся вниз", K_SPHERE_PYRAMID, 6, 16, 3.0f, 17, 16},
    {"Шаровая пирамида 8", "Большая россыпь шаров", K_SPHERE_PYRAMID, 8, 22, 3.5f, 19, 16},
    {"Столб из 8 шаров", "Шар сбивает столб", K_SPHERE_STACK, 8, 16, 3.0f, 16, 14},
    {"Столб из 14 шаров", "Высокий столб из шаров", K_SPHERE_STACK, 14, 22, 5.0f, 20, 16},
    {"Дождь из кубиков и шаров", "Тела падают на кучу", K_RAIN, 40, 0, 2.5f, 15, 14},
    {"Ливень 120", "Много тел падает сверху", K_RAIN, 120, 0, 3.0f, 17, 18},
    {"Мягкий дождь 30", "Немного тел, спокойное падение", K_RAIN, 30, 0, 2.5f, 14, 12},
    {"Цепь 6 звеньев", "Маятник на цепочке", K_ROPE, 6, 8, 2.5f, 12, 12},
    {"Цепь 12 звеньев", "Длинная цепь с тяжёлым концом", K_ROPE, 12, 10, 3.0f, 14, 14},
    {"Цепь 20 звеньев", "Очень длинный маятник", K_ROPE, 20, 14, 4.0f, 18, 16},
    {"Сетка 6×6", "Мяч падает на сетку", K_NET, 6, 5, 3.0f, 12, 12},
    {"Сетка 9×9", "Тяжёлый шар рвёт сетку", K_NET, 9, 10, 4.0f, 14, 14},
    {"Сетка 12×12", "Очень большая сетка", K_NET, 12, 30, 4.5f, 16, 16},
    {"Скат с кубиками 5", "Кубики скатываются вниз", K_RAMP, 5, 1, 1.5f, 11, 12},
    {"Скат с кубиками 8", "Много кубиков на склоне", K_RAMP, 8, 1, 2.0f, 13, 14},
    {"Скат с кубиками 10", "Склон и тяжёлый шар", K_RAMP, 10, 2, 2.0f, 14, 14},
    {"Кольцо, слабый взрыв", "Взрыв в центре кольца", K_RING, 12, 6, 1.0f, 10, 12},
    {"Кольцо, сильный взрыв", "Кубики разлетаются", K_RING, 16, 20, 1.0f, 11, 12},
    {"Кольцо из 24 блоков", "Большое кольцо", K_RING, 24, 35, 1.0f, 13, 14},
    {"Арена с 12 бамперами", "Шары прыгают без потерь", K_BUMPERS, 12, 8, 1.0f, 11, 16},
    {"Арена с 30 шарами", "Много отскакивающих шаров", K_BUMPERS, 30, 12, 1.0f, 12, 18},
    {"Кубики в невесомости", "Гравитация включится через 4 с", K_ZEROG, 30, 4, 1.5f, 13, 14},
    {"Хаос в невесомости", "Много тел без гравитации", K_ZEROG, 40, 12, 1.5f, 14, 14},
    {"Стрельба по стене 4×4", "Шары летят по очереди", K_SHOOTER, 6, 16, 1.5f, 13, 14},
    {"Залп из пушки", "Много выстрелов подряд", K_SHOOTER, 12, 26, 1.5f, 14, 18},
    {"Весы на 4 шара", "Шары перевешивают груз", K_SEESAW, 4, 10, 1.5f, 11, 14},
    {"Весы с тяжёлым грузом", "Тяжёлый шар против мелочи", K_SEESAW, 8, 40, 1.5f, 13, 14},
    {"Пирамида 3, быстро", "Маленькая пирамида", K_PYRAMID, 3, 18, 2.0f, 12, 12},
    {"Башня 5, без потерь", "Средняя башня", K_TOWER, 5, 20, 3.0f, 15, 14},
    {"Стена 4×4, медленно", "Кирпичи падают по одному", K_WALL, 4, 6, 2.0f, 12, 14},
};


static const ex_def* def(const scene_state* s) { return &defs[s->index - SCENE_COUNT]; }

/* Шар для удара: летит слева направо в начале сцены. */
static void launcher(phys_world* w, scene_state* s) {
    s->ids[0] = scene_ball(w, -11.0f, 1.2f, 0, 0.9f, 20.0f + def(s)->b * 2.0f, 0xf1f5f9);
    phys_body_set_damping(w, s->ids[0], 0.5f, 0.8f);   /* сопротивление качению */
    s->n = 1;
}

static void setup(phys_world* w, scene_state* s) {
    const ex_def* d = def(s);
    const int a = d->a;
    scene_ground(w);
    switch (d->kind) {
    case K_PYRAMID:
        for (int y = 0; y < a; ++y)
            for (int x = 0; x < a - y; ++x)
                for (int z = 0; z < a - y; ++z)
                    scene_box(w, (x - (a - y - 1) * 0.5f) * 1.02f, 0.5f + y * 1.0f,
                              (z - (a - y - 1) * 0.5f) * 1.02f, 0.5f, 0.5f, 0.5f, 1.0f,
                              scene_palette(y));
        launcher(w, s);
        break;
    case K_TOWER:
        for (int y = 0; y < a; ++y)
            for (int x = 0; x < 3; ++x)
                for (int z = 0; z < 3; ++z)
                    scene_box(w, (x - 1) * 1.02f, 0.5f + y * 1.0f, (z - 1) * 1.02f,
                              0.5f, 0.5f, 0.5f, 1.0f, scene_palette(y));
        launcher(w, s);
        break;
    case K_WALL:
        for (int y = 0; y < a; ++y)
            for (int x = 0; x < a; ++x)
                scene_box(w, (x - (a - 1) * 0.5f) * 1.02f, 0.5f + y * 1.0f, 0,
                          0.5f, 0.5f, 0.5f, 1.0f, scene_palette(y));
        launcher(w, s);
        break;
    case K_SPHERE_PYRAMID:
        for (int y = 0; y < a; ++y)
            for (int x = 0; x < a - y; ++x)
                for (int z = 0; z < a - y; ++z)
                    phys_body_set_damping(w, scene_ball(w, (x - (a - y - 1) * 0.5f) * 1.02f,
                        0.5f + y * 1.0f, (z - (a - y - 1) * 0.5f) * 1.02f, 0.5f, 1.0f,
                        scene_palette(y)), 0.6f, 0.8f);
        launcher(w, s);
        break;
    case K_SPHERE_STACK:
        for (int y = 0; y < a; ++y)
            phys_body_set_damping(w, scene_ball(w, 0, 0.5f + y * 1.02f, 0, 0.5f, 1.0f,
                                                scene_palette(y)), 0.6f, 0.8f);
        launcher(w, s);
        break;
    case K_RAIN:
        for (int x = 0; x < 3; ++x)
            for (int z = 0; z < 3; ++z)
                scene_box(w, (x - 1) * 1.02f, 0.5f, (z - 1) * 1.02f, 0.5f, 0.5f, 0.5f, 1.0f,
                          0x94a3b8);
        break;
    case K_ROPE: {
        float px = 0, py = 10, pz = 0;     /* предыдущая точка; сначала — крепление */
        phys_body prev = -1;
        const float th = 1.2f;             /* начальный угол отклонения */
        for (int i = 0; i < a; ++i) {
            float L = (i + 1) * 0.5f;
            float x = -sinf(th) * L, y = 10.0f - cosf(th) * L;
            int last = i == a - 1;
            phys_body b = scene_ball(w, x, y, 0, last ? 0.5f : 0.22f, last ? d->b : 1.0f,
                                     scene_palette(i));
            phys_add_distance_joint(w, prev, b, px, py, pz, x, y, 0, 0, 0, PHYS_JOINT_ROD);
            prev = b;
            px = x;
            py = y;
        }
        break;
    }
    case K_NET: {
        static int net[12][12];
        const float g = 0.5f;
        for (int j = 0; j < a; ++j)
            for (int i = 0; i < a; ++i) {
                float x = (i - (a - 1) * 0.5f) * g, y = 8.0f - j * g;
                net[j][i] = scene_ball(w, x, y, 0, 0.18f, 0.3f, scene_palette(j));
                if (j == 0) phys_add_ball_joint(w, net[j][i], -1, x, y, 0, PHYS_JOINT_HIDDEN);
                if (i > 0)
                    phys_add_distance_joint(w, net[j][i - 1], net[j][i], x - g, y, 0, x, y, 0,
                                            0, 0, PHYS_JOINT_ROD);
                if (j > 0)
                    phys_add_distance_joint(w, net[j - 1][i], net[j][i], x, y + g, 0, x, y, 0,
                                            0, 0, PHYS_JOINT_ROD);
            }
        phys_body ball = scene_ball(w, 0, 8.0f - (a - 1) * 0.25f, -2.5f, 0.5f, d->b, 0xef476f);
        phys_body_set_velocity(w, ball, 0, 0, 6.0f);
        break;
    }
    case K_RAMP: {
        phys_body r = scene_box(w, 0, 2.3f, 0, 6.0f, 0.15f, 2.0f, 0, 0x64748b);
        phys_body_set_rotation(w, r, 0, 0, 1, -TILT);
        phys_body_set_material(w, r, 0.15f, 0.0f);   /* скользкий скат */
        for (int i = 0; i < a; ++i) {
            float x = -5.0f + i * 1.0f, y = 2.3f - x * tanf(TILT) + 0.55f;
            phys_body b = scene_box(w, x, y, 0, 0.35f, 0.35f, 0.35f, 1.0f, scene_palette(i));
            phys_body_set_rotation(w, b, 0, 0, 1, -TILT);
            phys_body_set_material(w, b, 0.15f, 0.1f);
        }
        s->ids[0] = scene_ball(w, -5.0f, 8.0f, 0, 0.5f, d->b * 3, 0xf1f5f9);
        s->n = 1;
        break;
    }
    case K_RING:
        for (int i = 0; i < a; ++i) {
            float th = TAU * i / a;
            phys_body b = scene_box(w, 4.0f * cosf(th), 0.8f, 4.0f * sinf(th), 0.5f, 0.8f, 0.2f,
                                    1.0f, scene_palette(i));
            phys_body_set_rotation(w, b, 0, 1, 0, -(th + 1.5708f));
        }
        break;
    case K_BUMPERS:
        phys_body lid = scene_box(w, 0, 3.3f, 0, 7.3f, 0.1f, 7.3f, 0, 0x000000);
        phys_body_set_flags(w, lid, PHYS_HIDDEN);   /* невидимая крышка, шары не вылетают */
        scene_box(w, 0, 1.5f, -7, 7.0f, 1.5f, 0.3f, 0, 0x334155);
        scene_box(w, 0, 1.5f, 7, 7.0f, 1.5f, 0.3f, 0, 0x334155);
        scene_box(w, -7, 1.5f, 0, 0.3f, 1.5f, 7.0f, 0, 0x334155);
        scene_box(w, 7, 1.5f, 0, 0.3f, 1.5f, 7.0f, 0, 0x334155);
        for (int i = 0; i < a; ++i) {
            phys_body b = scene_ball(w, (scene_rand(s) - 0.5f) * 8, 1.5f,
                                     (scene_rand(s) - 0.5f) * 8, 0.4f, 1.0f, scene_palette(i));
            phys_body_set_material(w, b, 0.1f, 0.92f);   /* почти упругий отскок */
            phys_body_set_damping(w, b, 0.0f, 0.1f);
            phys_body_set_velocity(w, b, (scene_rand(s) - 0.5f) * 2 * d->b, 0,
                                   (scene_rand(s) - 0.5f) * 2 * d->b);
        }
        break;
    case K_ZEROG:
        phys_world_set_gravity(w, 0, 0, 0);
        for (int i = 0; i < a; ++i) {
            phys_body b = scene_box(w, (scene_rand(s) - 0.5f) * 6, 2.0f + scene_rand(s) * 3,
                                    (scene_rand(s) - 0.5f) * 6, 0.3f, 0.3f, 0.3f, 1.0f,
                                    scene_palette(i));
            phys_body_set_velocity(w, b, (scene_rand(s) - 0.5f) * 2 * d->b,
                                   (scene_rand(s) - 0.5f) * 2 * d->b,
                                   (scene_rand(s) - 0.5f) * 2 * d->b);
        }
        break;
    case K_SHOOTER:
        for (int y = 0; y < 4; ++y)
            for (int z = 0; z < 4; ++z)
                scene_box(w, 3.0f, 0.5f + y * 1.02f, (z - 1.5f) * 1.02f, 0.5f, 0.5f, 0.5f,
                          1.0f, scene_palette(y));
        break;
    case K_SEESAW: {
        phys_body board = scene_box(w, 0, 1.0f, 0, 5.0f, 0.2f, 1.0f, 5.0f, 0x94a3b8);
        phys_add_ball_joint(w, board, -1, 0, 1.0f, 0, PHYS_JOINT_HIDDEN);
        for (int i = 0; i < a; ++i)
            scene_ball(w, -4.2f + (i % 3) * 0.7f, 3.0f + (i / 3) * 0.9f, (i % 2) * 0.3f - 0.15f,
                       0.3f, 1.0f, scene_palette(i));
        scene_ball(w, 3.5f, 4.5f, 0, 0.6f, d->b, 0xef476f);
        break;
    }
    }
}

static void update(phys_world* w, scene_state* s, float dt) {
    (void)dt;
    const ex_def* d = def(s);
    switch (d->kind) {
    case K_PYRAMID: case K_TOWER: case K_WALL: case K_SPHERE_PYRAMID: case K_SPHERE_STACK:
        if (s->step == 0 && s->t > 1.5f) {
            phys_body_set_velocity(w, s->ids[0], d->b, 0.6f, 0);
            s->step = 1;
        }
        break;
    case K_RAIN:
        if (s->step < d->a && s->t > 0.5f + s->step * 0.08f) {
            float x = (scene_rand(s) - 0.5f) * 4.0f, z = (scene_rand(s) - 0.5f) * 4.0f;
            if (s->step % 2)
                scene_ball(w, x, 12.0f, z, 0.4f, 1.0f, scene_palette(s->step));
            else
                scene_box(w, x, 12.0f, z, 0.4f, 0.4f, 0.4f, 1.0f, scene_palette(s->step));
            s->step++;
        }
        break;
    case K_RING:
        if (s->step == 0 && s->t > 1.5f) {
            phys_explode(w, 0, 0.3f, 0, 9.0f, d->b);
            s->step = 1;
        }
        break;
    case K_ZEROG:
        if (s->step == 0 && s->t > 4.0f) {
            phys_world_set_gravity(w, 0, -9.81f, 0);
            s->step = 1;
        }
        break;
    case K_SHOOTER:
        if (s->step < d->a && s->t > 1.0f + s->step * 1.1f) {
            int id = scene_ball(w, -12.0f, 1.0f, (scene_rand(s) - 0.5f) * 2.5f, 0.45f, 3.0f,
                                0xfbbf24);
            phys_body_set_damping(w, id, 0.5f, 0.8f);
            phys_body_set_velocity(w, id, d->b, 0.4f, 0);
            s->step++;
        }
        break;
    default:
        break;
    }
}

void extra_build(scene* out) {
    for (int i = 0; i < EXTRA_COUNT; ++i) {
        const ex_def* d = &defs[i];
        out[i].name = d->name;
        out[i].hint = d->hint;
        out[i].target[0] = 0;
        out[i].target[1] = d->cy;
        out[i].target[2] = 0;
        out[i].yaw = 0.3f + (i % 5) * 0.25f;
        out[i].pitch = d->kind == K_BUMPERS ? 1.0f : 0.28f;   /* арену смотрим сверху */
        out[i].dist = d->dist;
        out[i].duration = d->dur;
        out[i].setup = setup;
        out[i].update = update;
    }
}
