// ошибка
[namespace]m
|   [i32]f(i32: x)
|   |   requires x > 0
|   |   return x
[i32]main()
|   return m.f(0)
