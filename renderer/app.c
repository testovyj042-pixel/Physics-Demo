#include "app.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "renderer.h"
#include "scenes.h"

#define STEP (1.0 / 60.0)
#define SHOTS 16

enum { BTN_NONE, BTN_MENU, BTN_PREV, BTN_RESTART, BTN_NEXT, BTN_SLOW, BTN_AUTO, BTN_SCENE };

typedef struct { float x, y, w, h; int id, arg; } button;
typedef struct { int active, id; float x, y, sx, sy; int moved; double time; int btn, arg; } pointer;

struct app_state {
    phys_world* world;
    scene_state state;
    r_camera cam;
    int scene, menu, slow, autoplay;
    int width, height, gl;
    double acc, clock, sceneTime;
    button buttons[20];
    int nbuttons;
    pointer ptr[2];
    float pinch;
    int shots[SHOTS], nshots;
};

/* В портретной ориентации камера отъезжает, чтобы сцена влезла по ширине. */
static float fit(const app_state* a) {
    if (!a->width || !a->height) return 1;
    float aspect = (float)a->width / (float)a->height;
    return aspect < 1.2f ? powf(1.2f / aspect, 0.65f) : 1;
}

void app_select(app_state* a, int index) {
    a->scene = ((index % SCENE_COUNT) + SCENE_COUNT) % SCENE_COUNT;
    const scene* s = scene_get(a->scene);
    scene_start(a->scene, a->world, &a->state);
    for (int i = 0; i < 3; ++i) a->cam.target[i] = s->target[i];
    a->cam.yaw = s->yaw;
    a->cam.pitch = s->pitch;
    a->cam.dist = s->dist;
    a->nshots = 0;
    a->sceneTime = 0;
    a->acc = 0;
}

app_state* app_create(void) {
    app_state* a = calloc(1, sizeof(*a));
    a->world = phys_world_create();
    app_select(a, 0);
    return a;
}

void app_destroy(app_state* a) {
    if (!a) return;
    phys_world_destroy(a->world);
    free(a);
}

int app_gl_init(app_state* a) { return a->gl = r_init(); }

void app_gl_free(app_state* a) {
    if (a->gl) r_shutdown();
    a->gl = 0;
}

void app_resize(app_state* a, int width, int height) {
    a->width = width;
    a->height = height;
}

void app_open_menu(app_state* a, int open) { a->menu = open; }

int app_back(app_state* a) {
    if (!a->menu) return 0;
    a->menu = 0;
    return 1;
}

static void addButton(app_state* a, float x, float y, float w, float h, int id, int arg,
                      const char* label, int on) {
    if (a->nbuttons >= 20) return;
    button b = {x, y, w, h, id, arg};
    a->buttons[a->nbuttons++] = b;
    r_ui_rect(x, y, w, h, on ? 0x2563eb : 0x1e293b, 0.88f);
    float size = h * 0.42f, tw = r_ui_text_width(size, label);
    if (tw > w * 0.9f) {
        size *= w * 0.9f / tw;
        tw = w * 0.9f;
    }
    r_ui_text(x + (w - tw) * 0.5f, y + (h - size) * 0.5f, size, 0xf8fafc, label);
}

