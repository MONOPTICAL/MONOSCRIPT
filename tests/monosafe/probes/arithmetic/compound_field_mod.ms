// ошибка
[struct]P
|   i32 v = 6
[i32]f(P: p, i32: d)
|   p.v %= d
|   return p.v
[i32]main()
|   return f(P(), 0)
