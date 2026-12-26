// ошибка
[struct]P
|   f64 v = 1.0
[i32]f(P: p, P: q)
|   if !(p.v >= 0.0 and p.v < 10.0): return 0
|   q.v = 100000000000.5
|   return p.v->i32
[i32]main()
|   P p = P()
|   return f(p, p)