static void drawUi(app_state* a) {
    float W = (float)a->width, H = (float)a->height;
    float u = (W < H ? W : H) / 12.0f, pad = u * 0.25f;
    const scene* s = scene_get(a->scene);
    char text[128];
    a->nbuttons = 0;
    r_ui_begin(a->width, a->height);

    if (a->menu) {
        r_ui_rect(0, 0, W, H, 0x020617, 0.82f);
        const char* title = "TEST — 10 демонстраций физики";
        float hs = u * 0.75f, hw = r_ui_text_width(hs, title);
        if (hw > W - pad * 4) hs *= (W - pad * 4) / hw;
        r_ui_text(pad * 2, pad * 2, hs, 0xfbbf24, title);
        int cols = W > H ? 2 : 1, rows = SCENE_COUNT / cols;
        float top = u * 1.5f, bh = (H - top - u * 1.6f) / rows, bw = (W - pad * 2) / cols;
        for (int i = 0; i < SCENE_COUNT; ++i) {
            snprintf(text, sizeof(text), "%d. %s", i + 1, scene_get(i)->name);
            addButton(a, pad + (i / rows) * bw, top + (i % rows) * bh, bw - pad, bh - pad,
                      BTN_SCENE, i, text, i == a->scene);
        }
        addButton(a, W * 0.3f, H - u * 1.4f, W * 0.4f, u * 1.15f, BTN_MENU, 0, "Закрыть", 0);
    } else {
        addButton(a, pad, pad, u * 2.7f, u * 1.15f, BTN_MENU, 0, "≡ TEST", 0);
        float tx = u * 2.7f + pad * 3, size = u * 0.55f;
        snprintf(text, sizeof(text), "%d/10  %s", a->scene + 1, s->name);
        float tw = r_ui_text_width(size, text);
        if (tx + tw > W - pad) size *= (W - pad - tx) / tw;
        r_ui_text(tx, pad + u * 0.05f, size, 0xf8fafc, text);
        float hs = u * 0.4f, hw = r_ui_text_width(hs, s->hint);
        if (tx + hw > W - pad) hs *= (W - pad - tx) / hw;
        r_ui_text(tx, pad + u * 0.7f, hs, 0x94a3b8, s->hint);

        float bh = u * 1.25f, y = H - bh - pad, bw = (W - pad) / 5.0f;
        const char* labels[5] = {"◀", "↻ Заново", "▶", "Замедлить", "Авто"};
        int ids[5] = {BTN_PREV, BTN_RESTART, BTN_NEXT, BTN_SLOW, BTN_AUTO};
        for (int i = 0; i < 5; ++i)
            addButton(a, pad + i * bw, y, bw - pad, bh, ids[i], 0, labels[i],
                      (i == 3 && a->slow) || (i == 4 && a->autoplay));
        const char* tip = "Тап — выстрел • свайп — камера";
        float ts = u * 0.36f;
        r_ui_text((W - r_ui_text_width(ts, tip)) * 0.5f, y - ts * 1.6f, ts, 0x94a3b8, tip);
    }
    r_ui_end();
}

void app_frame(app_state* a, double dt) {
    if (dt > 0.1) dt = 0.1;
    if (dt < 0) dt = 0;
    a->clock += dt;
    if (!a->menu) {
        a->acc += dt;
        a->sceneTime += dt * (a->slow ? 0.25 : 1.0);
        int steps = 0;
        while (a->acc >= STEP * 0.95 && steps < 3) { /* допуск на дрожание vsync */
            scene_step(a->scene, a->world, &a->state, (float)(STEP * (a->slow ? 0.25 : 1.0)));
            a->acc -= STEP;
            steps++;
        }
        if (steps == 3 || a->acc < -STEP) a->acc = 0;
        if (a->autoplay && a->sceneTime > scene_get(a->scene)->duration)
            app_select(a, a->scene + 1);
    }
    if (!a->gl || !a->width || !a->height) return;
    r_camera cam = a->cam;
    cam.dist *= fit(a);
    if (a->autoplay) cam.yaw += 0.12f * sinf((float)a->sceneTime * 0.35f);
    r_draw_world(a->world, &cam, a->width, a->height, a->state.flash);
    drawUi(a);
}

/* Выстрел шаром из камеры в точку касания. */
static void shoot(app_state* a, float x, float y) {
    r_camera cam = a->cam;
    cam.dist *= fit(a);
    float eye[3];
    r_camera_eye(&cam, eye);
    float f[3], r[3], u[3];
    for (int i = 0; i < 3; ++i) f[i] = (cam.target[i] - eye[i]) / cam.dist;
    float rl = sqrtf(f[0] * f[0] + f[2] * f[2]);
    r[0] = -f[2] / rl; r[1] = 0; r[2] = f[0] / rl;
    u[0] = r[1] * f[2] - r[2] * f[1];
    u[1] = r[2] * f[0] - r[0] * f[2];
    u[2] = r[0] * f[1] - r[1] * f[0];
    float t = tanf(R_FOV_Y * 0.5f);
    float nx = (2 * x / a->width - 1) * t * a->width / a->height, ny = (1 - 2 * y / a->height) * t;
    float d[3], len = 0;
    for (int i = 0; i < 3; ++i) {
        d[i] = f[i] + r[i] * nx + u[i] * ny;
        len += d[i] * d[i];
    }
    len = sqrtf(len);
    for (int i = 0; i < 3; ++i) d[i] /= len;

    const float speed = 38.0f, start = 1.5f;
    float p[3], v[3];
    for (int i = 0; i < 3; ++i) {
        p[i] = eye[i] + d[i] * start;
        v[i] = d[i] * speed;
    }
    if (a->scene != 9) v[1] += 0.5f * 9.81f * (cam.dist - start) / speed; /* поправка на гравитацию */

    int id;
    if (a->nshots < SHOTS) {
        id = scene_ball(a->world, p[0], p[1], p[2], 0.45f, 4.0f, 0xfbbf24);
        a->shots[a->nshots++] = id;
    } else { /* переиспользуем самый старый */
        id = a->shots[0];
        for (int i = 1; i < SHOTS; ++i) a->shots[i - 1] = a->shots[i];
        a->shots[SHOTS - 1] = id;
        phys_body_set_position(a->world, id, p[0], p[1], p[2]);
        phys_body_set_angular_velocity(a->world, id, 0, 0, 0);
    }
    phys_body_set_velocity(a->world, id, v[0], v[1], v[2]);
}

