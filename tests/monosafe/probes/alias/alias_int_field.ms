// ошибка
[struct]C
|   i32 at = 0
[i32]f(C: x, C: y, array<i32>: a)
|   if x.at < 0 or x.at >= len(a): return 0
|   y.at = 9
|   return a[x.at]
[i32]main()
|   C c = C()
|   return f(c, c, [1])
