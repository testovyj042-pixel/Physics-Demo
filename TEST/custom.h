/* Свои тесты: сцена описывается обычным текстом (см. docs/CUSTOM_TESTS.md). */
#ifndef CUSTOM_H
#define CUSTOM_H
#include "scenes.h"

#define CUSTOM_TEXT_MAX 16384

int custom_count(void);
/* Проверяет текст и добавляет сцену. Возвращает номер среди своих или -1 (текст ошибки в err). */
int custom_add(const char* text, char* err, int errlen);
void custom_remove(int k);
const char* custom_text(int k);
void custom_fill(scene* out, int k);
const char* custom_example(void);

#endif
