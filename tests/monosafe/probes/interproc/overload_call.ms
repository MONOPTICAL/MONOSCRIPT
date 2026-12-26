// ошибка
[i32]f(i32: x)
|   requires x > 0
|   return x
[i32]f(string: s)
|   return 0
[i32]main()
|   return f(0)
