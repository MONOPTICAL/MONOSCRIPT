// Объявление плагина: сигнатуры те же, что в tools.c
[extern]tools("tools.wasm")
|   [result<string>]paint(string: text, i32: color)
|   [result<f64>]average(array<i32>: numbers, i32: count)
|   [result<void>]reverse(array<u8>: data, i32: size)
|   [result<i32>]crash(i32: how)
