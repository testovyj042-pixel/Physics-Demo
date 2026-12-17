/* 10 демонстраций движка. Каждая — отдельный файл sceneNN_*.c */
#ifndef SCENES_H
#define SCENES_H

#include <math.h>
#include "phys/phys.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SCENE_COUNT 10
#define SCENE_IDS 256

typedef struct {
    float t;              /* время сцены, с */
    int step;             /* счётчик событий сцены */
    int ids[SCENE_IDS];   /* тела, которыми управляет сцена */
    int n;
    float flash;          /* вспышка на экране 0..1 (для взрывов) */
    unsigned rng;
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
