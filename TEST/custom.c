#include "custom.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_BODIES 1500
#define MAX_EVENTS 64
#define MAX_TOK 20

typedef struct {
    int kind;                 /* 0 — взрыв, 1 — выстрел */
    float t, p[8];            /* explode: x y z radius impulse; shoot: x y z vx vy vz r mass */
    unsigned color;
} event;

typedef struct {
    char text[CUSTOM_TEXT_MAX];
    char name[64], hint[96];
    float cam[6];             /* x y z yaw pitch dist */
    float duration;
    event ev[MAX_EVENTS];
    int nev;
} slot;

static slot slots[CUSTOM_MAX];
static int nslots;

static const char* EXAMPLE =
    "# Свой тест: всё после # — комментарий\n"
    "name Мой тест: шар и башня\n"
    "hint Шар летит в башню из кубиков\n"
    "camera 0 3 0  0.6 0.3 16\n"
    "duration 14\n"
    "ground\n"
    "# башня 2x6x2 из кубиков: центр, число по x y z, шаг, половины сторон, масса\n"
    "grid box 0 0.5 0  2 6 2  1.02 1.02 1.02  0.5 0.5 0.5  1\n"
    "# шар: x y z радиус масса цвет\n"
    "ball -9 1 0  0.9 30 f1f5f9\n"
    "velocity 22 2 0\n"
    "# через 3 секунды второй выстрел и взрыв\n"
    "at 3 shoot -9 4 0  20 0 0  0.6 8 fbbf24\n"
    "at 6 explode 0 2 0  6 12\n";

const char* custom_example(void) { return EXAMPLE; }

/* ---------- разбор ---------- */

typedef struct {
    phys_world* w;
    slot* out;
    char* err;
    int errlen, line, last, bodies, color;
} ctx;

static int fail(ctx* c, const char* msg) {
    snprintf(c->err, (size_t)c->errlen, "Строка %d: %s", c->line, msg);
    return 0;
}

static int num(ctx* c, const char* tok, float lo, float hi, float* out) {
    char* end;
    double v = strtod(tok, &end);
    if (end == tok || *end || !isfinite(v)) return fail(c, "ожидалось число");
    if (v < lo || v > hi) return fail(c, "число вне допустимых пределов");
    *out = (float)v;
    return 1;
}

static int color(ctx* c, const char* tok, unsigned* out) {
    if (tok[0] == 'p' && isdigit((unsigned char)tok[1])) { *out = scene_palette(atoi(tok + 1)); return 1; }
    if (tok[0] == '0' && (tok[1] == 'x' || tok[1] == 'X')) tok += 2;
    char* end;
    unsigned long v = strtoul(tok, &end, 16);
    if (end == tok || *end || strlen(tok) > 6) return fail(c, "цвет: 6 цифр, например ff8800, или p0..p7");
    *out = (unsigned)v;
    return 1;
}

static int coord(ctx* c, const char* tok, float* out) { return num(c, tok, -1000, 1000, out); }

static int body_check(ctx* c, int add) {
    if (c->bodies + add > MAX_BODIES) return fail(c, "слишком много тел (максимум 1500)");
    return 1;
}

static int need(ctx* c, int n, int have, int optional) {
    if (have < n || have > n + optional) return fail(c, "неверное число значений");
    return 1;
}

