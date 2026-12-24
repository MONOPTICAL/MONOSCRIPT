// ошибка
[i32]f(i32: n)
|   requires n > 0
|   return f(n - 1)
[i32]main()
|   return f(3)
