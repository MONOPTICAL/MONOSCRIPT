// ошибка
[i32]f(i32: x)
|   ensures result > x
|   return x
[i32]main()
|   return f(1)
