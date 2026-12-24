// Объявление плагина. По нему ms plugin build пишет обёртку на C.
[extern]tools("tools.wasm")
|   [result<string>]paint(string: text, i32: color)
|   [result<f64>]average(array<u8>: data)
|   [result<array<u8>>]reverse(array<u8>: data)
|   [result<void>]crash(i32: how)