static int run_line(ctx* c, char** t, int n) {
    const char* cmd = t[0];
    float v[16];
    unsigned col;
    if (!strcmp(cmd, "ground")) { scene_ground(c->w); c->bodies++; return 1; }
    if (!strcmp(cmd, "camera")) {
        if (!need(c, 7, n, 0)) return 0;
        for (int i = 0; i < 6; ++i)
            if (!num(c, t[1 + i], i == 5 ? 3 : -1000, i == 5 ? 150 : 1000, &c->out->cam[i])) return 0;
        return 1;
    }
    if (!strcmp(cmd, "duration")) {
        if (!need(c, 2, n, 0) || !num(c, t[1], 1, 300, &c->out->duration)) return 0;
        return 1;
    }
    if (!strcmp(cmd, "gravity")) {
        if (!need(c, 4, n, 0)) return 0;
        for (int i = 0; i < 3; ++i) if (!num(c, t[1 + i], -100, 100, &v[i])) return 0;
        phys_world_set_gravity(c->w, v[0], v[1], v[2]);
        return 1;
    }
    if (!strcmp(cmd, "box") || !strcmp(cmd, "ball")) {
        int box = cmd[1] == 'o';
        int base = box ? 8 : 6;
        if (!need(c, base, n, 1) || !body_check(c, 1)) return 0;
        for (int i = 0; i < 3; ++i) if (!coord(c, t[1 + i], &v[i])) return 0;
        for (int i = 0; i < (box ? 3 : 1); ++i)
            if (!num(c, t[4 + i], 0.02f, 100, &v[3 + i])) return 0;
        if (!num(c, t[base - 1], 0, 100000, &v[9])) return 0;
        col = scene_palette(c->color++);
        if (n > base && !color(c, t[base], &col)) return 0;
        c->last = box ? scene_box(c->w, v[0], v[1], v[2], v[3], v[4], v[5], v[9], col)
                      : scene_ball(c->w, v[0], v[1], v[2], v[3], v[9], col);
        c->bodies++;
        return 1;
    }
    if (!strcmp(cmd, "grid")) {
        if (n < 2) return fail(c, "grid box|ball ...");
        int box = !strcmp(t[1], "box");
        if (!box && strcmp(t[1], "ball")) return fail(c, "после grid нужно box или ball");
        int base = box ? 15 : 13;   /* считая слово grid и форму */
        if (!need(c, base, n, 1)) return 0;
        float p[3], cnt[3], d[3], h[3], mass;
        for (int i = 0; i < 3; ++i) if (!coord(c, t[2 + i], &p[i])) return 0;
        for (int i = 0; i < 3; ++i) if (!num(c, t[5 + i], 1, 60, &cnt[i])) return 0;
        for (int i = 0; i < 3; ++i) if (!num(c, t[8 + i], 0.05f, 100, &d[i])) return 0;
        for (int i = 0; i < (box ? 3 : 1); ++i) if (!num(c, t[11 + i], 0.02f, 100, &h[i])) return 0;
        if (!num(c, t[box ? 14 : 12], 0, 100000, &mass)) return 0;
        int nx = (int)cnt[0], ny = (int)cnt[1], nz = (int)cnt[2];
        if (nx * ny * nz > MAX_BODIES || !body_check(c, nx * ny * nz)) return fail(c, "слишком много тел (максимум 1500)");
        col = 0;
        int fixed = n > base;
        if (fixed && !color(c, t[base], &col)) return 0;
        for (int y = 0; y < ny; ++y)
            for (int x = 0; x < nx; ++x)
                for (int z = 0; z < nz; ++z) {
                    float px = p[0] + (x - (nx - 1) * 0.5f) * d[0];
                    float py = p[1] + y * d[1];
                    float pz = p[2] + (z - (nz - 1) * 0.5f) * d[2];
                    unsigned cc = fixed ? col : scene_palette(y);
                    c->last = box ? scene_box(c->w, px, py, pz, h[0], h[1], h[2], mass, cc)
                                  : scene_ball(c->w, px, py, pz, h[0], mass, cc);
                    c->bodies++;
                }
        return 1;
    }
    if (!strcmp(cmd, "velocity") || !strcmp(cmd, "spin") || !strcmp(cmd, "rotate") ||
        !strcmp(cmd, "material") || !strcmp(cmd, "damping")) {
        if (c->last < 0) return fail(c, "сначала создай тело (box, ball или grid)");
        if (cmd[0] == 'v' || cmd[0] == 's') {
            if (!need(c, 4, n, 0)) return 0;
            for (int i = 0; i < 3; ++i) if (!num(c, t[1 + i], -200, 200, &v[i])) return 0;
            if (cmd[0] == 'v') phys_body_set_velocity(c->w, c->last, v[0], v[1], v[2]);
            else phys_body_set_angular_velocity(c->w, c->last, v[0], v[1], v[2]);
        } else if (cmd[0] == 'r') {
            if (!need(c, 5, n, 0)) return 0;
            for (int i = 0; i < 4; ++i) if (!num(c, t[1 + i], -100, 100, &v[i])) return 0;
            if (v[0] == 0 && v[1] == 0 && v[2] == 0) return fail(c, "ось поворота не может быть нулевой");
            phys_body_set_rotation(c->w, c->last, v[0], v[1], v[2], v[3]);
        } else {
            if (!need(c, 3, n, 0)) return 0;
            if (!num(c, t[1], 0, 10, &v[0]) || !num(c, t[2], 0, 10, &v[1])) return 0;
            if (cmd[0] == 'm') phys_body_set_material(c->w, c->last, v[0], v[1]);
            else phys_body_set_damping(c->w, c->last, v[0], v[1]);
        }
        return 1;
    }
    if (!strcmp(cmd, "at")) {
        if (n < 3) return fail(c, "at <секунды> explode|shoot ...");
        if (c->out->nev >= MAX_EVENTS) return fail(c, "слишком много событий (максимум 64)");
        event* e = &c->out->ev[c->out->nev];
        memset(e, 0, sizeof(*e));
        if (!num(c, t[1], 0, 300, &e->t)) return 0;
        if (!strcmp(t[2], "explode")) {
            if (!need(c, 8, n, 0)) return 0;
            for (int i = 0; i < 3; ++i) if (!coord(c, t[3 + i], &e->p[i])) return 0;
            if (!num(c, t[6], 0.1f, 100, &e->p[3]) || !num(c, t[7], 0, 5000, &e->p[4])) return 0;
            e->kind = 0;
        } else if (!strcmp(t[2], "shoot")) {
            if (!need(c, 12, n, 1)) return 0;
            for (int i = 0; i < 3; ++i) if (!coord(c, t[3 + i], &e->p[i])) return 0;
            for (int i = 3; i < 6; ++i) if (!num(c, t[3 + i], -200, 200, &e->p[i])) return 0;
            if (!num(c, t[9], 0.02f, 50, &e->p[6]) || !num(c, t[10], 0.001f, 100000, &e->p[7])) return 0;
            e->color = 0xfbbf24;
            if (n > 11 && !color(c, t[11], &e->color)) return 0;
            e->kind = 1;
        } else {
            return fail(c, "после at <время> нужно explode или shoot");
        }
        c->out->nev++;
        return 1;
    }
    return fail(c, "неизвестная команда");
}

