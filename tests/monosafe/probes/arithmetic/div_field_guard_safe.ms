// верно
[struct]P
|   i32 v = 5
[i32]f(P: p)
|   if p.v < 1: return 0
|   return 10 / p.v
[i32]main()
|   return f(P()) - 2
