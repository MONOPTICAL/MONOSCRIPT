// ошибка
[struct]P
|   i32 e = 2
[i32]f(P: p, P: q)
|   if p.e < 0: return 0
|   q.e = -1
|   return 2 ** p.e
[i32]main()
|   P p = P()
|   return f(p, p)