/* Строит сцену из текста. out получает название, камеру, события. */
static int parse(const char* text, phys_world* w, slot* out, char* err, int errlen) {
    ctx c = {w, out, err, errlen, 0, -1, 0, 0};
    out->nev = 0;
    out->duration = 15;
    float def[6] = {0, 3, 0, 0.5f, 0.3f, 16};
    memcpy(out->cam, def, sizeof(def));
    snprintf(out->name, sizeof(out->name), "Свой тест");
    out->hint[0] = 0;
    if (strlen(text) >= CUSTOM_TEXT_MAX) { snprintf(err, (size_t)errlen, "Текст слишком длинный (максимум 16 КБ)"); return 0; }

    const char* p = text;
    char line[512];
    while (*p) {
        c.line++;
        size_t len = 0;
        while (p[len] && p[len] != '\n') len++;
        size_t cp = len < sizeof(line) - 1 ? len : sizeof(line) - 1;
        memcpy(line, p, cp);
        line[cp] = 0;
        p += len + (p[len] == '\n');
        char* hash = strchr(line, '#');
        if (hash) *hash = 0;
        char* tok[MAX_TOK];
        int n = 0;
        char* s = line;
        for (;;) {
            while (*s && isspace((unsigned char)*s)) s++;
            if (!*s) break;
            if (n == 0 && (!strncmp(s, "name", 4) || !strncmp(s, "hint", 4)) && isspace((unsigned char)s[4])) {
                int isname = s[0] == 'n';
                s += 5;
                while (*s && isspace((unsigned char)*s)) s++;
                size_t l = strlen(s);
                while (l && isspace((unsigned char)s[l - 1])) s[--l] = 0;
                snprintf(isname ? out->name : out->hint, isname ? sizeof(out->name) : sizeof(out->hint), "%s", s);
                n = -1;
                break;
            }
            if (n >= MAX_TOK) { fail(&c, "слишком много значений в строке"); return 0; }
            tok[n++] = s;
            while (*s && !isspace((unsigned char)*s)) s++;
            if (*s) *s++ = 0;
        }
        if (n <= 0) continue;
        if (!run_line(&c, tok, n)) return 0;
    }
    if (c.bodies == 0) { snprintf(err, (size_t)errlen, "В сцене нет ни одного тела"); return 0; }
    return 1;
}

