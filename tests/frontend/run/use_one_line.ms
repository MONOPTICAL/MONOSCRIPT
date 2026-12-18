// expect-output: 3 2147483647 0
// Однострочный use: импорты через запятую, рядом с блоком use
use mono.core.bytes, mono.core.math
use
|> mono.core.strings

[i32]main()
|   echo(cstr(math.abs(-3)) + " " + cstr(math.I32_MAX) + " " + cstr(bytes().length()))
|   return 0
