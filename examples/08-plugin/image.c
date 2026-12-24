// Код плагина. Представь, что это чужая библиотека с гитхаба, которой ты не доверяешь
#include "image_plugin.h"
#include <stdlib.h>

// Размытие: каждая точка становится средним из себя и соседей
int32_t image_blur(const uint8_t* pixels, uint32_t pixels_len, int32_t width,
                   uint8_t* out, uint32_t out_cap, uint32_t* out_len) {
    if (width <= 0 || pixels_len % (uint32_t)width != 0) return 1; // картинка не прямоугольная
    if (pixels_len > out_cap) return 2;                            // ответ не влезет
    int32_t height = (int32_t)pixels_len / width;

    for (int32_t y = 0; y < height; y++) {
        for (int32_t x = 0; x < width; x++) {
            int32_t sum = 0, count = 0;
            for (int32_t dy = -1; dy <= 1; dy++) {
                for (int32_t dx = -1; dx <= 1; dx++) {
                    int32_t nx = x + dx, ny = y + dy;
                    if (nx < 0 || ny < 0 || nx >= width || ny >= height) continue;
                    sum += pixels[ny * width + nx];
                    count++;
                }
            }
            out[y * width + x] = (uint8_t)(sum / count);
        }
    }
    *out_len = pixels_len;
    return 0;
}

int32_t image_invert(const uint8_t* pixels, uint32_t pixels_len,
                     uint8_t* out, uint32_t out_cap, uint32_t* out_len) {
    if (pixels_len > out_cap) return 2;
    for (uint32_t i = 0; i < pixels_len; i++) out[i] = 255 - pixels[i];
    *out_len = pixels_len;
    return 0;
}

// А это "вредная" функция. В обычной библиотеке C первые три убили бы всю программу
int32_t image_attack(int32_t how) {
    if (how == 0) *(volatile int*)0x7fffffff = 666; // пишет в чужую память
    if (how == 1) for (volatile int i = 0;; i++) {} // зависает навсегда
    if (how == 2) abort();                          // убивает процесс
    return 13;                                      // просто честная ошибка с номером
}
