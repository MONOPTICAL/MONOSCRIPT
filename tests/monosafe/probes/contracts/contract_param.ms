// ошибка
[i32]f(i32: x)
|   requires x > 0
|   return x
[i32]g(i32: y)
|   return f(y)
[i32]main()
|   return g(0)
