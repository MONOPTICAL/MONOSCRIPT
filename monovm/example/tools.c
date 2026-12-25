// Обычный C. Про wasm и MONOSCRIPT тут ничего нет
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Красит текст кодами терминала. Печатать его будет уже программа хоста.
char* paint(const char* text, int color) {
    if (color < 30 || color > 37) return NULL; // нет такого цвета
    printf("painting %s\n", text);             // обычный printf из библиотеки, уходит в никуда
    size_t size = strlen(text) + 16;
    char* out = malloc(size);                  // free не нужен: после вызова исчезнет вся память плагина
    if (out) snprintf(out, size, "\033[%dm%s\033[0m", color, text);
    return out;
}

double average(const int* numbers, int count) {
    double sum = 0;
    for (int i = 0; i < count; i++) sum += numbers[i];
    return count ? sum / count : 0;
}

// Меняет массив на месте
void reverse(uint8_t* data, int size) {
    for (int i = 0; i < size / 2; i++) {
        uint8_t byte = data[i];
        data[i] = data[size - 1 - i];
        data[size - 1 - i] = byte;
    }
}

// Разные способы сломаться. Хост каждый раз должен получить ошибку и работать дальше.
int crash(int how) {
    if (how == 1) exit(1);
    if (how == 2) abort();
    if (how == 3) *(volatile int*)0x7fffffff = 1; // чужая память
    return how;
}