/* ---------- хранилище ---------- */

int custom_count(void) { return nslots; }

int custom_add(const char* text, char* err, int errlen) {
    if (nslots >= CUSTOM_MAX) { snprintf(err, (size_t)errlen, "Достигнут предел: %d своих тестов. Удали ненужные.", CUSTOM_MAX); return -1; }
    if (!text || !*text) { snprintf(err, (size_t)errlen, "Пустой текст"); return -1; }
    static slot tmp;                     /* пробный разбор на временном мире */
    memset(&tmp, 0, sizeof(tmp));
    phys_world* w = phys_world_create();
    int ok = parse(text, w, &tmp, err, errlen);
    phys_world_destroy(w);
    if (!ok) return -1;
    snprintf(tmp.text, sizeof(tmp.text), "%s", text);
    slots[nslots] = tmp;
    return nslots++;
}

void custom_remove(int k) {
    if (k < 0 || k >= nslots) return;
    for (int i = k; i < nslots - 1; ++i) slots[i] = slots[i + 1];
    nslots--;
}

const char* custom_text(int k) { return k >= 0 && k < nslots ? slots[k].text : 0; }

static void setup(phys_world* w, scene_state* s) {
    slot* sl = &slots[s->index - SCENE_BUILTIN];
    static slot scratch;
    char err[160];
    parse(sl->text, w, &scratch, err, sizeof(err));   /* текст уже проверен при добавлении */
}

static void update(phys_world* w, scene_state* s, float dt) {
    (void)dt;
    slot* sl = &slots[s->index - SCENE_BUILTIN];
    while (s->step < sl->nev && sl->ev[s->step].t <= s->t) {
        const event* e = &sl->ev[s->step++];
        if (e->kind == 0) {
            phys_explode(w, e->p[0], e->p[1], e->p[2], e->p[3], e->p[4]);
            s->flash = 1.0f;
        } else if (phys_body_count(w) < MAX_BODIES + 200) {
            int b = scene_ball(w, e->p[0], e->p[1], e->p[2], e->p[6], e->p[7], e->color);
            phys_body_set_velocity(w, b, e->p[3], e->p[4], e->p[5]);
        }
    }
}

void custom_fill(scene* out, int k) {
    slot* sl = &slots[k];
    out->name = sl->name;
    out->hint = sl->hint[0] ? sl->hint : "Свой тест";
    for (int i = 0; i < 3; ++i) out->target[i] = sl->cam[i];
    out->yaw = sl->cam[3];
    out->pitch = sl->cam[4];
    out->dist = sl->cam[5];
    out->duration = sl->duration;
    out->setup = setup;
    out->update = update;
}
