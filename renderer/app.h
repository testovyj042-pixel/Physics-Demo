/* Логика приложения: сцены, камера, кнопки, касания. Не зависит от Android. */
#ifndef APP_H
#define APP_H

typedef struct app_state app_state;
typedef enum { APP_DOWN, APP_MOVE, APP_UP, APP_CANCEL } app_touch;

typedef struct {
    const char* data_dir;          /* куда сохранять свои тесты (может быть NULL) */
    char* (*clipboard)(void);      /* текст из буфера обмена, malloc; NULL если пусто */
} app_host;

app_state* app_create(void);
void app_set_host(app_state* a, const app_host* host);   /* загружает сохранённые тесты */
void app_destroy(app_state* a);
int app_gl_init(app_state* a);   /* после создания GL-контекста */
void app_gl_free(app_state* a);
void app_resize(app_state* a, int width, int height);
void app_frame(app_state* a, double dt);
void app_pointer(app_state* a, app_touch action, int id, float x, float y);
int app_back(app_state* a);      /* 1 — кнопка "назад" обработана приложением */
void app_select(app_state* a, int scene);
void app_open_menu(app_state* a, int open);
void app_menu_page(app_state* a, int page);

#endif
