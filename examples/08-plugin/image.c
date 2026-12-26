// Код плагина. Представь, что это чужая библиотека с гитхаба, которой ты не доверяешь.
// Про MONOSCRIPT она ничего не знает
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

// Размытие: каждая точка становится средним из себя и соседей. Меняет картинку на месте
int blur(uint8_t* pixels, int width, int height) {
    uint8_t* before = malloc((size_t)width * height); // соседей надо читать до изменений
    if (before == NULL) return 1;
    memcpy(before, pixels, (size_t)width * height);

    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            int sum = 0, count = 0;
            for (int dy = -1; dy <= 1; dy++) {
                for (int dx = -1; dx <= 1; dx++) {
                    int nx = x + dx, ny = y + dy;
                    if (nx < 0 || ny < 0 || nx >= width || ny >= height) continue;
                    sum += before[ny * width + nx];
                    count++;
                }
            }
            pixels[y * width + x] = (uint8_t)(sum / count);
        }
    }
    free(before);
    return 0;
}

void invert(uint8_t* pixels, int count) {
    for (int i = 0; i < count; i++) pixels[i] = 255 - pixels[i];
}

// А это "вредная" функция. В обычной библиотеке C она убила бы всю программу
int attack(int how) {
    if (how == 0) *(volatile int*)0x7fffffff = 666; // пишет в чужую память
    if (how == 1) for (volatile int i = 0;; i++) {} // зависает навсегда
    if (how == 2) abort();                          // убивает процесс
    return how;
}
