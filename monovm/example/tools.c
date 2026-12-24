// Обычный C. Про wasm, окно и память хоста тут ничего нет: это делает tools_plugin.c.
#include "tools_plugin.h"
#include <stdio.h>
#include <stdlib.h>

// Красит текст кодами терминала. Печатать его будет уже программа хоста.
int32_t tools_paint(const char* text, int32_t color, char* out, uint32_t out_cap, uint32_t* out_len) {
    if (color < 30 || color > 37) return 1; // нет такого цвета: станет ошибкой 1
    printf("painting %s\n", text);          // обычный printf из библиотеки, уходит в никуда
    int size = snprintf(out, out_cap, "\033[%dm%s\033[0m", (int)color, text);
    if (size < 0 || (uint32_t)size >= out_cap) return 2; // не влезло
    *out_len = (uint32_t)size;
    return 0;
}

int32_t tools_average(const uint8_t* data, uint32_t data_len, double* out) {
    if (data_len == 0) return 1;
    double sum = 0;
    for (uint32_t i = 0; i < data_len; i++) sum += data[i];
    *out = sum / data_len;
    return 0;
}

int32_t tools_reverse(const uint8_t* data, uint32_t data_len, uint8_t* out, uint32_t out_cap, uint32_t* out_len) {
    if (data_len > out_cap) return 1;
    for (uint32_t i = 0; i < data_len; i++) out[i] = data[data_len - 1 - i];
    *out_len = data_len;
    return 0;
}

// Разные способы сломаться. Хост каждый раз должен получить ошибку и работать дальше.
int32_t tools_crash(int32_t how) {
    if (how == 1) exit(1);
    if (how == 2) abort();
    if (how == 3) *(volatile int*)0x7fffffff = 1; // чужая память
    if (how == 4) return 77;
    return 0;
}
