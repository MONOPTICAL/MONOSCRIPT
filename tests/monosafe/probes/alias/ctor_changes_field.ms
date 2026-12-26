// ошибка
[struct]C
|   i32 at = 0
[struct]T
|   i32 n = 0
|   [void]init(C: c)
|   |   c.at = 9
[i32]f(C: c, array<i32>: a)
|   if c.at < 0 or c.at >= len(a): return 0
|   T t = T(c)
|   return a[c.at]
[i32]main()
|   return f(C(), [1])
