// Что умеет плагин. По этому объявлению ms plugin build пишет обёртку на C
[extern]image("image.wasm")
|   [result<array<u8>>]blur(array<u8>: pixels, i32: width)
|   [result<array<u8>>]invert(array<u8>: pixels)
|   [result<void>]attack(i32: how)
