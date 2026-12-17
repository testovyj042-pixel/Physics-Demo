/* Маленький 3D-рендер на OpenGL ES 3.0: кубы, шары, тени и текст. */
#ifndef RENDERER_H
#define RENDERER_H

#include "phys/phys.h"

typedef struct {
    float target[3];
    float yaw, pitch, dist;
} r_camera;

#define R_FOV_Y 0.87f /* вертикальный угол обзора, рад */

int r_init(void);      /* 0 — ошибка */
void r_shutdown(void);
void r_camera_eye(const r_camera* c, float eye[3]);
void r_draw_world(phys_world* w, const r_camera* cam, int width, int height, float flash);

/* 2D-интерфейс поверх сцены, координаты в пикселях, (0,0) — левый верхний угол. */
void r_ui_begin(int width, int height);
void r_ui_rect(float x, float y, float w, float h, unsigned rgb, float alpha);
void r_ui_text(float x, float y, float size, unsigned rgb, const char* utf8);
float r_ui_text_width(float size, const char* utf8);
void r_ui_end(void);

#endif
