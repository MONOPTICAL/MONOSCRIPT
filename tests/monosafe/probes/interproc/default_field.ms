// ошибка
[i32]f(i32: x)
|   requires x > 0
|   return x
[struct]B
|   i32 v = f(0)
[i32]main()
|   B b = B()
|   return b.v
