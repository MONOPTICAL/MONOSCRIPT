// Что умеет плагин. Сигнатуры те же, что в image.c
[extern]image("image.wasm")
|   [result<i32>]blur(array<u8>: pixels, i32: width, i32: height)
|   [result<void>]invert(array<u8>: pixels, i32: count)
|   [result<i32>]attack(i32: how)
