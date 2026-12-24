// ошибка
[struct]P
|   i32 v = 1
[i32]f(P: p, P: q)
|   if p.v == 0: return 0
|   q.v = 0
|   return 10 / p.v
[i32]main()
|   P p = P()
|   return f(p, p)
