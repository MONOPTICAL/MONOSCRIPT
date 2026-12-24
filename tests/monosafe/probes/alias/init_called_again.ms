// ошибка
[struct]P
|   i32 at = 0
|   [void]init(i32: x)
|   |   self.at = x
[i32]f(P: p, array<i32>: a)
|   if p.at < 0 or p.at >= len(a): return 0
|   p.init(9)
|   return a[p.at]
[i32]main()
|   return f(P(0), [1])