static const button* hit(const app_state* a, float x, float y) {
    for (int i = 0; i < a->nbuttons; ++i) {
        const button* b = &a->buttons[i];
        if (x >= b->x && x <= b->x + b->w && y >= b->y && y <= b->y + b->h) return b;
    }
    return NULL;
}

static void press(app_state* a, int id, int arg) {
    switch (id) {
        case BTN_MENU: a->menu = !a->menu; break;
        case BTN_PREV: app_select(a, a->scene - 1); break;
        case BTN_NEXT: app_select(a, a->scene + 1); break;
        case BTN_RESTART: app_select(a, a->scene); break;
        case BTN_SLOW: a->slow = !a->slow; break;
        case BTN_AUTO: a->autoplay = !a->autoplay; a->sceneTime = 0; break;
        case BTN_SCENE: a->menu = 0; app_select(a, arg); break;
        default: break;
    }
}

static float spread(const app_state* a) {
    float dx = a->ptr[0].x - a->ptr[1].x, dy = a->ptr[0].y - a->ptr[1].y;
    return sqrtf(dx * dx + dy * dy);
}

void app_pointer(app_state* a, app_touch action, int id, float x, float y) {
    pointer* p = NULL;
    for (int i = 0; i < 2; ++i)
        if (a->ptr[i].active && a->ptr[i].id == id) p = &a->ptr[i];

    if (action == APP_DOWN) {
        for (int i = 0; i < 2 && !p; ++i)
            if (!a->ptr[i].active) p = &a->ptr[i];
        if (!p) return;
        const button* b = hit(a, x, y);
        pointer n = {1, id, x, y, x, y, 0, a->clock, b ? b->id : BTN_NONE, b ? b->arg : 0};
        *p = n;
        if (a->ptr[0].active && a->ptr[1].active) {
            a->pinch = spread(a);
            a->ptr[0].moved = a->ptr[1].moved = 1; /* два пальца — не тап */
        }
        return;
    }
    if (!p) return;
    float dx = x - p->x, dy = y - p->y;
    p->x = x;
    p->y = y;
    float slop = (a->width < a->height ? a->width : a->height) * 0.025f;
    if (fabsf(x - p->sx) > slop || fabsf(y - p->sy) > slop) p->moved = 1;

    if (action == APP_MOVE) {
        if (a->menu || p->btn != BTN_NONE) return;
        if (a->ptr[0].active && a->ptr[1].active) {
            float s = spread(a);
            if (s > 1 && a->pinch > 1) a->cam.dist *= a->pinch / s;
            a->pinch = s;
            if (a->cam.dist < 5) a->cam.dist = 5;
            if (a->cam.dist > 60) a->cam.dist = 60;
        } else if (p->moved) {
            a->cam.yaw -= dx * 5.0f / a->width;
            a->cam.pitch += dy * 3.0f / a->height;
            if (a->cam.pitch < 0.02f) a->cam.pitch = 0.02f;
            if (a->cam.pitch > 1.45f) a->cam.pitch = 1.45f;
        }
        return;
    }
    p->active = 0;
    if (action != APP_UP) return;
    if (p->btn != BTN_NONE) {
        const button* b = hit(a, x, y);
        if (b && b->id == p->btn && b->arg == p->arg) press(a, p->btn, p->arg);
    } else if (!a->menu && !p->moved && a->clock - p->time < 0.4) {
        shoot(a, x, y);
    }
}
