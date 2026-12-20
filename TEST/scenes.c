#include "scenes.h"
#include "custom.h"
#include <string.h>

static scene table[SCENE_BUILTIN + CUSTOM_MAX];
static int ready;

static void rebuild_custom(void) {
    for (int k = 0; k < custom_count(); ++k) custom_fill(&table[SCENE_BUILTIN + k], k);
}

static void init(void) {
    if (ready) return;
    ready = 1;
    const scene* classic[SCENE_COUNT] = {
        &scene01_smash, &scene02_domino, &scene03_wrecking, &scene04_explosion, &scene05_cradle,
        &scene06_bridge, &scene07_jelly, &scene08_galton, &scene09_tornado, &scene10_blackhole,
    };
    for (int i = 0; i < SCENE_COUNT; ++i) table[i] = *classic[i];
    extra_build(&table[SCENE_COUNT]);
    rebuild_custom();
}

int scene_total(void) { init(); return SCENE_BUILTIN + custom_count(); }

const scene* scene_get(int i) {
    int n = scene_total();
    return &table[((i % n) + n) % n];
}

int scene_add_custom(const char* text, char* err, int errlen) {
    init();
    int k = custom_add(text, err, errlen);
    if (k < 0) return -1;
    rebuild_custom();
    return SCENE_BUILTIN + k;
}

void scene_remove_custom(int index) {
    init();
    if (!scene_is_custom(index)) return;
    custom_remove(index - SCENE_BUILTIN);
    rebuild_custom();
}

int scene_is_custom(int index) { init(); return index >= SCENE_BUILTIN && index < scene_total(); }
const char* scene_custom_text(int index) { return scene_is_custom(index) ? custom_text(index - SCENE_BUILTIN) : 0; }
const char* scene_custom_example(void) { return custom_example(); }

void scene_start(int i, phys_world* w, scene_state* s) {
    memset(s, 0, sizeof(*s));
    int n = scene_total();
    i = ((i % n) + n) % n;
    s->index = i;
    s->rng = 12345u + (unsigned)i;
    phys_world_clear(w);
    scene_get(i)->setup(w, s);
}

void scene_step(int i, phys_world* w, scene_state* s, float dt) {
    s->t += dt;
    if (s->flash > 0) s->flash = s->flash > dt * 2.0f ? s->flash - dt * 2.0f : 0;
    if (scene_get(i)->update) scene_get(i)->update(w, s, dt);
    phys_world_step(w, dt);
}

float scene_rand(scene_state* s) {
    s->rng = s->rng * 1664525u + 1013904223u;
    return (float)(s->rng >> 8) / 16777216.0f;
}

phys_body scene_ground(phys_world* w) {
    phys_body g = phys_add_box(w, 0, -1, 0, 100, 1, 100, 0);
    phys_body_set_color(w, g, 0x4a5568);
    phys_body_set_flags(w, g, PHYS_GROUND);
    return g;
}

phys_body scene_box(phys_world* w, float x, float y, float z, float hx, float hy, float hz,
                    float mass, uint32_t color) {
    phys_body b = phys_add_box(w, x, y, z, hx, hy, hz, mass);
    phys_body_set_color(w, b, color);
    return b;
}

phys_body scene_ball(phys_world* w, float x, float y, float z, float r, float mass,
                     uint32_t color) {
    phys_body b = phys_add_sphere(w, x, y, z, r, mass);
    phys_body_set_color(w, b, color);
    return b;
}

uint32_t scene_palette(int i) {
    static const uint32_t c[] = {0xef476f, 0xf78c6b, 0xffd166, 0x06d6a0,
                                 0x118ab2, 0x7b6cf6, 0x4cc9f0, 0x90be6d};
    return c[(unsigned)i % 8];
}
