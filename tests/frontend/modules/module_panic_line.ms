// expect-runtime-error: index 5 out of bounds (len 1) at line 9
// Паника в модуле пользователя показывает строку вызова в главном файле: в число строки имя файла не уместить
use
|> panic_lib

[i32]main()
|   echo("x")
|   echo("y")
|   return boom(5)
