// expect-error: 6: Value 256 does not fit in type u8
// Аргументы проверяются так же, как объявления
[u8]id(u8: x)
|   return x
[i32]main()
|   echo(cstr(id(255 + 1)))
|   return 0
