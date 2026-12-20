/* 10 демонстраций движка. Каждая — отдельный файл sceneNN_*.c */
#ifndef SCENES_H
#define SCENES_H

#include <math.h>
#include "phys/phys.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SCENE_COUNT 10      /* первые 10 — "классика" */
#define EXTRA_COUNT 40      /* ещё 40 в scenes_extra.c */
#define SCENE_BUILTIN 50
#define CUSTOM_MAX 24       /* сколько своих тестов можно добавить */
#define SCENE_IDS 256

typedef struct {
    float t;              /* время сцены, с */
    int step;             /* счётчик событий сцены */
    int ids[SCENE_IDS];   /* тела, которыми управляет сцена */
    int n;
    float flash;          /* вспышка на экране 0..1 (для взрывов) */
    unsigned rng;
    int index;            /* номер сцены в общем списке */
} scene_state;

typedef struct {
    const char* name;
    const char* hint;
    float target[3];      /* куда смотрит камера */
    float yaw, pitch, dist;
    float duration;       /* сколько секунд показывать в режиме "АВТО" */
    void (*setup)(phys_world* w, scene_state* s);
    void (*update)(phys_world* w, scene_state* s, float dt);  /* может быть NULL */
} scene;

extern const scene scene01_smash, scene02_domino, scene03_wrecking, scene04_explosion,
    scene05_cradle, scene06_bridge, scene07_jelly, scene08_galton, scene09_tornado,
    scene10_blackhole;

const scene* scene_get(int index);
int scene_total(void);                      /* 50 встроенных + свои */
void extra_build(scene* out);               /* 40 сцен из scenes_extra.c */

/* Свои тесты: текстовое описание (формат — docs/CUSTOM_TESTS.md). */
int scene_add_custom(const char* text, char* err, int errlen); /* индекс сцены или -1 */
void scene_remove_custom(int index);
int scene_is_custom(int index);
const char* scene_custom_text(int index);
const char* scene_custom_example(void);
/* Очищает мир и строит сцену заново. */
void scene_start(int index, phys_world* w, scene_state* s);
void scene_step(int index, phys_world* w, scene_state* s, float dt);

/* помощники */
float scene_rand(scene_state* s);   /* 0..1 */
phys_body scene_ground(phys_world* w);
phys_body scene_box(phys_world* w, float x, float y, float z, float hx, float hy, float hz,
                    float mass, uint32_t color);
phys_body scene_ball(phys_world* w, float x, float y, float z, float r, float mass,
                     uint32_t color);
uint32_t scene_palette(int i);

#ifdef __cplusplus
}
#endif
#endif
